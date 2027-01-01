#include "SleepActivity.h"

#include <BitmapHelpers.h>
#include <BmpToBmpConverter.h>
#include <DisplayCharset.h>
#include <Epub.h>
#include <Epub/converters/PackedPngSample.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalDisplay.h>
#include <HalGPIO.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Memory.h>
#include <PNGdec.h>
#include <StoragePaths.h>
// PNGdec's bundled zlib internals leak this macro into later FreeInkUI headers.
#undef local

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string_view>
#include <vector>

#include "../home/RecentBookProgress.h"
#include "../reader/BookStatsView.h"
#include "../reader/EpubReaderActivity.h"
#include "../reader/EpubReaderUtils.h"
#include "../reader/TxtReaderActivity.h"
#include "AppCapabilities.h"
#include "AppVersion.h"
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "ImageFolderIndex.h"
#include "RecentBooksStore.h"
#include "SleepCoverAssets.h"
#include "activities/home/BookSheetActivity.h"
#include "activities/reader/ReaderUtils.h"
#include "components/OrbitInkFormat.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkType.h"
#include "components/OrbitInkUi.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/BookOrbitHomeTiles.h"
#include "components/themes/dashboard/DashboardTheme.h"
#include "components/themes/minimal/MinimalTheme.h"
#include "fontIds.h"
#include "images/Logo120.h"
#include "images/MoonIcon.h"
#include "reading/BookStatsTracking.h"
#include "reading/SessionSummary.h"

