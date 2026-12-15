#include "SleepCoverAssets.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <StoragePaths.h>
#include <Txt.h>

#include <cstdint>

#include "CrossPointSettings.h"
#include "components/UITheme.h"
#include "components/themes/dashboard/DashboardTheme.h"
#include "components/themes/minimal/MinimalTheme.h"

namespace {

bool shouldPrepareFullCover() {
  return SETTINGS.sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::COVER ||
         SETTINGS.sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::COVER_CUSTOM ||
         SETTINGS.sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::COVER_OVERLAY;
}

bool shouldPrepareMinimalCover() {
  return SETTINGS.sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::MINIMAL_SLEEP ||
         SETTINGS.sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::MINIMAL_STATS_SLEEP;
}

bool shouldPrepareDashboardCover() {
  return SETTINGS.sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::DASHBOARD_SLEEP;
}

bool fileExists(const std::string& path) { return !path.empty() && Storage.exists(path.c_str()); }

int readerFontIdForRenderer(const GfxRenderer* renderer) { return renderer ? SETTINGS.getReaderFontId() : 0; }

}  // namespace

namespace SleepCoverAssets {

bool prepareTxt(const Txt& txt) {
  if (!shouldPrepareFullCover() && !shouldPrepareMinimalCover() && !shouldPrepareDashboardCover()) {
    return true;
  }
  return txt.generateCoverBmp();
}

bool prepareFullCoverForPath(const std::string& bookPath, const bool cropped, const GfxRenderer* renderer,
                             ImageToneProfile toneProfile) {
  if (bookPath.empty()) {
    return false;
  }

  if (FsHelpers::hasEpubExtension(bookPath)) {
    Epub epub(bookPath, ORBITINK_DATA_DIR);
    if (!epub.load(/*buildIfMissing=*/false, /*skipLoadingCss=*/true, Epub::XLocationLoadMode::Skip)) {
      return false;
    }
    return epub.generateCoverBmp(cropped, renderer, readerFontIdForRenderer(renderer), toneProfile);
  }
  if (FsHelpers::hasTxtExtension(bookPath) || FsHelpers::hasMarkdownExtension(bookPath)) {
    Txt txt(bookPath, ORBITINK_DATA_DIR);
    return txt.generateCoverBmp(toneProfile);
  }
  return false;
}

bool prepareMinimalCoverForPath(const std::string& bookPath, const GfxRenderer& renderer, const bool statsSleep) {
  const auto coverRect = MinimalTheme::getSleepCoverRect(renderer, statsSleep);
  if (bookPath.empty() || coverRect.width <= 0 || coverRect.height <= 0) {
    return false;
  }

  if (FsHelpers::hasEpubExtension(bookPath)) {
    Epub epub(bookPath, ORBITINK_DATA_DIR);
    if (!epub.load(/*buildIfMissing=*/true, /*skipLoadingCss=*/true, Epub::XLocationLoadMode::Skip)) {
      return false;
    }
    return epub.generateAdaptiveThumbBmp(coverRect.width, coverRect.height, &renderer,
                                         readerFontIdForRenderer(&renderer));
  }
  if (FsHelpers::hasTxtExtension(bookPath) || FsHelpers::hasMarkdownExtension(bookPath)) {
    Txt txt(bookPath, ORBITINK_DATA_DIR);
    return txt.generateCoverBmp();
  }
  return false;
}

bool prepareDashboardCoverForPath(const std::string& bookPath, const GfxRenderer& renderer) {
  const auto coverRect = DashboardTheme::getSleepCoverRect(renderer);
  if (bookPath.empty() || coverRect.width <= 0 || coverRect.height <= 0) {
    return false;
  }

  if (FsHelpers::hasEpubExtension(bookPath)) {
    Epub epub(bookPath, ORBITINK_DATA_DIR);
    if (!epub.load(/*buildIfMissing=*/true, /*skipLoadingCss=*/true, Epub::XLocationLoadMode::Skip)) {
      return false;
    }
    return epub.generateAdaptiveThumbBmp(coverRect.width, coverRect.height, &renderer,
                                         readerFontIdForRenderer(&renderer));
  }
  if (FsHelpers::hasTxtExtension(bookPath) || FsHelpers::hasMarkdownExtension(bookPath)) {
    Txt txt(bookPath, ORBITINK_DATA_DIR);
    return txt.generateCoverBmp();
  }
  return false;
}

std::string reusableCoverPathFor(const std::string& bookPath) {
  if (FsHelpers::hasEpubExtension(bookPath)) {
    return Epub(bookPath, ORBITINK_DATA_DIR).getThumbBmpPath();
  }
  if (FsHelpers::hasTxtExtension(bookPath) || FsHelpers::hasMarkdownExtension(bookPath)) {
    return Txt(bookPath, ORBITINK_DATA_DIR).getCoverBmpPath();
  }
  return {};
}

std::string cachedCoverPathFor(const std::string& bookPath, const bool cropped, ImageToneProfile toneProfile) {
  std::string coverPath;
  if (FsHelpers::hasEpubExtension(bookPath)) {
    coverPath = Epub(bookPath, ORBITINK_DATA_DIR).getCoverBmpPath(cropped, toneProfile);
  } else if (FsHelpers::hasTxtExtension(bookPath) || FsHelpers::hasMarkdownExtension(bookPath)) {
    coverPath = Txt(bookPath, ORBITINK_DATA_DIR).getCoverBmpPath(toneProfile);
  }

  return fileExists(coverPath) ? coverPath : std::string{};
}

std::string cachedMinimalCoverPathFor(const std::string& bookPath, const GfxRenderer& renderer, const bool statsSleep) {
  const auto coverRect = MinimalTheme::getSleepCoverRect(renderer, statsSleep);
  if (coverRect.width <= 0 || coverRect.height <= 0) return {};
  if (FsHelpers::hasEpubExtension(bookPath)) {
    const Epub epub(bookPath, ORBITINK_DATA_DIR);
    const std::string coverPath = epub.getAdaptiveThumbBmpPath(coverRect.width, coverRect.height);
    return fileExists(coverPath) ? epub.getThumbBmpPath() : std::string{};
  }

  const std::string reusablePath = reusableCoverPathFor(bookPath);
  const std::string coverPath = UITheme::getCoverThumbPath(reusablePath, coverRect.width, coverRect.height, false);
  return fileExists(coverPath) ? reusablePath : std::string{};
}

std::string cachedDashboardCoverPathFor(const std::string& bookPath, const GfxRenderer& renderer) {
  const auto coverRect = DashboardTheme::getSleepCoverRect(renderer);
  if (coverRect.width <= 0 || coverRect.height <= 0) return {};
  if (FsHelpers::hasEpubExtension(bookPath)) {
    const Epub epub(bookPath, ORBITINK_DATA_DIR);
    const std::string coverPath = epub.getAdaptiveThumbBmpPath(coverRect.width, coverRect.height);
    return fileExists(coverPath) ? epub.getThumbBmpPath() : std::string{};
  }

  const std::string reusablePath = reusableCoverPathFor(bookPath);
  const std::string coverPath = UITheme::getCoverThumbPath(reusablePath, coverRect.width, coverRect.height, false);
  return fileExists(coverPath) ? reusablePath : std::string{};
}

}  // namespace SleepCoverAssets