namespace {

constexpr bool TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH = true;
// The Metalio E-Ink 4 Plus takes its complete refresh in two passes: after a single one, the last
// screen showed through the dark sleep screen.
#if ORBITINK_DEVICE_METALIO_EINK4PLUS
constexpr auto SLEEP_REFRESH = HalDisplay::FULL_REFRESH;
#else
constexpr auto SLEEP_REFRESH = HalDisplay::HALF_REFRESH;
#endif
constexpr int sleepBuildInfoSideMargin = 20;

ImageToneProfile bookCoverToneProfile(const GfxRenderer& renderer) {
  if (SETTINGS.sleepScreenCoverFilter != CrossPointSettings::NO_FILTER) return ImageToneProfile::Legacy;
  return imageToneProfile(renderer.supportsAbsoluteGrayscale());
}

bool sleepCoverFilterInvertsGeneratedScreen() {
  return SETTINGS.sleepScreenCoverFilter == CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::INVERTED_BLACK_AND_WHITE;
}

void hideOverlayBatteryStrip(const GfxRenderer& renderer) {
  if (!SETTINGS.readerStatusBar(ReaderStatusBarPosition::Bottom).contains(ReaderStatusBarItem::Battery)) {
    return;
  }

  const ThemeMetrics& metrics = UITheme::getInstance().getMetrics();
  int orientedMarginTop, orientedMarginRight, orientedMarginBottom, orientedMarginLeft;
  renderer.getOrientedViewableTRBL(&orientedMarginTop, &orientedMarginRight, &orientedMarginBottom,
                                   &orientedMarginLeft);

  const int statusBarHeight = UITheme::getInstance().getStatusBarHeight(renderer);
  if (statusBarHeight <= 0) {
    return;
  }

  const int textY = renderer.getScreenHeight() - statusBarHeight - orientedMarginBottom - 4;
  const auto batteryStyle = SETTINGS.readerStatusBar(ReaderStatusBarPosition::Bottom).batteryStyle;
  const bool showBatteryIcon = batteryStyle != ReaderStatusBarBatteryStyle::PercentOnly;
  const bool showBatteryPercentage = batteryStyle != ReaderStatusBarBatteryStyle::IconOnly;

  // Reserve the full left-side status indicator lane used by bookmark + battery.
  // This keeps chapter/progress text readable while removing the battery glance target.
  static constexpr int bookmarkReserveWidth = 13;  // bookmark width + gap from BaseTheme::drawReaderStatusBar()
  static constexpr int batteryPercentSpacing = 6;  // matches BaseTheme::batteryPercentSpacing
  const int clearWidth = bookmarkReserveWidth + (showBatteryIcon ? BaseTheme::readerBatteryIconWidth() : 0) +
                         (showBatteryPercentage ? (showBatteryIcon ? batteryPercentSpacing : 0) +
                                                      renderer.getTextWidth(UITheme::getReaderStatusBarFontId(), "100%")
                                                : 0);
  const int clearHeight =
      std::max(renderer.getTextHeight(UITheme::getReaderStatusBarFontId()),
               metrics.batteryHeight + 6 + renderer.getLineHeight(UITheme::getReaderStatusBarFontId()) -
                   renderer.getLineHeight(SMALL_FONT_ID));

  renderer.fillRect(metrics.statusBarHorizontalMargin + orientedMarginLeft + 1, textY, clearWidth, clearHeight, false);
}

// Context passed through PNGdec's decode() user-pointer to the per-scanline draw callback.
struct PngOverlayCtx {
  GfxRenderer* renderer;
  int screenW;
  int screenH;
  int srcWidth;
  int dstWidth;
  int dstX;
  int dstY;
  float yScale;
  int lastDstY;
  // Color-key transparency (tRNS chunk) for TRUECOLOR and GRAYSCALE images.
  // Initialized lazily on the first draw callback because tRNS is processed during decode(),
  // not during open() — so hasAlpha()/getTransparentColor() are only valid once decode() starts.
  // -2 = not yet read; -1 = no color key; >=0 = 0x00RRGGBB (TRUECOLOR) or low-byte gray.
  int32_t transparentColor;
  PNG* pngObj;  // for lazy-init of transparentColor on first callback
};

// PNGdec file I/O callbacks — mirror the pattern in PngToFramebufferConverter.cpp.
void* pngSleepOpen(const char* filename, int32_t* size) {
  FsFile* f = new (std::nothrow) FsFile();  // PNGdec owns it until pngSleepClose.
  if (!f) {
    LOG_ERR("SLP", "Failed to allocate PNG file handle");
    return nullptr;
  }
  if (!Storage.openFileForRead("SLP", std::string(filename), *f)) {
    delete f;
    return nullptr;
  }
  *size = f->size();
  return f;
}
void pngSleepClose(void* handle) {
  FsFile* f = reinterpret_cast<FsFile*>(handle);
  if (f) {
    f->close();
    delete f;
  }
}
int32_t pngSleepRead(PNGFILE* pFile, uint8_t* pBuf, int32_t len) {
  FsFile* f = reinterpret_cast<FsFile*>(pFile->fHandle);
  return f ? f->read(pBuf, len) : 0;
}
int32_t pngSleepSeek(PNGFILE* pFile, int32_t pos) {
  FsFile* f = reinterpret_cast<FsFile*>(pFile->fHandle);
  if (!f) return -1;
  return f->seek(pos);
}

// Per-scanline draw callback for PNG overlay compositing.
// Transparent pixels (alpha < 128) are skipped so the reader page shows through.
// Opaque pixels are drawn in their grayscale brightness (dark → black, light → white).
int pngOverlayDraw(PNGDRAW* pDraw) {
  PngOverlayCtx* ctx = reinterpret_cast<PngOverlayCtx*>(pDraw->pUser);

  // Lazy-init: tRNS chunk is processed during decode() before any IDAT data, so by the time
  // the first draw callback fires, hasAlpha() / getTransparentColor() are already valid.
  if (ctx->transparentColor == -2) {
    const int pt = pDraw->iPixelType;
    ctx->transparentColor = (pDraw->iHasAlpha && (pt == PNG_PIXEL_TRUECOLOR || pt == PNG_PIXEL_GRAYSCALE))
                                ? static_cast<int32_t>(ctx->pngObj->getTransparentColor())
                                : -1;
  }

  const int destY = ctx->dstY + (int)(pDraw->y * ctx->yScale);
  if (destY == ctx->lastDstY) return 1;  // skip duplicate rows from Y scaling
  ctx->lastDstY = destY;
  if (destY < 0 || destY >= ctx->screenH) return 1;

  const int srcWidth = ctx->srcWidth;
  const int dstWidth = ctx->dstWidth;
  const uint8_t* pixels = pDraw->pPixels;
  const int pixelType = pDraw->iPixelType;
  const int hasAlpha = pDraw->iHasAlpha;

  int srcX = 0, error = 0;
  for (int dstX = 0; dstX < dstWidth; dstX++) {
    const int outX = ctx->dstX + dstX;
    if (outX >= 0 && outX < ctx->screenW) {
      uint8_t alpha = 255, gray = 0;
      switch (pixelType) {
        case PNG_PIXEL_TRUECOLOR_ALPHA: {
          const uint8_t* p = &pixels[srcX * 4];
          alpha = p[3];
          gray = (uint8_t)((p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8);
          break;
        }
        case PNG_PIXEL_GRAY_ALPHA:
          gray = pixels[srcX * 2];
          alpha = pixels[srcX * 2 + 1];
          break;
        case PNG_PIXEL_TRUECOLOR: {
          const uint8_t* p = &pixels[srcX * 3];
          gray = (uint8_t)((p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8);
          // tRNS color-key: if pixel matches the designated transparent color, skip it
          if (ctx->transparentColor >= 0 && p[0] == (uint8_t)((ctx->transparentColor >> 16) & 0xFF) &&
              p[1] == (uint8_t)((ctx->transparentColor >> 8) & 0xFF) &&
              p[2] == (uint8_t)(ctx->transparentColor & 0xFF)) {
            alpha = 0;
          }
          break;
        }
        case PNG_PIXEL_GRAYSCALE:
          gray = readPackedSample(pixels, srcX, pDraw->iBpp);
          // tRNS color-key: transparent gray value stored in low byte, at the image's own depth
          if (ctx->transparentColor >= 0 && gray == (uint8_t)(ctx->transparentColor & 0xFF)) {
            alpha = 0;
          }
          gray = expandSampleToByte(gray, pDraw->iBpp);
          break;
        case PNG_PIXEL_INDEXED:
          if (pDraw->pPalette) {
            const uint8_t idx = readPackedSample(pixels, srcX, pDraw->iBpp);
            const uint8_t* p = &pDraw->pPalette[idx * 3];
            gray = (uint8_t)((p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8);
            if (hasAlpha) alpha = pDraw->pPalette[768 + idx];
          }
          break;
        default:
          gray = pixels[srcX];
          break;
      }

      if (alpha >= 128) {
        const auto mode = ctx->renderer->getRenderMode();
        if (mode == GfxRenderer::BW) {
          ctx->renderer->drawPixel(outX, destY, gray < 128);  // true = black, false = white
        } else {
          const auto pixel =
              grayPlanePixel(gray >> 6, mode == GfxRenderer::GRAYSCALE_MSB, ctx->renderer->grayPlanesAreAbsolute());
          if (pixel.write) ctx->renderer->drawPixel(outX, destY, pixel.black);
        }
      }
      // alpha < 128: transparent — leave the reader page pixel intact
    }

    // Bresenham-style X stepping (handles downscaling; 1:1 when srcWidth == dstWidth)
    error += srcWidth;
    while (error >= dstWidth) {
      error -= dstWidth;
      srcX++;
    }
  }
  return 1;
}

std::string filenameFromPath(const std::string& path) {
  const size_t lastSlash = path.find_last_of('/');
  return lastSlash == std::string::npos ? path : path.substr(lastSlash + 1);
}

std::string recentTitleForPath(const std::string& path) {
  const auto& books = RECENT_BOOKS.getBooks();
  const auto book = std::find_if(books.begin(), books.end(), [&path](const RecentBook& candidate) {
    return candidate.path == path && !candidate.title.empty();
  });
  return book == books.end() ? std::string{} : book->title;
}

RecentBook recentBookForPath(const std::string& path) {
  const auto& books = RECENT_BOOKS.getBooks();
  const auto book =
      std::find_if(books.begin(), books.end(), [&path](const RecentBook& candidate) { return candidate.path == path; });
  if (book != books.end()) {
    return *book;
  }

  RecentBook loadedBook = RECENT_BOOKS.getDataFromBook(path);
  if (loadedBook.title.empty()) {
    loadedBook.title = filenameFromPath(path);
  }
  return loadedBook;
}

std::string bookStatsCachePathFor(const std::string& path) {
  if (FsHelpers::hasEpubExtension(path)) {
    return Epub::cachePathForFilePath(path, ORBITINK_DATA_DIR);
  }
  return {};
}

BookReadingStats loadBookStatsForPath(const std::string& path) {
  const std::string cachePath = bookStatsCachePathFor(path);
  if (cachePath.empty()) {
    return BookReadingStats{};
  }
  BookReadingStats stats = BookReadingStats::load(cachePath);
  if (!BookStatsTracking::isEnabled(cachePath)) {
    BookReadingStats paceOnly;
    paceOnly.setAverageForwardPageMillis(stats.averageForwardPageMillis());
    paceOnly.paceSampleCount = stats.paceSampleCount;
    paceOnly.estimatedTimeLeftSeconds = stats.estimatedTimeLeftSeconds;
    return paceOnly;
  }
  return stats;
}

std::string loadChapterTitleForPath(const std::string& path) {
  if (!FsHelpers::hasEpubExtension(path)) {
    return {};
  }

  Epub epub(path, ORBITINK_DATA_DIR);
  if (!epub.load(false, true, Epub::XLocationLoadMode::Skip)) {
    return {};
  }

  EpubReaderUtils::Progress progress;
  if (!EpubReaderUtils::loadProgress(epub, progress, "SLP")) {
    return {};
  }

  const auto spineItem = epub.getSpineItem(progress.spineIndex);
  if (spineItem.tocIndex < 0) {
    return {};
  }

  const auto tocItem = epub.getTocItem(spineItem.tocIndex);
  return tocItem.title;
}

enum class OverlayDrawResult : uint8_t { NotFound, Drawn, Failed };

enum class SleepImageMode : uint8_t { Custom, Overlay };

struct SleepImageSelection {
  std::string path;
  bool isPng = false;
  ImageFolderIndex::Selection rotation;
};

// FAT timestamps can stay unchanged on no-RTC devices, including same-sized
// replacements. Read sequentially into a bounded stack chunk so cache identity
// reflects the actual content without retaining another image in RAM.
bool sleepImageFingerprint(FsFile& file, uint64_t& hash) {
  if (!file.seek(0)) {
    LOG_ERR("SLP", "Failed to rewind sleep image for fingerprint");
    return false;
  }
  hash = 14695981039346656037ULL;
  uint8_t chunk[256];
  size_t remaining = file.size();
  size_t sinceYield = 0;
  while (remaining > 0) {
    const size_t count = std::min(remaining, sizeof(chunk));
    if (file.read(chunk, count) != static_cast<int>(count)) {
      LOG_ERR("SLP", "Failed to read sleep image for fingerprint");
      return false;
    }
    for (size_t i = 0; i < count; ++i) {
      hash ^= chunk[i];
      hash *= 1099511628211ULL;
    }
    remaining -= count;
    sinceYield += count;
    if (sinceYield >= 65536) {
      vTaskDelay(1);
      sinceYield = 0;
    }
  }
  // The converter parses from the start; do not leave callers at EOF.
  if (file.seek(0)) return true;
  LOG_ERR("SLP", "Failed to rewind fingerprinted sleep image");
  return false;
}

bool isBmpSleepImagePath(const std::string& path) { return FsHelpers::hasBmpExtension(path); }

bool isPngSleepImagePath(const std::string& path) { return FsHelpers::hasPngExtension(path); }

bool tryOpenSleepDirectory(FsFile& dir, std::string& sleepDir, const std::string& candidate) {
  if (candidate.empty()) {
    return false;
  }

  dir = Storage.open(candidate.c_str());
  if (dir && dir.isDirectory()) {
    sleepDir = candidate;
    return true;
  }

  if (dir) {
    dir.close();
  }
  return false;
}

bool resolvePreferredSleepDirectory(std::string& sleepDir) {
  sleepDir.clear();

  const auto folderExists = [&sleepDir](const std::string& candidate) {
    if (candidate.empty() || !Storage.exists(candidate.c_str())) return false;
    sleepDir = candidate;
    return true;
  };

  if (folderExists(APP_STATE.preferredSleepFolderPath)) return true;

  if (!APP_STATE.preferredSleepFolderPath.empty()) {
    LOG_INF("SLP", "Preferred sleep folder missing, falling back: %s", APP_STATE.preferredSleepFolderPath.c_str());
  }

  char defaultSleepDir[16];
  if (FsHelpers::resolveRootDirectoryIgnoreCase("/.sleep", defaultSleepDir, sizeof(defaultSleepDir)) &&
      folderExists(defaultSleepDir)) {
    return true;
  }
  return FsHelpers::resolveRootDirectoryIgnoreCase("/sleep", defaultSleepDir, sizeof(defaultSleepDir)) &&
         folderExists(defaultSleepDir);
}

bool openPreferredSleepDirectory(FsFile& dir, std::string& sleepDir) {
  if (!resolvePreferredSleepDirectory(sleepDir)) return false;

  return tryOpenSleepDirectory(dir, sleepDir, sleepDir);
}

bool selectPinnedSleepImage(SleepImageMode mode, SleepImageSelection& selection) {
  const std::string& favorite = APP_STATE.favoriteSleepImagePath;
  if (favorite.empty()) {
    return false;
  }

  if (!Storage.exists(favorite.c_str())) {
    LOG_INF("SLP", "Pinned sleep image missing, falling back: %s", favorite.c_str());
    return false;
  }

  if (isBmpSleepImagePath(favorite)) {
    selection.path = favorite;
    selection.isPng = false;
    return true;
  }

  if (isPngSleepImagePath(favorite)) {
    if (mode == SleepImageMode::Overlay) {
      selection.path = favorite;
      selection.isPng = true;
      return true;
    }

    LOG_INF("SLP", "Pinned PNG sleep image requires Page Overlay mode, falling back: %s", favorite.c_str());
    return false;
  }

  LOG_ERR("SLP", "Pinned sleep image has unsupported extension: %s", favorite.c_str());
  return false;
}

bool pickRandomSleepImage(SleepImageMode mode, SleepImageSelection& selection, bool validateBmpHeaders, bool bmpOnly) {
  selection.rotation = {};
  FsFile dir;
  std::string sleepDir;
  if (!resolvePreferredSleepDirectory(sleepDir)) return false;

  const bool allowPng = mode == SleepImageMode::Overlay && !bmpOnly;
  ImageFolderIndex::Selection indexedSelection;
  if (ImageFolderIndex::selectShuffled(sleepDir, mode == SleepImageMode::Overlay, validateBmpHeaders, indexedSelection,
                                       bmpOnly)) {
    selection.path = std::move(indexedSelection.path);
    selection.isPng = indexedSelection.isPng;
    APP_STATE.pushRecentSleep(indexedSelection.index);
    APP_STATE.saveToFile();
    selection.rotation = std::move(indexedSelection);
    return true;
  }
  // An exhausted retry subset must not bypass the deck through a random scan.
  if (indexedSelection.noEligibleRemaining) return false;

  // Cache creation is best-effort. Reopen the directory only for the legacy
  // reservoir fallback when the cache could not be loaded or written.
  if (!openPreferredSleepDirectory(dir, sleepDir)) return false;

  // Keep one reservoir for every candidate and one that excludes recent images.
  // This avoids holding the whole directory in RAM or opening every BMP just to
  // parse its header before picking one.
  std::string nonRecentPath;
  uint16_t candidateCount = 0;
  uint16_t selectedIndex = 0;
  uint16_t nonRecentCount = 0;
  uint16_t nonRecentIndex = 0;
  const uint8_t recentWindow = std::min(APP_STATE.recentSleepFill, CrossPointState::SLEEP_RECENT_COUNT);
  const auto setSleepImagePath = [&](std::string& path, std::string_view filename) {
    path = sleepDir;
    path += '/';
    path.append(filename.data(), filename.size());
  };
  char name[500];
  for (auto file = dir.openNextFile(); file; file = dir.openNextFile()) {
    if (file.isDirectory()) {
      file.close();
      continue;
    }

    file.getName(name, sizeof(name));
    const std::string_view filename(name);
    if (filename.empty() || filename.front() == '.') {
      file.close();
      continue;
    }

    const bool isBmp = FsHelpers::hasBmpExtension(filename);
    const bool isPng = allowPng && FsHelpers::hasPngExtension(filename);
    if (!isBmp && !isPng) {
      file.close();
      continue;
    }

    // The normal path defers this SD read until after selection so folders with
    // many wallpapers stay fast. Only use the slower validation pass after a
    // selected BMP failed to render.
    if (isBmp && validateBmpHeaders) {
      Bitmap bitmap(file);
      const BmpReaderError parseResult = bitmap.parseHeaders();
      if (parseResult != BmpReaderError::Ok) {
        LOG_ERR("SLP", "Skipping invalid BMP sleep image %s/%.*s: %s", sleepDir.c_str(),
                static_cast<int>(filename.size()), filename.data(), Bitmap::errorToString(parseResult));
        file.close();
        continue;
      }
    }

    if (candidateCount == UINT16_MAX) {
      file.close();
      continue;
    }

    candidateCount++;
    const uint16_t candidateIndex = candidateCount - 1;
    if (random(candidateCount) == 0) {
      setSleepImagePath(selection.path, filename);
      selectedIndex = candidateIndex;
    }

    if (!APP_STATE.isRecentSleep(candidateIndex, recentWindow)) {
      nonRecentCount++;
      if (random(nonRecentCount) == 0) {
        setSleepImagePath(nonRecentPath, filename);
        nonRecentIndex = candidateIndex;
      }
    }
    file.close();
  }
  dir.close();

  if (candidateCount == 0) {
    return false;
  }

  if (nonRecentCount > 0) {
    selection.path = std::move(nonRecentPath);
    selectedIndex = nonRecentIndex;
  }

  // With fewer images than the recent-history window, every candidate can be
  // recent. Fall back to the all-candidates reservoir so a custom sleep screen
  // still renders.
  APP_STATE.pushRecentSleep(selectedIndex);
  APP_STATE.saveToFile();
  selection.isPng = FsHelpers::hasPngExtension(selection.path);
  return true;
}

// What SleepScreenPass::RecordForRedraw leaves for the SleepScreenPass::Redraw that follows.
constexpr char REDRAW_IMAGE_FILE[] = ORBITINK_DATA_DIR "/sleep_redraw_image.txt";
constexpr char REDRAW_OVERLAY_BACKGROUND_FILE[] = ORBITINK_DATA_DIR "/sleep_redraw_background.bin";
// The random image the sleep screen last drew, and the one a redraw must draw instead of
// picking again. Set by SleepActivity::onEnter() around the render.
std::string lastRandomSleepImage;
std::string replayedRandomSleepImage;

bool selectRandomSleepImage(SleepImageMode mode, SleepImageSelection& selection, bool validateBmpHeaders = false,
                            bool bmpOnly = false) {
  if (!replayedRandomSleepImage.empty()) {
    // Once only: should the recorded image fail now, the fallbacks pick as usual.
    std::string replayed;
    replayed.swap(replayedRandomSleepImage);
    const bool isPng = isPngSleepImagePath(replayed);
    if ((!isPng || (mode == SleepImageMode::Overlay && !bmpOnly)) && Storage.exists(replayed.c_str())) {
      selection.path = std::move(replayed);
      selection.isPng = isPng;
      // Not a draw from the shuffled deck: the first pass already recorded that attempt.
      selection.rotation = {};
      return true;
    }
  }
  if (!pickRandomSleepImage(mode, selection, validateBmpHeaders, bmpOnly)) return false;
  lastRandomSleepImage = selection.path;
  return true;
}

}  // namespace

void SleepActivity::onEnter() {
  Activity::onEnter();
  // A session summary belongs to closing a book, not to waking up.
  SessionSummary::clear();
  if (pass == SleepScreenPass::Redraw) {
    loadRedrawRecord();
  } else if (pass == SleepScreenPass::RecordForRedraw) {
    lastRandomSleepImage.clear();
    recordOverlayBackground();
  }
  renderSleepScreen();
  if (pass == SleepScreenPass::RecordForRedraw) recordRandomImage();
}

bool SleepActivity::rendersQuickResume() const { return SETTINGS.usesQuickResumeSleep(fromTimeout); }

// A Page Overlay is drawn over the screen shown before sleep, which the sync boot never
// draws: keep it for the redraw. The frame buffer still holds it at this point, unless the
// sleep popup could not restore the pixels it covered (showSleepPopup()).
void SleepActivity::recordOverlayBackground() const {
  if (Storage.exists(REDRAW_OVERLAY_BACKGROUND_FILE)) Storage.remove(REDRAW_OVERLAY_BACKGROUND_FILE);
  if (SETTINGS.sleepScreen != CrossPointSettings::SLEEP_SCREEN_MODE::OVERLAY || !canSnapshotOverlayBackground ||
      rendersQuickResume() || (sleepPopupShown && !overlayBackgroundAvailable)) {
    return;
  }
  FsFile file;
  if (!Storage.openFileForWrite("SLP", REDRAW_OVERLAY_BACKGROUND_FILE, file)) return;
  const size_t written = file.write(renderer.getFrameBuffer(), renderer.getBufferSize());
  file.close();
  if (written != renderer.getBufferSize()) {
    LOG_ERR("SLP", "Short write of the overlay background for the sleep screen redraw");
    Storage.remove(REDRAW_OVERLAY_BACKGROUND_FILE);
  }
}

void SleepActivity::recordRandomImage() const {
  if (Storage.exists(REDRAW_IMAGE_FILE)) Storage.remove(REDRAW_IMAGE_FILE);
  if (lastRandomSleepImage.empty()) return;
  FsFile file;
  if (!Storage.openFileForWrite("SLP", REDRAW_IMAGE_FILE, file)) return;
  file.write(reinterpret_cast<const uint8_t*>(lastRandomSleepImage.data()), lastRandomSleepImage.size());
  file.close();
}

// Both records serve one redraw only, so they are removed once read.
void SleepActivity::loadRedrawRecord() {
  // Longer than any path the SD card holds; guards against a corrupt record.
  constexpr size_t MAX_RECORDED_PATH = 512;
  replayedRandomSleepImage.clear();
  FsFile file;
  if (Storage.exists(REDRAW_IMAGE_FILE) && Storage.openFileForRead("SLP", REDRAW_IMAGE_FILE, file)) {
    const size_t size = file.fileSize();
    if (size > 0 && size <= MAX_RECORDED_PATH) {
      replayedRandomSleepImage.resize(size);
      if (file.read(&replayedRandomSleepImage[0], size) != static_cast<int>(size)) {
        replayedRandomSleepImage.clear();
      }
    }
    file.close();
    Storage.remove(REDRAW_IMAGE_FILE);
  }

  if (Storage.exists(REDRAW_OVERLAY_BACKGROUND_FILE) &&
      Storage.openFileForRead("SLP", REDRAW_OVERLAY_BACKGROUND_FILE, file)) {
    const size_t size = renderer.getBufferSize();
    overlayBackgroundLoaded = file.read(renderer.getFrameBuffer(), size) == static_cast<int>(size);
    file.close();
    Storage.remove(REDRAW_OVERLAY_BACKGROUND_FILE);
  }
  // The overlay goes over the recorded screen, or over a blank one like a first pass
  // that had no screen to keep.
  canSnapshotOverlayBackground = overlayBackgroundLoaded;
}

void SleepActivity::renderSleepScreen() {
  monochromeFrame = false;
  const bool renderQuickResume = rendersQuickResume();

  // Sleep screens draw directly, outside ActivityManager's normal render path.
  // Quick Resume and Page Overlay retain the current screen, including its
  // Night Mode output. Generated sleep screens use their normal polarity.
  const bool retainPageColors = renderQuickResume || SETTINGS.sleepScreen == CrossPointSettings::OVERLAY;
  display.setInverted(retainPageColors && SETTINGS.screenInverted != 0);

  if (renderQuickResume) {
    return renderLastScreenSleepScreen();
  }

  const auto sleepScreen = SETTINGS.sleepScreen;
  const bool sleepScreenUsesRecentBooks = sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::READING_STATS_SLEEP ||
                                          sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::MINIMAL_SLEEP ||
                                          sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::MINIMAL_STATS_SLEEP ||
                                          sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::DASHBOARD_SLEEP ||
                                          sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::AGENDA_SLEEP;
  const std::string& recentBookPath = currentBookPath.empty() ? APP_STATE.openEpubPath : currentBookPath;
  if (sleepScreenUsesRecentBooks && !recentBookPath.empty()) {
    RECENT_BOOKS.ensureLoaded();
  }

  // The sleep sync's redraw goes over the sleep screen already on the panel: no popup.
  if (!sleepPopupShown && pass != SleepScreenPass::Redraw) showSleepPopup();
  if (APP_STATE.lastSleepFromReader) renderer.setOrientation(GfxRenderer::Orientation::Portrait);

  switch (sleepScreen) {
    case (CrossPointSettings::SLEEP_SCREEN_MODE::BLANK):
      return renderBlankSleepScreen();
    case (CrossPointSettings::SLEEP_SCREEN_MODE::CUSTOM):
      return renderCustomSleepScreen();
    case (CrossPointSettings::SLEEP_SCREEN_MODE::COVER_OVERLAY):
    case (CrossPointSettings::SLEEP_SCREEN_MODE::COVER):
      return renderCoverSleepScreen();
    case (CrossPointSettings::SLEEP_SCREEN_MODE::COVER_CUSTOM):
      if (APP_STATE.lastSleepFromReader) {
        return renderCoverSleepScreen();
      } else {
        return renderCustomSleepScreen();
      }
    case (CrossPointSettings::SLEEP_SCREEN_MODE::OVERLAY):
      return renderOverlaySleepScreen();
    case (CrossPointSettings::SLEEP_SCREEN_MODE::READING_STATS_SLEEP):
      if (!BookStatsTracking::isEnabled(bookStatsCachePathFor(recentBookPath))) return renderMinimalSleepScreen();
      return renderReadingStatsSleepScreen();
    case (CrossPointSettings::SLEEP_SCREEN_MODE::MINIMAL_SLEEP):
      return renderMinimalSleepScreen();
    case (CrossPointSettings::SLEEP_SCREEN_MODE::MINIMAL_STATS_SLEEP):
      if (!BookStatsTracking::isEnabled(bookStatsCachePathFor(recentBookPath))) return renderMinimalSleepScreen();
      return renderMinimalStatsSleepScreen();
    case (CrossPointSettings::SLEEP_SCREEN_MODE::DASHBOARD_SLEEP):
      return renderDashboardSleepScreen();
    case (CrossPointSettings::SLEEP_SCREEN_MODE::AGENDA_SLEEP):
      return renderAgendaSleepScreen();
    default:
      return renderDefaultSleepScreen();
  }
}

void SleepActivity::showSleepPopup() {
  const auto orientation = renderer.getOrientation();
  if (APP_STATE.lastSleepFromReader) renderer.setOrientation(sleepPopupOrientation);
  // Leave only the panel showing the popup when the final screen needs these pixels.
  const bool quickResume = SETTINGS.usesQuickResumeSleep(fromTimeout);
  const bool overlay = SETTINGS.sleepScreen == CrossPointSettings::OVERLAY && !quickResume;
  const char* message = tr(STR_ENTERING_SLEEP);
  if (GUI.drawPopup(renderer, message, overlay || quickResume).width > 0) {
    overlayBackgroundAvailable = overlay;
  } else if (quickResume) {
    renderLastScreenSleepScreen();
  } else {
    // No scratch for the popup rectangle. Show feedback and rebuild the page on entry.
    GUI.drawPopup(renderer, message);
  }
  renderer.setOrientation(orientation);
  sleepPopupShown = true;
}

bool SleepActivity::rendersBeforeExit() const {
  // Quick Resume handles a visible reader page before the reader exits.
  if (SETTINGS.usesQuickResumeSleep(fromTimeout)) return false;
  // Keep the reader's cleanup first on devices without PSRAM. Covers and custom
  // images can otherwise compete with the reader for scarce internal memory.
  if (!psramHeapAvailable()) return false;
  switch (SETTINGS.sleepScreen) {
    case CrossPointSettings::SLEEP_SCREEN_MODE::DARK:
    case CrossPointSettings::SLEEP_SCREEN_MODE::LIGHT:
    case CrossPointSettings::SLEEP_SCREEN_MODE::BLANK:
    case CrossPointSettings::SLEEP_SCREEN_MODE::CUSTOM:
      return true;
    case CrossPointSettings::SLEEP_SCREEN_MODE::COVER:
    case CrossPointSettings::SLEEP_SCREEN_MODE::COVER_CUSTOM: {
      if (SETTINGS.sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::COVER_CUSTOM &&
          !APP_STATE.lastSleepFromReader) {
        return true;
      }
      const std::string& path = currentBookPath.empty() ? APP_STATE.openEpubPath : currentBookPath;
      if (path.empty()) return true;
      // Uncached covers still need the memory and file handles released on exit.
      const bool cropped = SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP;
      return !SleepCoverAssets::cachedCoverPathFor(path, cropped, bookCoverToneProfile(renderer)).empty();
    }
    default:
      // Stats and overlay screens need the latest persisted reader state.
      return false;
  }
}

namespace {
// Every image, sizing mode and tone keeps its prepared copy, about 200 KB each. Past this many they
// are all dropped, and the ones still in use are prepared again when their turn comes.
constexpr int MAX_PREPARED_SLEEP_IMAGES = 64;

bool isPreparedSleepImage(const char* name) {
  const size_t length = strlen(name);
  return strncmp(name, "sleep_", 6) == 0 && length > 10 && strcmp(name + length - 4, ".bmp") == 0 &&
         strspn(name + 6, "0123456789") == length - 10;
}

void trimPreparedSleepImages() {
  std::vector<std::string> prepared;
  HalFile folder = Storage.open(ORBITINK_DATA_DIR);
  if (!folder || !folder.isDirectory()) return;
  for (HalFile entry = folder.openNextFile(); entry; entry = folder.openNextFile()) {
    char name[64] = {};
    entry.getName(name, sizeof(name));
    if (!entry.isDirectory() && isPreparedSleepImage(name)) prepared.emplace_back(name);
  }
  folder.close();
  if (prepared.size() < MAX_PREPARED_SLEEP_IMAGES) return;
  for (const std::string& name : prepared) Storage.remove((ORBITINK_DATA_DIR "/" + name).c_str());
  LOG_INF("SLP", "Dropped %u prepared sleep images", static_cast<unsigned>(prepared.size()));
}
}  // namespace

bool SleepActivity::renderCustomSleepBmp(const std::string& path) const {
  FsFile file;
  if (!Storage.openFileForRead("SLP", path, file)) {
    LOG_ERR("SLP", "Failed to open custom sleep image: %s", path.c_str());
    return false;
  }
  LOG_INF("SLP", "Loading custom sleep image: %s", path.c_str());
  const auto toneProfile =
      imageToneProfile(renderer.supportsAbsoluteGrayscale() &&
                       SETTINGS.sleepScreenCoverFilter == CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::NO_FILTER);
  const bool crop = SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP;
  uint64_t fingerprint = 0;
  if (!sleepImageFingerprint(file, fingerprint)) {
    file.close();
    return false;
  }
  // Rebuild when the image, screen bounds, sizing mode or tone mapping changes.
  const std::string key = path + '|' + std::to_string(fingerprint) + '|' + std::to_string(renderer.getScreenWidth()) +
                          'x' + std::to_string(renderer.getScreenHeight()) + (crop ? "|c" : "|f") +
                          coverToneSuffix(toneProfile) + panelGrayLevelsTag(toneProfile) + "|v2";
  const std::string cachePath = ORBITINK_DATA_DIR "/sleep_" + std::to_string(std::hash<std::string>{}(key)) + ".bmp";
  if (!Storage.exists(cachePath.c_str())) {
    trimPreparedSleepImages();
    const std::string tmpPath = cachePath + ".tmp";
    FsFile out;
    bool ok = Storage.openFileForWrite("SLP", tmpPath, out) &&
              BmpToBmpConverter::bmpFileToBmpStream(file, out, renderer.getScreenWidth(), renderer.getScreenHeight(),
                                                    crop, toneProfile);
    if (out.isOpen()) ok = out.close() && ok;
    if (ok) ok = Storage.rename(tmpPath.c_str(), cachePath.c_str());
    if (!ok) {
      LOG_ERR("SLP", "Failed to convert custom sleep BMP: %s", path.c_str());
      Storage.remove(tmpPath.c_str());
    }
  }
  // SdFat permits only one reader per path. Release the source before reading
  // either the converted BMP or the original as an allocation/write fallback.
  file.close();
  if (Storage.openFileForRead("SLP", cachePath, file)) {
    Bitmap bitmap(file);
    const bool success = bitmap.parseHeaders() == BmpReaderError::Ok && renderBitmapSleepScreen(bitmap);
    file.close();
    if (success) return true;
    LOG_ERR("SLP", "Failed to render cached sleep BMP: %s", cachePath.c_str());
    Storage.remove(cachePath.c_str());
  }
  LOG_INF("SLP", "Drawing custom sleep BMP directly: %s", path.c_str());
  if (!Storage.openFileForRead("SLP", path, file)) return false;
  Bitmap bitmap(file, true, toneProfile);
  const auto result = bitmap.parseHeaders();
  if (result != BmpReaderError::Ok) {
    LOG_ERR("SLP", "Failed to parse custom sleep BMP %s: %s", path.c_str(), Bitmap::errorToString(result));
    file.close();
    return false;
  }
  const bool success = renderBitmapSleepScreen(bitmap);
  file.close();
  return success;
}

void SleepActivity::renderCustomSleepScreen() const {
  const auto tryRenderSelection = [&](const SleepImageSelection& image) {
    const bool displayed = renderCustomSleepBmp(image.path);
    ImageFolderIndex::recordSleepAttempt(image.rotation, displayed);
    return displayed;
  };

  SleepImageSelection selection;
  if (selectPinnedSleepImage(SleepImageMode::Custom, selection) && tryRenderSelection(selection)) {
    return;
  }

  if (selectRandomSleepImage(SleepImageMode::Custom, selection) && tryRenderSelection(selection)) {
    return;
  }

  // A corrupt BMP should not make an otherwise valid custom folder fall back
  // to the dark default screen. Re-scan only on this error path and choose
  // from the files whose headers are valid.
  if (!selection.path.empty() && selectRandomSleepImage(SleepImageMode::Custom, selection, true) &&
      tryRenderSelection(selection)) {
    return;
  }

  // Look for sleep.bmp on the root of the sd card to determine if we should
  // render a custom sleep screen instead of the default.
  if (renderCustomSleepBmp("/sleep.bmp")) return;

  renderDefaultSleepScreen();
}

// Sleep screens paint with a single HALF refresh (stock parity): the OEM X4
// firmware's only clean refresh in normal operation is the single-pass 0xD7
// sequence, used once for the sleep image. It never runs the multi-flash GC
// waveform (0xF7) that FULL_REFRESH selects (#2471's blinking complaint).
void SleepActivity::renderDefaultSleepScreen() const {
  // Page Overlay can fall back here after keeping the reader's Night Mode.
  display.setInverted(false);
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  const bool r3Brand = OrbitInkUi::brandScreenApplies(mappedInput.hasTouchHardware());
  if (r3Brand) {
    // R3 has no sleep mockup: the boot composition (13-system) without the state line.
    OrbitInkUi::drawBrandScreen(renderer, nullptr);
  } else {
    renderer.clearScreen();
    renderer.drawImage(Logo120, (pageWidth - 120) / 2, (pageHeight - 120) / 2, 120, 120);
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 + 70, tr(STR_ORBITINK), true, EpdFontFamily::BOLD);
    renderer.drawCenteredText(SMALL_FONT_ID, pageHeight / 2 + 95, tr(STR_ORBITINK_TAGLINE));
  }

  // Make sleep screen dark unless light is selected in settings
  const bool lightSleepScreen = SETTINGS.sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::LIGHT;
  if (!lightSleepScreen) {
    renderer.invertScreen();
  }

#ifdef ORBITINK_SHOW_SLEEP_BUILD_INFO
  const std::string buildInfo = std::string(ORBITINK_BUILD_ENV) + " " + AppVersion::version();
  const std::string visibleBuildInfo =
      renderer.truncatedText(SMALL_FONT_ID, buildInfo.c_str(), pageWidth - sleepBuildInfoSideMargin * 2);
  // Below the R3 tagline block, in the state line's place.
  const int buildInfoY = r3Brand ? pageHeight - pageHeight / 8 : pageHeight / 2 + 118;
  renderer.drawCenteredText(SMALL_FONT_ID, buildInfoY, visibleBuildInfo.c_str(), lightSleepScreen);
#endif

  renderer.displayBuffer(SLEEP_REFRESH, TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
  monochromeFrame = true;
}

bool SleepActivity::framesCover() const {
  return SETTINGS.sleepScreen == CrossPointSettings::COVER &&
         SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::FIT &&
         SETTINGS.sleepScreenCoverFilter == CrossPointSettings::NO_FILTER &&
         OrbitInkUi::brandScreenApplies(mappedInput.hasTouchHardware());
}

Rect SleepActivity::coverFrame() const {
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int kWidth = 440, kHeight = 660, kTop = 245;
#else
  constexpr int kWidth = 322, kHeight = 484, kTop = 122;
#endif
  return Rect{(renderer.getScreenWidth() - kWidth) / 2, kTop, kWidth, kHeight};
}

void SleepActivity::drawSleepLabel() const {
  const Rect cover = coverFrame();
  const int baseline = cover.y + cover.height + (ORBITINK_UI_DENSITY_HIGH ? 58 : 35);
  OrbitInkUi::drawText(renderer, OrbitInkType::meta(), Rect{0, baseline - 30, renderer.getScreenWidth(), 40}, baseline,
                       tr(STR_ASLEEP), OrbitInkUi::Align::Center);
}

#if ORBITINK_UI_DENSITY_HIGH
// A soft light over the whole page, the cover in its greys and "Asleep" under it.
void SleepActivity::renderFramedSleepScreen(const std::string& path) const {
  renderer.clearScreen();
  const Rect cover = coverFrame();
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  // An ellipse through the corners, in three steps: deep, light at 55 %, white at 85 %.
  constexpr float kCorner = 1.41421f;
  ToneLayer::Fade fade;
  fade.radial = true;
  fade.x0 = static_cast<int16_t>(width / 2);
  fade.y0 = static_cast<int16_t>(height / 2);
  fade.x1 = static_cast<int16_t>(width / 2 * kCorner * 0.85f);
  fade.y1 = static_cast<int16_t>(height / 2 * kCorner * 0.85f);
  fade.from = OrbitInkTokens::kSurfaceDeep;
  fade.via = OrbitInkTokens::kSurfaceLight;
  fade.viaPercent = 65;
  renderer.toneSurface(0, 0, width, height, fade);
  const std::string picture = FsHelpers::hasEpubExtension(path)
                                  ? BookSheetActivity::smallCover(renderer, path, cover.width, cover.height)
                                  : SleepCoverAssets::cachedCoverPathFor(path, false, bookCoverToneProfile(renderer));
  if (!BookSheetActivity::drawCoverFile(renderer, picture, cover.x, cover.y, cover.width, cover.height))
    OrbitInkUi::drawMissingCover(renderer, cover);
  drawSleepLabel();
  renderer.displayBuffer(SLEEP_REFRESH, TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
}
#else
// A book without a cover: its mark and "Asleep". renderBitmapSleepScreen() frames the others.
void SleepActivity::renderFramedSleepScreen(const std::string&) const {
  renderer.clearScreen();
  const auto& mark = ORBITINK_ICON(book);
  const int middle = renderer.getScreenHeight() / 2 - 20;
  drawLucideIcon(renderer, mark, (renderer.getScreenWidth() - mark.w) / 2, middle - mark.h / 2);
  OrbitInkUi::drawText(renderer, OrbitInkType::meta(), Rect{0, middle + 30, renderer.getScreenWidth(), 40}, middle + 49,
                       tr(STR_ASLEEP), OrbitInkUi::Align::Center);
  renderer.displayBuffer(SLEEP_REFRESH, TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
  monochromeFrame = true;
}
#endif

SleepActivity::BitmapPlacement SleepActivity::prepareSleepBitmap(Bitmap& bitmap) const {
  int x, y;
  const bool framed = framesCover();
  const Rect frame = framed ? coverFrame() : Rect{0, 0, renderer.getScreenWidth(), renderer.getScreenHeight()};
  const auto pageWidth = frame.width;
  const auto pageHeight = frame.height;
  float cropX = 0, cropY = 0;

  // Average source pixels before dithering on the screen-sized grid: skipping
  // pixels can erase thin details, while resizing dithered pixels creates seams.
  const bool fit = SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::FIT;
  if (fit && (bitmap.getWidth() > pageWidth || bitmap.getHeight() > pageHeight)) {
    const float scaleX = static_cast<float>(pageWidth) / bitmap.getWidth();
    const float scaleY = static_cast<float>(pageHeight) / bitmap.getHeight();
    const float scale = std::min(scaleX, scaleY);
    const int targetWidth = static_cast<int>(std::floor((bitmap.getWidth() - 1) * scale)) + 1;
    const int targetHeight = static_cast<int>(std::floor((bitmap.getHeight() - 1) * scale)) + 1;
    bitmap.setDitheredOutputSize(targetWidth, targetHeight);
  }

  if (bitmap.getWidth() > pageWidth || bitmap.getHeight() > pageHeight) {
    // image will scale, make sure placement is right
    float ratio = static_cast<float>(bitmap.getWidth()) / static_cast<float>(bitmap.getHeight());
    const float screenRatio = static_cast<float>(pageWidth) / static_cast<float>(pageHeight);

    if (ratio > screenRatio) {
      // image wider than viewport ratio, scaled down image needs to be centered vertically
      if (SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP) {
        cropX = 1.0f - (screenRatio / ratio);
        ratio = (1.0f - cropX) * static_cast<float>(bitmap.getWidth()) / static_cast<float>(bitmap.getHeight());
      }
      x = 0;
      y = std::round((static_cast<float>(pageHeight) - static_cast<float>(pageWidth) / ratio) / 2);
    } else {
      // image taller than viewport ratio, scaled down image needs to be centered horizontally
      if (SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP) {
        cropY = 1.0f - (ratio / screenRatio);
        ratio = static_cast<float>(bitmap.getWidth()) / ((1.0f - cropY) * static_cast<float>(bitmap.getHeight()));
      }
      x = std::round((static_cast<float>(pageWidth) - static_cast<float>(pageHeight) * ratio) / 2);
      y = 0;
    }
  } else {
    // center the image
    x = (pageWidth - bitmap.getWidth()) / 2;
    y = (pageHeight - bitmap.getHeight()) / 2;
  }

  return {frame.x + x, frame.y + y, pageWidth, pageHeight, cropX, cropY, framed};
}

bool SleepActivity::drawSleepBitmap(Bitmap& bitmap, const BitmapPlacement& placement) const {
  if (bitmap.rewindToData() != BmpReaderError::Ok) {
    LOG_ERR("SLP", "Failed to rewind sleep image");
    return false;
  }
  const auto mode = renderer.getRenderMode();
  const bool filtered = SETTINGS.sleepScreenCoverFilter != CrossPointSettings::NO_FILTER;
  // A filtered cover is monochrome in both absolute gray planes. Switching
  // the render mode to BW here would cancel the active grayscale session.
  renderer.clearScreen(mode == GfxRenderer::BW || renderer.grayPlanesAreAbsolute() ? 0xFF : 0x00);
  const bool success = renderer.drawBitmap(bitmap, placement.x, placement.y, placement.width, placement.height,
                                           placement.cropX, placement.cropY, filtered);
  if (SETTINGS.sleepScreenCoverFilter == CrossPointSettings::INVERTED_BLACK_AND_WHITE) renderer.invertScreen();
  if (placement.framed && mode == GfxRenderer::BW) {
    OrbitInkUi::drawCoverFrame(renderer,
                               drawnBitmapRect(bitmap, placement.x, placement.y, placement.width, placement.height));
    drawSleepLabel();
  }
  return success;
}

bool SleepActivity::renderBitmapSleepScreen(Bitmap& bitmap) const {
  const auto placement = prepareSleepBitmap(bitmap);
  renderer.clearScreen();

  const bool hasGreyscale = bitmap.hasGreyscale() &&
                            SETTINGS.sleepScreenCoverFilter == CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::NO_FILTER;
  const bool absolute = renderer.supportsAbsoluteGrayscale();
  const bool direct = absolute && renderer.supportsDirectGrayscale();

  // Direct grayscale consumes only the two complete gray planes. Other modes
  // still need the B/W base, so only Direct can skip this extra image decode.
  if (!hasGreyscale || !direct) {
    if (!drawSleepBitmap(bitmap, placement)) return false;
  }

  if (!hasGreyscale) {
    renderer.displayBuffer(SLEEP_REFRESH, TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
    monochromeFrame = true;
    return true;
  }

  // Prefer the Direct waveform where the panel implements it: it folds the B/W
  // base into the grayscale pass rather than pushing a separate base refresh
  // first. Cover tone selection is independent of the panel refresh mode.
  if (absolute) {
    if (!(direct ? renderer.displayDirectGrayscaleBase() : renderer.displayAbsoluteGrayscaleBase())) return false;
  } else {
    renderer.displayGrayscaleBase(SLEEP_REFRESH);
  }

  for (const auto mode : {GfxRenderer::GRAYSCALE_LSB, GfxRenderer::GRAYSCALE_MSB}) {
    renderer.setRenderMode(mode);
    if (!drawSleepBitmap(bitmap, placement)) {
      renderer.setRenderMode(GfxRenderer::BW);
      return false;
    }
    if (mode == GfxRenderer::GRAYSCALE_LSB)
      renderer.copyGrayscaleLsbBuffers();
    else
      renderer.copyGrayscaleMsbBuffers();
  }
  renderer.displayGrayBuffer(TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
  renderer.setRenderMode(GfxRenderer::BW);
  return true;
}

void SleepActivity::renderCoverSleepScreen() const {
  const auto renderNoCoverSleepScreen = [this]() {
    if (SETTINGS.sleepScreen == CrossPointSettings::COVER_OVERLAY)
      renderOverlaySleepScreen();
    else if (SETTINGS.sleepScreen == CrossPointSettings::COVER_CUSTOM)
      renderCustomSleepScreen();
    else
      renderDefaultSleepScreen();
  };

  const std::string& path = currentBookPath.empty() ? APP_STATE.openEpubPath : currentBookPath;
  if (path.empty()) {
    return renderNoCoverSleepScreen();
  }
#if ORBITINK_UI_DENSITY_HIGH
  if (framesCover()) return renderFramedSleepScreen(path);
#endif

  const auto toneProfile = bookCoverToneProfile(renderer);
  bool cropped = SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP;
  std::string coverBmpPath = SleepCoverAssets::cachedCoverPathFor(path, cropped, toneProfile);
  if (coverBmpPath.empty() && SleepCoverAssets::prepareFullCoverForPath(path, cropped, &renderer, toneProfile)) {
    coverBmpPath = SleepCoverAssets::cachedCoverPathFor(path, cropped, toneProfile);
  }
  if (coverBmpPath.empty()) {
    return framesCover() ? renderFramedSleepScreen(path) : renderNoCoverSleepScreen();
  }

  FsFile file;
  if (Storage.openFileForRead("SLP", coverBmpPath, file)) {
    // Converted caches already contain panel levels.
    const bool useImageLevels = toneProfile != ImageToneProfile::Legacy;
    Bitmap bitmap(file, useImageLevels, imageToneProfile(useImageLevels));
    if (bitmap.parseHeaders() == BmpReaderError::Ok) {
      LOG_DBG("SLP", "Rendering sleep cover: %s", coverBmpPath.c_str());
      if (SETTINGS.sleepScreen == CrossPointSettings::COVER_OVERLAY) {
        renderOverlaySleepScreen(&bitmap);
        file.close();
        return;
      }
      const bool success = renderBitmapSleepScreen(bitmap);
      file.close();
      if (success) return;
    }
  }

  file.close();
  return renderNoCoverSleepScreen();
}

void SleepActivity::renderReadingStatsSleepScreen() const {
  BookReadingStats bookStats;
  std::string bookTitle = tr(STR_READING_STATS);
  float progressPercent = -1.0f;

  const std::string& path = currentBookPath.empty() ? APP_STATE.openEpubPath : currentBookPath;
  if (!path.empty()) {
    const std::string recentTitle = recentTitleForPath(path);
    bookTitle = recentTitle.empty() ? filenameFromPath(path) : recentTitle;

    bookStats = loadBookStatsForPath(path);
    progressPercent = RecentBookProgress::loadPercent(recentBookForPath(path));
  }

  if (!halClock.isAvailable()) {
    const GlobalReadingStats deviceStats = GlobalReadingStats::load();
    const bool hasSyncedStats = GlobalReadingStats::hasSyncedStats();
    const GlobalReadingStats allDevicesStats =
        hasSyncedStats ? GlobalReadingStats::loadAggregated(deviceStats) : GlobalReadingStats{};
    renderNoRtcCombinedStatsPage(renderer, nullptr, bookTitle, bookStats, progressPercent, false, 0, deviceStats,
                                 hasSyncedStats ? &allDevicesStats : nullptr, false);
  } else {
    renderPerBookStatsPage(renderer, nullptr, bookTitle, bookStats, progressPercent, false, 0, false, false, false);
  }
  if (!sleepCoverFilterInvertsGeneratedScreen()) {
    renderer.invertScreen();
  }
  renderer.displayBuffer(SLEEP_REFRESH, TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
  monochromeFrame = true;
}

void SleepActivity::renderMinimalSleepScreen() const {
  const std::string& path = currentBookPath.empty() ? APP_STATE.openEpubPath : currentBookPath;
  if (path.empty()) {
    return renderDefaultSleepScreen();
  }

  RecentBook book = recentBookForPath(path);
  book.coverBmpPath = SleepCoverAssets::cachedMinimalCoverPathFor(path, renderer);
  if (book.coverBmpPath.empty() && SleepCoverAssets::prepareMinimalCoverForPath(path, renderer)) {
    book.coverBmpPath = SleepCoverAssets::cachedMinimalCoverPathFor(path, renderer);
  }

  const BookReadingStats bookStats = loadBookStatsForPath(path);
  const float progressPercent = RecentBookProgress::loadPercent(book);
  MinimalTheme theme;
  theme.drawSleepScreen(renderer, book,
                        BookStatsTracking::isEnabled(bookStatsCachePathFor(path)) ? &bookStats : nullptr,
                        progressPercent, sleepCoverFilterInvertsGeneratedScreen());
  renderer.displayBuffer(SLEEP_REFRESH, TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
  monochromeFrame = true;
}

void SleepActivity::renderMinimalStatsSleepScreen() const {
  const std::string& path = currentBookPath.empty() ? APP_STATE.openEpubPath : currentBookPath;
  if (path.empty()) {
    return renderDefaultSleepScreen();
  }

  RecentBook book = recentBookForPath(path);
  book.coverBmpPath = SleepCoverAssets::cachedMinimalCoverPathFor(path, renderer, true);
  if (book.coverBmpPath.empty() && SleepCoverAssets::prepareMinimalCoverForPath(path, renderer, true)) {
    book.coverBmpPath = SleepCoverAssets::cachedMinimalCoverPathFor(path, renderer, true);
  }

  const BookReadingStats bookStats = loadBookStatsForPath(path);
  const GlobalReadingStats globalStats = GlobalReadingStats::load();
  const float progressPercent = RecentBookProgress::loadPercent(book);
  MinimalTheme theme;
  theme.drawStatsSleepScreen(renderer, book, &bookStats, &globalStats, progressPercent,
                             sleepCoverFilterInvertsGeneratedScreen());
  renderer.displayBuffer(SLEEP_REFRESH, TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
  monochromeFrame = true;
}

void SleepActivity::renderDashboardSleepScreen() const {
  const std::string& path = currentBookPath.empty() ? APP_STATE.openEpubPath : currentBookPath;
  if (path.empty()) {
    return renderDefaultSleepScreen();
  }

  RecentBook book = recentBookForPath(path);
  const std::string fallbackCoverPath = book.coverBmpPath;
  book.coverBmpPath = SleepCoverAssets::cachedDashboardCoverPathFor(path, renderer);
  if (book.coverBmpPath.empty() && SleepCoverAssets::prepareDashboardCoverForPath(path, renderer)) {
    book.coverBmpPath = SleepCoverAssets::cachedDashboardCoverPathFor(path, renderer);
  }
  if (book.coverBmpPath.empty()) {
    book.coverBmpPath = fallbackCoverPath;
  }

  const BookReadingStats bookStats = loadBookStatsForPath(path);
  const GlobalReadingStats globalStats = GlobalReadingStats::load();
  const float progressPercent = RecentBookProgress::loadPercent(book);
  const std::string chapterTitle = loadChapterTitleForPath(path);
  DashboardTheme theme;
  theme.drawSleepScreen(renderer, book, &bookStats, &globalStats, progressPercent, chapterTitle.c_str(),
                        sleepCoverFilterInvertsGeneratedScreen());
  renderer.displayBuffer(SLEEP_REFRESH, TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
  monochromeFrame = true;
}

// The maintainer's "Veille" mockup (beta.4): today's day in very large serif figures, the
// weekday, day and month under it and a rule, then a picture from the sleep images folder
// cut to the page's width (the book's cover when the folder has none), and at the foot the
// book being read with its progress. Without a trusted clock the date gives way; without
// a book, the picture takes the page.
void SleepActivity::renderAgendaSleepScreen() const {
  using OrbitInkTokens::r3;
  using OrbitInkUi::Align;
  display.setInverted(false);
  renderer.clearScreen();
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int margin = OrbitInkTokens::kMargin;
  const int lineWidth = width - 2 * margin;
  int y = r3(40);

  ReadingStatsDateTime now;
  if (getCurrentLocalReadingStatsDateTimeAnyClock(now) && now.date.isValid()) {
    // The day: ChareInk figures from a digits-only face sized for each screen (~12 KB on
    // the A4, ~23 KB on the 4 Plus); scaled-up text glyphs came out stepped.
    char day[4];
    snprintf(day, sizeof(day), "%u", static_cast<unsigned>(now.date.day));
    const int dayBaseline = y + renderer.getFontAscenderSize(SERIF_DIGITS_FONT_ID) * 7 / 8;
    renderer.drawText(SERIF_DIGITS_FONT_ID, margin - r3(4),
                      dayBaseline - renderer.getFontAscenderSize(SERIF_DIGITS_FONT_ID), day, true);
    y = dayBaseline + r3(10);
    char date[64];
    BookOrbitHomeText::formatLongDate(now.date, date, sizeof(date));
    const int font = display_charset::fits(date) ? SERIF_FONT_ID : UI_12_FONT_ID;
    OrbitInkUi::drawText(renderer, font, Rect{margin, y, lineWidth, r3(44)}, y + r3(34), date, Align::Start,
                         EpdFontFamily::BOLD);
    y += r3(52);
  }
  OrbitInkUi::drawRule(renderer, margin, y, lineWidth);
  y += r3(20);

  const std::string& path = currentBookPath.empty() ? APP_STATE.openEpubPath : currentBookPath;
  const bool hasBook = !path.empty();
  const int footHeight = hasBook ? r3(150) : 0;
  const Rect band{margin, y, lineWidth, height - y - footHeight - r3(24)};

  // The picture: a sleep image converted once to the band's size (cropped to fill it).
  bool pictured = false;
  SleepImageSelection selection;
  if (band.height > r3(120) &&
      (selectPinnedSleepImage(SleepImageMode::Custom, selection) ||
       selectRandomSleepImage(SleepImageMode::Custom, selection)) &&
      !selection.isPng) {
    // Edge to edge, like the mockup.
    pictured = drawAgendaPicture(selection.path, Rect{0, band.y, width, band.height});
    ImageFolderIndex::recordSleepAttempt(selection.rotation, pictured);
  }

  RecentBook book;
  if (hasBook) {
    book = recentBookForPath(path);
    if (!pictured) {
      // No picture: the book's cover, centred in the band at 2:3.
      Rect cover{0, band.y, band.height * 2 / 3, band.height};
      if (cover.width > band.width) {
        cover.width = band.width;
        cover.height = band.width * 3 / 2;
      }
      cover.x = (width - cover.width) / 2;
      pictured = drawAgendaCover(path, cover);
    }
  }
  if (!hasBook) {
    if (!pictured)
      OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{margin, band.y, lineWidth, r3(30)}, band.y + r3(24),
                           tr(STR_ORBITINK_TAGLINE), Align::Center);
    renderer.displayBuffer(SLEEP_REFRESH, TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
    monochromeFrame = true;
    return;
  }

  // The foot: small cover, title in the serif, author, percentage and track.
  const int footTop = height - footHeight;
  const Rect small{margin, footTop + r3(14), r3(88), r3(116)};
  if (!drawAgendaCover(path, small)) renderer.drawRect(small.x, small.y, small.width, small.height, true);
  const int textX = small.x + small.width + r3(20);
  const int textWidth = width - margin - textX;
  const char* title = book.title.empty() ? path.c_str() : book.title.c_str();
  const int titleFont = display_charset::fits(title) ? SERIF_FONT_ID : TITLE_FONT_ID;
  const float progress = RecentBookProgress::loadPercent(book);
  const bool known = RecentBookProgress::hasPercent(progress);
  OrbitInkUi::drawText(renderer, titleFont, Rect{textX, footTop + r3(14), textWidth, r3(44)}, footTop + r3(46), title,
                       Align::Start, EpdFontFamily::BOLD);
  const int percentWidth = known ? r3(70) : 0;
  if (!book.author.empty())
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{textX, footTop + r3(56), textWidth - percentWidth, r3(28)},
                         footTop + r3(78), book.author.c_str());
  if (known) {
    const std::string percent = RecentBookProgress::formatPercent(progress);
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID,
                         Rect{width - margin - percentWidth, footTop + r3(56), percentWidth, r3(28)}, footTop + r3(78),
                         percent.c_str(), Align::End);
    OrbitInkUi::drawProgress(renderer, Rect{textX, footTop + r3(100), textWidth, r3(6)},
                             static_cast<int>(progress * 10.0f + 0.5f));
  }
  renderer.displayBuffer(SLEEP_REFRESH, TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
  monochromeFrame = true;
}

// A sleep image cut to `band` (cropped to fill), converted once and kept beside the other
// converted sleep images; false when it cannot be read or converted.
bool SleepActivity::drawAgendaPicture(const std::string& path, const Rect& band) const {
  FsFile file;
  if (!Storage.openFileForRead("SLP", path, file)) return false;
  uint64_t fingerprint = 0;
  if (!sleepImageFingerprint(file, fingerprint)) {
    file.close();
    return false;
  }
  const auto toneProfile = imageToneProfile(false);
  const std::string key = path + '|' + std::to_string(fingerprint) + '|' + std::to_string(band.width) + 'x' +
                          std::to_string(band.height) + "|agenda" + coverToneSuffix(toneProfile) +
                          panelGrayLevelsTag(toneProfile);
  const std::string cachePath = ORBITINK_DATA_DIR "/sleep_" + std::to_string(std::hash<std::string>{}(key)) + ".bmp";
  if (!Storage.exists(cachePath.c_str())) {
    trimPreparedSleepImages();
    const std::string tmpPath = cachePath + ".tmp";
    FsFile out;
    bool ok = Storage.openFileForWrite("SLP", tmpPath, out) &&
              BmpToBmpConverter::bmpFileToBmpStream(file, out, band.width, band.height, true, toneProfile);
    if (out.isOpen()) ok = out.close() && ok;
    if (ok) ok = Storage.rename(tmpPath.c_str(), cachePath.c_str());
    if (!ok) {
      LOG_ERR("SLP", "Agenda: cannot convert %s", path.c_str());
      Storage.remove(tmpPath.c_str());
      file.close();
      return false;
    }
  }
  file.close();  // one reader per path on the card
  if (!Storage.openFileForRead("SLP", cachePath, file)) return false;
  Bitmap bitmap(file);
  bool drawn = false;
  if (bitmap.parseHeaders() == BmpReaderError::Ok) {
    // Centred in the band: the conversion keeps the ratio and may come out smaller.
    const int x = band.x + std::max(0, (band.width - bitmap.getWidth()) / 2);
    const int y = band.y + std::max(0, (band.height - bitmap.getHeight()) / 2);
    drawn = renderer.drawBitmap(bitmap, x, y, band.width, band.height);
  }
  file.close();
  if (!drawn) Storage.remove(cachePath.c_str());
  return drawn;
}

// The book's cover at `cover`'s size, converted once into its cache; framed in ink.
bool SleepActivity::drawAgendaCover(const std::string& path, const Rect& cover) const {
  if (!FsHelpers::hasEpubExtension(path)) return false;
  std::string thumb = Epub(path, ORBITINK_DATA_DIR).getAdaptiveThumbBmpPath(cover.width, cover.height);
  if (!Storage.exists(thumb.c_str())) {
    Epub epub(path, ORBITINK_DATA_DIR);
    if (!epub.load(true, true, Epub::XLocationLoadMode::Skip) ||
        !epub.generateAdaptiveThumbBmp(cover.width, cover.height, &renderer, SETTINGS.getReaderFontId())) {
      LOG_ERR("SLP", "Agenda: no cover thumbnail for %s", path.c_str());
      return false;
    }
  }
  HalFile file = Storage.open(thumb.c_str(), O_RDONLY);
  if (!file) return false;
  bool drawn = false;
  Bitmap bitmap(file);
  if (bitmap.parseHeaders() == BmpReaderError::Ok) {
    drawn = renderer.drawBitmap(bitmap, cover.x, cover.y, cover.width, cover.height);
    // The frame sits on the picture's edge; the caller outlines a missing one.
    if (drawn) {
      const Rect edge = drawnBitmapRect(bitmap, cover.x, cover.y, cover.width, cover.height);
      renderer.drawRect(edge.x, edge.y, edge.width, edge.height, true);
    }
  }
  file.close();
  return drawn;
}

void SleepActivity::renderLastScreenSleepScreen() const {
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer);
  if (ReaderUtils::readerDarkModeEnabled()) {
    renderer.drawImageInverted(MoonIcon, safe.x, safe.y + safe.height - MOONICON_HEIGHT, MOONICON_WIDTH,
                               MOONICON_HEIGHT);
  } else {
    renderer.drawImage(MoonIcon, safe.x, safe.y + safe.height - MOONICON_HEIGHT, MOONICON_WIDTH, MOONICON_HEIGHT);
  }
  // Only the moon differs from the displayed frame, so a differential FAST
  // update avoids the flashing clean pass on an inverted night-mode page.
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

void SleepActivity::renderBlankSleepScreen() const {
  renderer.clearScreen();
  renderer.displayBuffer(SLEEP_REFRESH, TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
  monochromeFrame = true;
}

void SleepActivity::renderOverlaySleepScreen(Bitmap* cover) const {
  // Overlay pictures always use portrait orientation regardless of the reader's orientation preference.
  const auto savedOrientation = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Portrait);
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  const bool shouldUseReaderPageBackground = !cover && canSnapshotOverlayBackground;
  const std::string path = shouldUseReaderPageBackground
                               ? (currentBookPath.empty() ? APP_STATE.openEpubPath : currentBookPath)
                               : std::string{};

  auto renderSavedReaderPage = [&]() -> bool {
    if (path.empty()) {
      return false;
    }

    if (FsHelpers::checkFileExtension(path, ".txt")) {
      return TxtReaderActivity::drawCurrentPageToBuffer(path, renderer);
    }
    if (FsHelpers::checkFileExtension(path, ".epub")) {
      return EpubReaderActivity::drawCurrentPageToBuffer(path, renderer);
    }
    return false;
  };
  const bool backgroundSupportsGrayscale =
      FsHelpers::checkFileExtension(path, ".txt") || FsHelpers::checkFileExtension(path, ".epub");
  bool backgroundWasRebuilt = false;
  bool backgroundAvailable = false;

  const BitmapPlacement coverPlacement = cover ? prepareSleepBitmap(*cover) : BitmapPlacement{};
  const auto redrawCover = [&]() { return !cover || drawSleepBitmap(*cover, coverPlacement); };

  // The popup restored its rectangle in the draw buffer. If that failed, rebuild the saved page.
  if (cover) {
    backgroundAvailable = redrawCover();
  } else if (overlayBackgroundAvailable) {
    backgroundAvailable = true;
  } else if (overlayBackgroundLoaded) {
    backgroundAvailable = true;
  } else if (shouldUseReaderPageBackground && !path.empty()) {
    backgroundWasRebuilt = renderSavedReaderPage();
    backgroundAvailable = backgroundWasRebuilt;

    if (!backgroundWasRebuilt) {
      LOG_DBG("SLP", "Page re-render failed, using white background");
      renderer.clearScreen();
    }
  } else {
    LOG_DBG("SLP", "No current screen snapshot available for overlay sleep screen");
    renderer.clearScreen();
  }

  // Remove the live battery strip from the preserved/reconstructed reader page so the
  // overlay sleep screen still shows chapter/progress details without the battery glance target.
  if (shouldUseReaderPageBackground && backgroundAvailable) {
    hideOverlayBatteryStrip(renderer);
  }

  // Step 2: Load the overlay image using the same selection logic as renderCustomSleepScreen.
  // BMP: white pixels are skipped (transparent via drawBitmap), black pixels composited on top.
  // PNG: pixels with alpha < 128 are skipped; opaque pixels are drawn with their grayscale value.
  bool pngOverlayGrayscaleDisplayed = false;
  bool pngOverlayFallbackMustUseDefault = false;
  auto tryDrawOverlay = [&](const std::string& filename) -> OverlayDrawResult {
    FsFile file;
    if (!Storage.openFileForRead("SLP", filename, file)) {
      if (Storage.exists(filename.c_str())) {
        LOG_ERR("SLP", "BMP overlay exists but could not be opened: %s", filename.c_str());
        return OverlayDrawResult::Failed;
      }
      LOG_DBG("SLP", "BMP overlay not found: %s", filename.c_str());
      return OverlayDrawResult::NotFound;
    }
    // Keep dithering off here: error diffusion can make nominally white
    // transparent pixels visible over the preserved reader page.
    Bitmap bitmap(file);
    const BmpReaderError parseResult = bitmap.parseHeaders();
    if (parseResult != BmpReaderError::Ok) {
      LOG_ERR("SLP", "BMP overlay header parse failed for %s: %s", filename.c_str(),
              Bitmap::errorToString(parseResult));
      file.close();
      return OverlayDrawResult::Failed;
    }

    int x, y;
    float cropX = 0, cropY = 0;
    if (bitmap.getWidth() > pageWidth || bitmap.getHeight() > pageHeight) {
      float ratio = static_cast<float>(bitmap.getWidth()) / static_cast<float>(bitmap.getHeight());
      const float screenRatio = static_cast<float>(pageWidth) / static_cast<float>(pageHeight);
      if (ratio > screenRatio) {
        x = 0;
        y = std::round((static_cast<float>(pageHeight) - static_cast<float>(pageWidth) / ratio) / 2);
      } else {
        x = std::round((static_cast<float>(pageWidth) - static_cast<float>(pageHeight) * ratio) / 2);
        y = 0;
      }
    } else {
      x = (pageWidth - bitmap.getWidth()) / 2;
      y = (pageHeight - bitmap.getHeight()) / 2;
    }

    // Draw without clearScreen so the reader page remains in the frame buffer beneath
    LOG_INF("SLP", "Drawing BMP overlay: %s", filename.c_str());
    if (!redrawCover() || !renderer.drawBitmap(bitmap, x, y, pageWidth, pageHeight, cropX, cropY)) {
      file.close();
      return OverlayDrawResult::Failed;
    }
    if (cover && cover->hasGreyscale() && SETTINGS.sleepScreenCoverFilter == CrossPointSettings::NO_FILTER &&
        renderer.supportsAbsoluteGrayscale() &&
        (renderer.supportsDirectGrayscale() ? renderer.displayDirectGrayscaleBase()
                                            : renderer.displayAbsoluteGrayscaleBase())) {
      bool success = true;
      for (const auto mode : {GfxRenderer::GRAYSCALE_LSB, GfxRenderer::GRAYSCALE_MSB}) {
        renderer.setRenderMode(mode);
        if (!redrawCover() || bitmap.rewindToData() != BmpReaderError::Ok) {
          success = false;
          break;
        }
        // Keep the absolute session active while applying the same black mask
        // to both planes; white overlay pixels leave the cover untouched.
        if (!renderer.drawBitmap(bitmap, x, y, pageWidth, pageHeight, cropX, cropY, true)) {
          success = false;
          break;
        }
        if (mode == GfxRenderer::GRAYSCALE_LSB)
          renderer.copyGrayscaleLsbBuffers();
        else
          renderer.copyGrayscaleMsbBuffers();
      }
      if (!success) {
        renderer.setRenderMode(GfxRenderer::BW);
        pngOverlayFallbackMustUseDefault = true;
        file.close();
        return OverlayDrawResult::Failed;
      }
      renderer.displayGrayBuffer(TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
      renderer.setRenderMode(GfxRenderer::BW);
      pngOverlayGrayscaleDisplayed = true;
    }
    file.close();
    return OverlayDrawResult::Drawn;
  };

  auto tryDrawPngOverlay = [&](const std::string& filename) -> OverlayDrawResult {
    if (!Storage.exists(filename.c_str())) {
      LOG_DBG("SLP", "PNG overlay not found: %s", filename.c_str());
      return OverlayDrawResult::NotFound;
    }

    // The reader activity has already released its document/layout state, and
    // Page Overlay has captured the page framebuffer. Its active SD-font glyph
    // cache is therefore regenerable and not needed for the final sleep frame.
    // Free it before PNGdec requests its contiguous decode buffer.
    const uint32_t freeBeforeRelease = ESP.getFreeHeap();
    const uint32_t maxAllocBeforeRelease = ESP.getMaxAllocHeap();
    if (renderer.releaseSdCardFontForLowMemory(SETTINGS.getReaderFontId())) {
      LOG_DBG("SLP", "Released reader font cache for PNG overlay: free=%u->%u maxAlloc=%u->%u", freeBeforeRelease,
              ESP.getFreeHeap(), maxAllocBeforeRelease, ESP.getMaxAllocHeap());
    }

    constexpr size_t MIN_FREE_HEAP = 60 * 1024;  // PNG decoder ~42 KB + overhead
    if (ESP.getFreeHeap() < MIN_FREE_HEAP) {
      LOG_ERR("SLP", "Not enough heap for PNG overlay decoder: %u free, need %u for %s", ESP.getFreeHeap(),
              static_cast<unsigned>(MIN_FREE_HEAP), filename.c_str());
      return OverlayDrawResult::Failed;
    }
    auto png = std::unique_ptr<PNG>(new (std::nothrow) PNG());
    if (!png) {
      LOG_ERR("SLP", "Failed to allocate PNG overlay decoder for %s", filename.c_str());
      return OverlayDrawResult::Failed;
    }

    int rc = png->open(filename.c_str(), pngSleepOpen, pngSleepClose, pngSleepRead, pngSleepSeek, pngOverlayDraw);
    if (rc != PNG_SUCCESS) {
      LOG_ERR("SLP", "PNG overlay open failed for %s: %d", filename.c_str(), rc);
      png->close();
      return OverlayDrawResult::Failed;
    }

    const int srcW = png->getWidth(), srcH = png->getHeight();
    float yScale = 1.0f;
    int dstW = srcW, dstH = srcH;
    if (srcW > pageWidth || srcH > pageHeight) {
      const float scaleX = (float)pageWidth / srcW, scaleY = (float)pageHeight / srcH;
      const float scale = (scaleX < scaleY) ? scaleX : scaleY;
      dstW = (int)(srcW * scale);
      dstH = (int)(srcH * scale);
      yScale = (float)dstH / srcH;
    }

    PngOverlayCtx ctx;
    ctx.renderer = &renderer;
    ctx.screenW = pageWidth;
    ctx.screenH = pageHeight;
    ctx.srcWidth = srcW;
    ctx.dstWidth = dstW;
    ctx.dstX = (pageWidth - dstW) / 2;
    ctx.dstY = (pageHeight - dstH) / 2;
    ctx.yScale = yScale;
    ctx.lastDstY = -1;
    ctx.transparentColor = -2;  // will be resolved on first draw callback (after tRNS is parsed)
    ctx.pngObj = png.get();

    if (!redrawCover()) {
      png->close();
      return OverlayDrawResult::Failed;
    }
    LOG_INF("SLP", "Drawing PNG overlay: %s", filename.c_str());
    rc = png->decode(&ctx, 0);
    png->close();
    if (rc != PNG_SUCCESS) {
      LOG_ERR("SLP", "PNG overlay decode failed for %s: %d", filename.c_str(), rc);
      return OverlayDrawResult::Failed;
    }

    const bool absolute = renderer.supportsAbsoluteGrayscale();
    if (!absolute) return OverlayDrawResult::Drawn;
    if (!(renderer.supportsDirectGrayscale() ? renderer.displayDirectGrayscaleBase()
                                             : renderer.displayAbsoluteGrayscaleBase())) {
      return OverlayDrawResult::Drawn;
    }

    // Absolute gray planes preserve the reader page underneath transparent PNG
    // pixels while rewriting each opaque pixel at its exact four-level tone.
    bool lsbCopied = false;
    const auto grayscaleFallback = [&]() {
      renderer.setRenderMode(GfxRenderer::BW);
      // Cover redraws replace the original BW frame before decoding the first
      // gray plane. Rebuild the plain cover even if that first decode failed.
      const bool mustRebuild = cover || lsbCopied;
      if (mustRebuild) {
        renderer.clearScreen();
        pngOverlayFallbackMustUseDefault = true;
      }
      return mustRebuild ? OverlayDrawResult::Failed : OverlayDrawResult::Drawn;
    };
    for (const auto mode : {GfxRenderer::GRAYSCALE_LSB, GfxRenderer::GRAYSCALE_MSB}) {
      png.reset();
      png = std::unique_ptr<PNG>(new (std::nothrow) PNG());
      if (!png) {
        LOG_ERR("SLP", "Failed to allocate PNG grayscale decoder for %s", filename.c_str());
        return grayscaleFallback();
      }
      rc = png->open(filename.c_str(), pngSleepOpen, pngSleepClose, pngSleepRead, pngSleepSeek, pngOverlayDraw);
      if (rc != PNG_SUCCESS) {
        LOG_ERR("SLP", "PNG grayscale open failed for %s: %d", filename.c_str(), rc);
        png->close();
        return grayscaleFallback();
      }

      ctx.pngObj = png.get();
      ctx.lastDstY = -1;
      ctx.transparentColor = -2;
      renderer.setRenderMode(mode);
      if (!redrawCover()) {
        png->close();
        return grayscaleFallback();
      }
      rc = png->decode(&ctx, 0);
      png->close();
      if (rc != PNG_SUCCESS) {
        LOG_ERR("SLP", "PNG grayscale decode failed for %s: %d", filename.c_str(), rc);
        return grayscaleFallback();
      }
      if (mode == GfxRenderer::GRAYSCALE_LSB) {
        renderer.copyGrayscaleLsbBuffers();
        lsbCopied = true;
      } else {
        renderer.copyGrayscaleMsbBuffers();
      }
    }
    renderer.displayGrayBuffer(TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
    renderer.setRenderMode(GfxRenderer::BW);
    pngOverlayGrayscaleDisplayed = true;
    return OverlayDrawResult::Drawn;
  };

  bool overlayDrawn = false;
  bool overlayCandidateFailed = false;
  SleepImageSelection selection;
  auto trySelectedOverlay = [&](const SleepImageSelection& image) {
    LOG_INF("SLP", "Selected overlay image: %s", image.path.c_str());
    const OverlayDrawResult result = image.isPng ? tryDrawPngOverlay(image.path) : tryDrawOverlay(image.path);
    overlayDrawn = result == OverlayDrawResult::Drawn;
    overlayCandidateFailed = overlayCandidateFailed || result == OverlayDrawResult::Failed;
    ImageFolderIndex::recordSleepAttempt(image.rotation, overlayDrawn);
  };

  if (selectPinnedSleepImage(SleepImageMode::Overlay, selection)) {
    trySelectedOverlay(selection);
  }
  if (!overlayDrawn && !pngOverlayFallbackMustUseDefault &&
      selectRandomSleepImage(SleepImageMode::Overlay, selection)) {
    trySelectedOverlay(selection);
  }

  // Page Overlay can mix PNGs and BMPs. PNG decoding needs a sizeable
  // temporary buffer while the reader page is still resident, so an otherwise
  // valid PNG can fail on C3 devices. Try another folder image before using
  // the root/default fallback: use BMP-only after a PNG failure, or validate
  // BMP headers after a failed BMP selection.
  if (!overlayDrawn && !pngOverlayFallbackMustUseDefault && overlayCandidateFailed && !selection.path.empty() &&
      selectRandomSleepImage(SleepImageMode::Overlay, selection,
                             /*validateBmpHeaders=*/!selection.isPng,
                             /*bmpOnly=*/selection.isPng)) {
    trySelectedOverlay(selection);
  }

  if (!overlayDrawn && !pngOverlayFallbackMustUseDefault) {
    const OverlayDrawResult result = tryDrawOverlay("/sleep.bmp");
    overlayDrawn = result == OverlayDrawResult::Drawn;
    overlayCandidateFailed = overlayCandidateFailed || result == OverlayDrawResult::Failed;
  }
  if (!overlayDrawn && !pngOverlayFallbackMustUseDefault) {
    const OverlayDrawResult result = tryDrawPngOverlay("/sleep.png");
    overlayDrawn = result == OverlayDrawResult::Drawn;
    overlayCandidateFailed = overlayCandidateFailed || result == OverlayDrawResult::Failed;
  }

  if (!overlayDrawn) {
    if (cover) {
      renderer.setRenderMode(GfxRenderer::BW);
      const bool success = renderBitmapSleepScreen(*cover);
      renderer.setOrientation(savedOrientation);
      if (!success) renderDefaultSleepScreen();
      return;
    }
    if (overlayCandidateFailed) {
      LOG_ERR("SLP", "Overlay image was found but could not be drawn; falling back to default sleep screen");
      renderer.setOrientation(savedOrientation);
      return renderDefaultSleepScreen();
    }
    if (!backgroundAvailable) {
      LOG_DBG("SLP", "No overlay image or current screen snapshot available, falling back to default sleep screen");
      renderer.setOrientation(savedOrientation);
      return renderDefaultSleepScreen();
    }
    LOG_DBG("SLP", "No overlay image found, displaying background without overlay");
  }

  renderer.setOrientation(savedOrientation);
  if (pngOverlayGrayscaleDisplayed) return;
  // The grayscale re-render has no mask for the overlay image. If an overlay was
  // drawn, keep the composited BW frame intact instead of painting page glyphs
  // over the sleep image.
  const bool shouldRunGrayscalePass = shouldUseReaderPageBackground && backgroundSupportsGrayscale && !overlayDrawn &&
                                      (backgroundWasRebuilt || (overlayBackgroundAvailable && !path.empty()));
  renderer.displayBuffer(SLEEP_REFRESH, !shouldRunGrayscalePass && TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);

  if (!shouldRunGrayscalePass) {
    return;
  }

  if (!renderer.storeBwBuffer()) {
    LOG_ERR("SLP", "Overlay: failed to store BW buffer for grayscale pass");
    return;
  }

  renderer.setRenderMode(GfxRenderer::GRAYSCALE_LSB);
  if (!renderSavedReaderPage()) {
    LOG_ERR("SLP", "Overlay: failed to rebuild page for grayscale LSB pass");
    renderer.setRenderMode(GfxRenderer::BW);
    renderer.restoreBwBuffer();
    return;
  }
  renderer.copyGrayscaleLsbBuffers();

  renderer.setRenderMode(GfxRenderer::GRAYSCALE_MSB);
  if (!renderSavedReaderPage()) {
    LOG_ERR("SLP", "Overlay: failed to rebuild page for grayscale MSB pass");
    renderer.setRenderMode(GfxRenderer::BW);
    renderer.restoreBwBuffer();
    return;
  }
  renderer.copyGrayscaleMsbBuffers();

  renderer.displayGrayBuffer(TURN_OFF_SCREEN_AFTER_SLEEP_REFRESH);
  renderer.setRenderMode(GfxRenderer::BW);
  renderer.restoreBwBuffer();
}
