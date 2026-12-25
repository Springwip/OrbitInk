#ifdef SIMULATOR

#include "SimulatorSmokeTest.h"

#include <AppVersion.h>
#include <ArduinoJson.h>
#include <Bitmap.h>
#include <BookOrbitAnnotationStore.h>
#include <BookOrbitBookmarkStore.h>
#include <BookOrbitCredentialStore.h>
#include <DiagnosticsLog.h>
#include <Epub.h>
#include <Epub/Page.h>
#include <Epub/WordSpacing.h>
#include <Epub/blocks/TextBlock.h>
#include <Epub/hyphenation/Hyphenator.h>
#include <Epub/parsers/ChapterHtmlSlimParser.h>
#include <FsHelpers.h>
#include <HalScalableFont.h>
#include <HalScreenCalibration.h>
#include <HalStorage.h>
#include <KOReaderCredentialStore.h>
#include <LibraryBuilder.h>
#include <LibraryIndexFile.h>
#include <Logging.h>
#include <SDL.h>
#include <ScalableBuiltins.h>
#include <SdCardFont.h>
#include <StoragePaths.h>
#include <SupportInfo.h>
#include <TraceLog.h>
#include <TraceTiming.h>
#include <Utf8.h>
#include <WiFi.h>
#include <builtinFonts/bitter_12_regular.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <memory>
#include <thread>
#include <vector>

#include "AppCapabilities.h"
#include "AssetDownloadSmokeTest.h"
#include "BookFontSystem.h"
#include "BookmarkListSmokeTest.h"
#include "BookmarkStore.h"
#include "ClippingSelectionSmokeTest.h"
#include "ClippingStore.h"
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "DataLayoutSmokeTest.h"
#include "DeviceCapabilities.h"
#include "FilenameFontSystem.h"
#include "FontInstaller.h"
#include "GlobalActions.h"
#include "HyphenationPackStore.h"
#include "InputFocus.h"
#include "MappedInputManager.h"
#include "OpdsCatalogSmokeTest.h"
#include "PluginSmokeTest.h"
#include "ReadingUploadSmokeTest.h"
#include "RecentBooksStore.h"
#include "RedrawTouchSmokeTest.h"
#include "ReleaseNotes.h"
#include "SdCardFontSystem.h"
#include "SettingsList.h"
#include "SilentRestart.h"
#include "SimulatorWallClock.h"
#include "StatsUploadSmokeTest.h"
#include "SupportInfoExport.h"
#include "TtfRenderProfileStore.h"
#include "UpstreamFeatureSmokeTest.h"
#include "WifiCredentialStore.h"
#include "activities/Activity.h"
#include "activities/ActivityManager.h"
#include "activities/boot_sleep/SleepActivity.h"
#include "activities/boot_sleep/SleepCoverAssets.h"
#include "activities/home/AlertActivity.h"
#include "activities/home/BookActions.h"
#include "activities/home/FileBrowserActivity.h"
#include "activities/home/HomeActivity.h"
#include "activities/home/RecentBookProgress.h"
#include "activities/home/SavedItemsHomeActivity.h"
#include "activities/library/LibraryActivity.h"
#include "activities/network/CrossPointWebServerActivity.h"
#include "activities/network/NearbyBookTransferActivity.h"
#include "activities/network/NetworkModeSelectionActivity.h"
#include "activities/network/StatsUploadActivity.h"
#include "activities/network/UsbDriveActivity.h"
#include "activities/network/WifiSelectionActivity.h"
#include "activities/reader/BookLoadingFeedback.h"
#include "activities/reader/BookStatsActivity.h"
#include "activities/reader/BookStatsView.h"
#include "activities/reader/DictionaryDefinitionActivity.h"
#include "activities/reader/DictionaryWordSelectActivity.h"
#include "activities/reader/EndOfBookOptions.h"
#include "activities/reader/EpubReaderActivity.h"
#include "activities/reader/EpubReaderBookmarkListActivity.h"
#include "activities/reader/EpubReaderChapterSelectionActivity.h"
#include "activities/reader/EpubReaderClippingListActivity.h"
#include "activities/reader/EpubReaderDrawerActivity.h"
#include "activities/reader/EpubReaderFootnotesActivity.h"
#include "activities/reader/EpubReaderPercentSelectionActivity.h"
#include "activities/reader/EpubReaderUtils.h"
#include "activities/reader/KOReaderSyncActivity.h"
#include "activities/reader/QrDisplayActivity.h"
#include "activities/reader/ReaderButtonShortcuts.h"
#include "activities/reader/ReaderFontLoading.h"
#include "activities/reader/ReaderRuling.h"
#include "activities/reader/ReaderUtils.h"
#include "activities/reader/TxtReaderActivity.h"
#include "activities/reader/bookorbit/BookOrbitRemotePosition.h"
#include "activities/settings/AboutActivity.h"
#include "activities/settings/AssetDownloadActivity.h"
#include "activities/settings/BookOrbitSettingsActivity.h"
#include "activities/settings/DictionarySelectActivity.h"
#include "activities/settings/FontDownloadActivity.h"
#include "activities/settings/FontSelectionActivity.h"
#include "activities/settings/FrontlightTimePickerActivity.h"
#include "activities/settings/HyphenationManagerActivity.h"
#include "activities/settings/KOReaderSettingsActivity.h"
#include "activities/settings/KeyboardLayoutsActivity.h"
#include "activities/settings/OpdsServerListActivity.h"
#include "activities/settings/OtaUpdateActivity.h"
#include "activities/settings/QuickActionsActivity.h"
#include "activities/settings/ReleaseNotesActivity.h"
#include "activities/settings/ScreenCalibrationActivity.h"
#include "activities/settings/SettingsActivity.h"
#include "activities/settings/SettingsBackupActivity.h"
#include "activities/settings/StatusBarSettingsActivity.h"
#include "activities/util/ConfirmationActivity.h"
#include "activities/util/FrontlightPanelActivity.h"
#include "activities/util/IntervalSelectionActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "activities/util/OptionSelectionActivity.h"
#include "components/CompactHeader.h"
#include "components/HeaderDate.h"
#include "components/OrbitInkUi.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/themes/bookorbit/BookOrbitHomeLayout.h"
#include "components/themes/dashboard/DashboardTheme.h"
#include "components/themes/minimal/MinimalTheme.h"
#include "diagnostics/Diagnostics.h"
#include "diagnostics/Trace.h"
#include "reading/BookReadingStats.h"
#include "reading/ProgressRecord.h"
#include "simulator/SimulatorHomeKeyInput.h"
#include "sync/BookSyncFile.h"
#include "sync/SyncIds.h"
#include "sync/SyncParked.h"
#include "sync/SyncPending.h"
#include "sync/SyncState.h"
#include "util/BookContentId.h"
#include "util/ButtonShortcutController.h"
#include "util/Dictionary.h"
#include "util/DictionaryRegistry.h"
#include "util/ImageDisplayMode.h"
#include "util/LocalTime.h"
#include "util/NextBookFinder.h"
#include "util/WordSelectNavigator.h"

extern ActivityManager activityManager;
extern GfxRenderer renderer;
extern MappedInputManager mappedInputManager;
extern bool dispatchButtonShortcut(const ButtonShortcutController::Result& result);
extern CrossPointSettings::SHORT_PWRBTN getPowerButtonAction();

// beta.3 n° 4: OrbitInk is the only theme and settings no longer hold one. The smoke's
// former theme passes map onto the two kinds of screens a device shows: OrbitInk's
// (BOOKORBIT) and the button screens of a reader without working touch, the former Minimal
// theme's (MINIMAL; Classic and Lyra passes run there too).
namespace smoke_theme {
enum : uint8_t { CLASSIC = 0, LYRA = 1, MINIMAL = 5, BOOKORBIT = 8, COUNT = 9 };
}
static uint8_t smokeThemeValue = smoke_theme::BOOKORBIT;
static void setSmokeTheme(const uint8_t theme) {
  smokeThemeValue = theme;
  UITheme::simulatorButtonScreens = theme != smoke_theme::BOOKORBIT;
}
static bool smokeFromJson(JsonVariantConst doc, const bool importingCrossPoint = false) {
  return SETTINGS.fromJson(doc, importingCrossPoint);
}
static bool smokeLoadSettings() { return SETTINGS.loadFromFile(); }

// Use a detached reader so these boundary checks cannot race its render task.
struct EpubReaderCompletionSmokeTest {
  static std::optional<uint32_t> statusAnchor;
  // T-BAR: the reader's own status bars, drawn by EpubReaderActivity::renderStatusBar() over a
  // blank screen, for a matrix of bar settings at a series of reading positions (first pages,
  // further pages, the next chapters, and back). Every capture is a full-screen PGM; two
  // builds that compute the bars the same way produce byte-identical files.
  // Clock and Date are left out: they follow the wall clock.
  static bool statusBarCharacterization(EpubReaderActivity& reader, void (*capture)(const char*)) {
    using Item = ReaderStatusBarItem;
    using C = ReaderStatusBarConfig;
    struct Bars {
      const char* name;
      ReaderStatusBarConfig top;
      ReaderStatusBarConfig bottom;
    };
    std::vector<Bars> matrix;
    {
      Bars bars{"default", SETTINGS.topReaderStatusBar, SETTINGS.bottomReaderStatusBar};
      matrix.push_back(bars);
    }
    {
      Bars bars{"all-items", {}, {}};
      bars.top.slots[C::LEFT_FIRST] = Item::ChapterPageCount;
      bars.top.slots[C::LEFT_SECOND] = Item::StablePageNumber;
      bars.top.slots[C::CENTER] = Item::TitleChapter;
      bars.top.slots[C::RIGHT_FIRST] = Item::BookProgressPercentage;
      bars.top.slots[C::RIGHT_SECOND] = Item::ChapterProgressPercentage;
      bars.top.progressBar = CrossPointSettings::CHAPTER_PROGRESS;
      bars.bottom.slots[C::LEFT_FIRST] = Item::TimeLeftChapter;
      bars.bottom.slots[C::CENTER] = Item::TitleBook;
      bars.bottom.slots[C::RIGHT_FIRST] = Item::TimeLeftBook;
      bars.bottom.slots[C::RIGHT_SECOND] = Item::Battery;
      bars.bottom.progressBar = CrossPointSettings::BOOK_PROGRESS;
      matrix.push_back(bars);
    }
    {
      Bars bars{"centered-decimals", {}, {}};
      bars.top.slots[C::LEFT_FIRST] = Item::TitleBook;
      bars.top.slots[C::CENTER] = Item::ChapterProgressPercentage;
      bars.top.slots[C::RIGHT_FIRST] = Item::BookProgressPercentage;
      bars.top.centered = true;
      bars.top.separator = ReaderStatusBarSeparator::Pipe;
      bars.top.percentageFormat = CrossPointSettings::BOOK_PERCENTAGE_TWO_DECIMALS;
      bars.top.progressBar = CrossPointSettings::HIDE_PROGRESS;
      bars.bottom.slots[C::LEFT_FIRST] = Item::Battery;
      bars.bottom.slots[C::CENTER] = Item::ChapterPageCount;
      bars.bottom.slots[C::RIGHT_FIRST] = Item::StablePageNumber;
      bars.bottom.centered = true;
      bars.bottom.percentageFormat = CrossPointSettings::BOOK_PERCENTAGE_ONE_DECIMAL;
      bars.bottom.batteryStyle = ReaderStatusBarBatteryStyle::PercentOnly;
      bars.bottom.progressBar = CrossPointSettings::BOOK_PROGRESS;
      bars.bottom.progressBarThickness = CrossPointSettings::PROGRESS_BAR_THICK;
      matrix.push_back(bars);
    }
    const auto savedTop = SETTINGS.topReaderStatusBar;
    const auto savedBottom = SETTINGS.bottomReaderStatusBar;
    int captured = 0;
    const auto captureAll = [&](const std::string& position) {
      RenderLock lock;
      if (!reader.section) return false;
      for (const auto& bars : matrix) {
        SETTINGS.topReaderStatusBar = bars.top;
        SETTINGS.bottomReaderStatusBar = bars.bottom;
        renderer.clearScreen();
        reader.renderStatusBar();
        LOG_INF("SMOKE", "T-BAR %s %s: spine=%d page=%d/%d building=%d partial=%d", position.c_str(), bars.name,
                reader.currentSpineIndex, reader.section->currentPage, reader.section->pageCount,
                reader.section->isBuilding() ? 1 : 0, reader.section->isPartial() ? 1 : 0);
        capture(("tbar-" + position + "-" + bars.name).c_str());
        ++captured;
      }
      SETTINGS.topReaderStatusBar = savedTop;
      SETTINGS.bottomReaderStatusBar = savedBottom;
      return true;
    };
    const auto turn = [&](const bool forward) {
      reader.pageTurn(forward, "status_bar_characterization");
      activityManager.requestUpdateAndWait();
    };
    if (!captureAll("open")) return false;
    int step = 0;
    for (const int page : {1, 2, 5}) {
      while (step < page) {
        turn(true);
        ++step;
      }
      if (!captureAll("page-" + std::to_string(page))) return false;
    }
    // On into the next two chapters: their first page, then one more.
    for (int chapter = 1; chapter <= 2; ++chapter) {
      const int spine = reader.currentSpineIndex;
      for (int guard = 0; guard < 400 && reader.currentSpineIndex == spine; ++guard) turn(true);
      if (reader.currentSpineIndex == spine) break;
      if (!captureAll("chapter-" + std::to_string(chapter) + "-first")) return false;
      turn(true);
      if (!captureAll("chapter-" + std::to_string(chapter) + "-second")) return false;
    }
    // Back across the chapter boundary: the previous chapter's last page.
    const int spine = reader.currentSpineIndex;
    for (int guard = 0; guard < 400 && reader.currentSpineIndex == spine; ++guard) turn(false);
    if (!captureAll("back-previous-chapter")) return false;
    activityManager.requestUpdateAndWait();
    LOG_INF("SMOKE", "T-BAR: %d status bar captures", captured);
    return captured > 0;
  }
  // T-POS: BookOrbit positions minted by the reader for bookmarks and highlights -- directly,
  // as when one is added off the render task, and through the per-chapter backfills that run
  // from render() -- and the page recomposed after each framebuffer loan. The positions and
  // the clipping texts go to a text file; the page before and after each mint is captured.
  // Two builds that mint the same way produce identical files. identityEpoch follows the
  // wall clock, so only whether it is set is written.
  static bool positionCharacterization(EpubReaderActivity& reader, void (*capture)(const char*), const char* dumpPath) {
    constexpr uint32_t BASE_TIMESTAMP = 1767225600U;  // 2026-01-01, a plausible creation date
    BOOKORBIT_STORE.setServerUrl("http://127.0.0.1:9");
    BOOKORBIT_STORE.setCredentials("tpos", "tpos");
    const auto turn = [&](const bool forward) {
      reader.pageTurn(forward, "position_characterization");
      activityManager.requestUpdateAndWait();
    };
    const auto capturePage = [&](const std::string& name) {
      RenderLock lock;
      capture(("tpos-" + name).c_str());
    };
    struct PageText {
      int spine = -1;
      int page = 0;
      int pageCount = 0;
      uint16_t paragraph = UINT16_MAX;
      std::string words;
      std::string chapterTitle;
    };
    // The first words of the current page's first text line, as a clipping would hold them.
    const auto currentPageText = [&](const size_t maxWords) {
      PageText text;
      RenderLock lock;
      if (!reader.section) return text;
      text.spine = reader.currentSpineIndex;
      text.page = reader.section->currentPage;
      text.pageCount = reader.section->pageCount;
      if (const auto paragraph = reader.section->getParagraphIndexForPage(static_cast<uint16_t>(text.page))) {
        text.paragraph = *paragraph;
      }
      if (auto page = reader.section->loadPage(text.page)) {
        size_t words = 0;
        for (const auto& element : page->elements) {
          if (element->getTag() != TAG_PageLine) continue;
          const auto& line = static_cast<const PageLine&>(*element);
          if (!line.getBlock()) continue;
          const auto& block = *line.getBlock();
          for (uint16_t i = 0; i < block.wordCount() && words < maxWords; ++i) {
            const char* word = block.wordText(i);
            if (!word || !*word || *word == ' ') continue;
            if (!text.words.empty()) text.words += ' ';
            text.words += word;
            ++words;
          }
          if (words > 0) break;
        }
      }
      const int tocIndex = reader.epub->getTocIndexForSpineIndex(text.spine);
      if (tocIndex != -1) text.chapterTitle = reader.epub->getTocItem(tocIndex).title;
      return text;
    };
    const auto addBookmark = [&](const PageText& at, const float progress, const uint32_t timestamp) {
      return BOOKMARKS.addBookmark(static_cast<uint16_t>(at.spine), progress, at.pageCount, at.chapterTitle.c_str(),
                                   at.paragraph, at.words.c_str(), timestamp) == BookmarkStore::AddResult::Added;
    };
    const auto addClipping = [&](const PageText& at, const uint16_t paragraph, const std::string& text,
                                 const uint32_t timestamp) {
      return CLIPPINGS.addClipping(static_cast<uint16_t>(at.spine), static_cast<uint16_t>(at.page),
                                   static_cast<uint16_t>(at.page), static_cast<uint16_t>(at.pageCount), 0, 0, 0,
                                   at.chapterTitle.c_str(), paragraph, text, UINT16_MAX, 0, UINT32_MAX, UINT32_MAX,
                                   timestamp) == ClippingStore::AddResult::Added;
    };
    const auto mintName = [](const EpubReaderActivity::PositionMint mint) {
      return mint == EpubReaderActivity::PositionMint::Done       ? "done"
             : mint == EpubReaderActivity::PositionMint::Deferred ? "deferred"
                                                                  : "skipped";
    };
    std::string log;
    char line[256];

    // Direct mints, off the render task, on the chapter's second page.
    turn(true);
    const PageText here = currentPageText(6);
    if (here.spine < 0 || here.words.empty()) return false;
    std::snprintf(line, sizeof(line), "page spine=%d page=%d/%d paragraph=%u words=%s\n", here.spine, here.page,
                  here.pageCount, static_cast<unsigned>(here.paragraph), here.words.c_str());
    log += line;
    capturePage("direct-before");
    const float progress = static_cast<float>(here.page) / static_cast<float>(here.pageCount);
    if (!addBookmark(here, progress, BASE_TIMESTAMP + 1)) return false;
    log += std::string("direct bookmark: ") + mintName(reader.recordBookmarkPosition(BOOKMARKS.getBookmarks().back())) +
           "\n";
    capturePage("direct-bookmark");
    struct Highlight {
      const char* name;
      uint16_t paragraph;
      std::string text;
      uint32_t timestamp;
    };
    const std::vector<Highlight> highlights = {
        {"matching", here.paragraph, here.words, BASE_TIMESTAMP + 2},
        {"unmatched", here.paragraph, "zzqx tpos nomatch", BASE_TIMESTAMP + 3},
        {"no-paragraph", UINT16_MAX, here.words, BASE_TIMESTAMP + 4},
    };
    for (const auto& highlight : highlights) {
      const size_t index = CLIPPINGS.clippingCount();
      if (!addClipping(here, highlight.paragraph, highlight.text, highlight.timestamp)) return false;
      log += std::string("direct highlight ") + highlight.name + ": " +
             mintName(reader.recordAnnotationPosition(index, highlight.paragraph, highlight.text)) + "\n";
      capturePage(std::string("direct-") + highlight.name);
    }

    // Backfills: marks with no position in the next chapter, minted one per chapter visit.
    const int firstSpine = reader.currentSpineIndex;
    for (int guard = 0; guard < 400 && reader.currentSpineIndex == firstSpine; ++guard) turn(true);
    if (reader.currentSpineIndex == firstSpine) return false;
    const int nextSpine = reader.currentSpineIndex;
    const PageText next = currentPageText(5);
    std::snprintf(line, sizeof(line), "next spine=%d page=%d/%d paragraph=%u words=%s\n", next.spine, next.page,
                  next.pageCount, static_cast<unsigned>(next.paragraph), next.words.c_str());
    log += line;
    capturePage("backfill-before");
    if (!addBookmark(next, 0.0f, BASE_TIMESTAMP + 11)) return false;
    if (next.pageCount > 2 && !addBookmark(next, 2.0f / static_cast<float>(next.pageCount), BASE_TIMESTAMP + 12)) {
      return false;
    }
    if (!addClipping(next, next.paragraph, next.words, BASE_TIMESTAMP + 13)) return false;
    if (!addClipping(next, next.paragraph, "zzqx tpos backfill", BASE_TIMESTAMP + 14)) return false;
    for (int visit = 1; visit <= 3; ++visit) {
      // Leave the chapter and come back: each return is a new visit, so the backfills run again.
      for (int guard = 0; guard < 400 && reader.currentSpineIndex == nextSpine; ++guard) turn(false);
      for (int guard = 0; guard < 400 && reader.currentSpineIndex != nextSpine; ++guard) turn(true);
      if (reader.currentSpineIndex != nextSpine) return false;
      capturePage("backfill-visit-" + std::to_string(visit));
    }

    // What the stores hold now.
    std::vector<BookOrbitBookmarkRecord> bookmarks;
    std::vector<BookOrbitAnnotationRecord> annotations;
    const std::string dir = BookContentId::bookStateDir(reader.epub->getPath());
    BookOrbitBookmarkStore::readAll(dir, bookmarks);
    BookOrbitAnnotationStore::readAll(dir, annotations);
    std::sort(bookmarks.begin(), bookmarks.end(),
              [](const auto& a, const auto& b) { return a.timestamp < b.timestamp; });
    std::sort(annotations.begin(), annotations.end(),
              [](const auto& a, const auto& b) { return a.timestamp < b.timestamp; });
    for (const auto& record : bookmarks) {
      std::snprintf(line, sizeof(line), "bookmark ts=+%u spine=%u epoch=%s pos=", record.timestamp - BASE_TIMESTAMP,
                    static_cast<unsigned>(record.spineIndex),
                    record.identityEpoch == record.timestamp ? "timestamp" : (record.identityEpoch ? "set" : "0"));
      log += line + record.pos + "\n";
    }
    for (const auto& record : annotations) {
      std::snprintf(line, sizeof(line),
                    "annotation ts=+%u spine=%u paragraph=%u epoch=%s pos0=", record.timestamp - BASE_TIMESTAMP,
                    static_cast<unsigned>(record.spineIndex), static_cast<unsigned>(record.paragraphIndex),
                    record.identityEpoch ? "set" : "0");
      log += line + record.pos0 + " pos1=" + record.pos1 + "\n";
    }
    for (size_t i = 0; i < CLIPPINGS.clippingCount(); ++i) {
      const Clipping* clipping = CLIPPINGS.clippingAt(i);
      std::string text;
      if (!clipping || !CLIPPINGS.readClippingText(i, text)) continue;
      std::snprintf(line, sizeof(line),
                    "clipping ts=+%u spine=%u paragraph=%u text=", clipping->timestamp - BASE_TIMESTAMP,
                    static_cast<unsigned>(clipping->spineIndex), static_cast<unsigned>(clipping->paragraphIndex));
      log += line + text + "\n";
    }
    FILE* out = std::fopen(dumpPath, "wb");
    if (!out) return false;
    std::fwrite(log.data(), 1, log.size(), out);
    std::fclose(out);
    LOG_INF("SMOKE", "T-POS: %u bookmark and %u highlight positions", static_cast<unsigned>(bookmarks.size()),
            static_cast<unsigned>(annotations.size()));
    return !bookmarks.empty() && !annotations.empty();
  }
  // T-OPEN: how the reader opens a chapter -- from scratch with incremental and full-section
  // indexing, from its cache, deep inside a chapter that is not built yet, with a build
  // cancelled by Back, and at the end of the book. Each case writes the section state the
  // render leaves (spine, page, page count, partial, building, the page's text offset) to a
  // text file and captures the screen; the runner keeps the reader's [ERS] log lines. Two
  // builds that open chapters the same way produce identical files. The simulator has heap to
  // spare, so the low-memory fallbacks and the silent restart are not reached here.
  static bool openingCharacterization(EpubReaderActivity& reader, void (*capture)(const char*), const char* dumpPath) {
    LOG_INF("SMOKE", "T-OPEN start");
    std::string log;
    char line[256];
    // The background build advances in the reader's loop(), as it does between page turns.
    const auto waitForBuild = [&]() {
      for (int i = 0; i < 2000; ++i) {
        {
          RenderLock lock;
          if (!reader.section || !reader.section->isBuilding()) return;
        }
        reader.loop();
      }
    };
    const auto record = [&](const char* name) {
      activityManager.requestUpdateAndWait();
      waitForBuild();
      RenderLock lock;
      if (!reader.section) {
        std::snprintf(line, sizeof(line), "%s: spine=%d no section cancel=%d\n", name, reader.currentSpineIndex,
                      reader.sectionBuildCancelRequested.load() ? 1 : 0);
      } else {
        const auto offset = reader.section->getVisibleTextOffsetForPage(
            static_cast<uint16_t>(std::max(0, reader.section->currentPage)));
        std::snprintf(line, sizeof(line), "%s: spine=%d page=%d/%d partial=%d building=%d offset=%ld\n", name,
                      reader.currentSpineIndex, reader.section->currentPage, reader.section->pageCount,
                      reader.section->isPartial() ? 1 : 0, reader.section->isBuilding() ? 1 : 0,
                      offset ? static_cast<long>(*offset) : -1L);
      }
      log += line;
      LOG_INF("SMOKE", "T-OPEN %s", line);
      capture(("topen-" + std::string(name)).c_str());
    };
    // Opens spine at page through a fresh section, as a chapter change does.
    const auto open = [&](const int spine, const int page, const bool clearCache) {
      RenderLock lock;
      if (clearCache && reader.section && reader.currentSpineIndex == spine) reader.section->clearCache();
      reader.section.reset();
      reader.currentSpineIndex = spine;
      reader.nextPageNumber = page;
      reader.pendingPageJump.reset();
      reader.requestUpdate();
    };
    const uint8_t savedIndexing = SETTINGS.indexingMethod;
    int spines = 0;
    {
      RenderLock lock;
      spines = reader.epub->getSpineItemsCount();
    }
    if (spines < 4) return false;
    const int deepSpine = spines > 4 ? 4 : spines - 1;

    SETTINGS.indexingMethod = CrossPointSettings::INDEXING_INCREMENTAL;
    open(1, 0, false);
    record("incremental-first");
    open(1, 0, true);
    record("incremental-cold");
    open(1, 0, false);
    record("incremental-cached");
    open(2, 0, false);
    activityManager.requestUpdateAndWait();
    waitForBuild();
    open(2, 6, true);
    record("incremental-cold-deep");
    {
      RenderLock lock;
      reader.pendingPageJump = static_cast<uint16_t>(UINT16_MAX);
      reader.section.reset();
      reader.currentSpineIndex = 2;
      reader.requestUpdate();
    }
    record("incremental-last-page");

    SETTINGS.indexingMethod = CrossPointSettings::INDEXING_FULL_SECTION;
    open(3, 0, false);
    activityManager.requestUpdateAndWait();
    waitForBuild();
    open(3, 0, true);
    record("full-cold");
    open(3, 2, false);
    record("full-cached-page");

    // A Back during the build: the build stops where it is and the page is not drawn.
    SETTINGS.indexingMethod = CrossPointSettings::INDEXING_INCREMENTAL;
    open(deepSpine, 0, false);
    activityManager.requestUpdateAndWait();
    waitForBuild();
    open(deepSpine, 0, true);
    reader.sectionBuildCancelRequested.store(true);
    record("cancelled-by-back");
    reader.sectionBuildCancelRequested.store(false);
    open(deepSpine, 0, false);
    record("after-cancel");

    {
      RenderLock lock;
      reader.section.reset();
      reader.currentSpineIndex = spines;
      reader.requestUpdate();
    }
    record("end-of-book");
    open(0, 0, false);
    record("back-to-start");
    SETTINGS.indexingMethod = savedIndexing;

    FILE* out = std::fopen(dumpPath, "wb");
    if (!out) return false;
    std::fwrite(log.data(), 1, log.size(), out);
    std::fclose(out);
    return true;
  }
  // T-ANCHOR: links to an id in another chapter, opened as a full jump (no note preview).
  // The fixture's chapter 2 ends with a paragraph id (ORBITPNOTE) and a <span> id
  // (ORBITSPANNOTE) a few pages in. Each case writes the page the jump lands on and
  // whether the target word is on it; the runner keeps the reader's [ERS] log lines.
  // Every jump must reach its target; a missing id stays on the chapter's first page.
  static bool anchorCharacterization(EpubReaderActivity& reader, void (*capture)(const char*), const char* dumpPath) {
    LOG_INF("SMOKE", "T-ANCHOR start");
    std::string log;
    char line[256];
    const auto waitForBuild = [&]() {
      for (int i = 0; i < 2000; ++i) {
        {
          RenderLock lock;
          if (!reader.section || !reader.section->isBuilding()) return;
        }
        reader.loop();
      }
    };
    const auto settle = [&]() {
      activityManager.requestUpdateAndWait();
      waitForBuild();
    };
    // Returns whether the shown page holds the marker word.
    const auto record = [&](const char* name, const char* marker) {
      settle();
      RenderLock lock;
      bool found = false;
      int page = -1;
      if (reader.section) {
        page = reader.section->currentPage;
        if (const auto shown = reader.section->loadPage(page)) {
          std::string words;
          shown->forEachTextLine(
              [](const PageTextLine& line, void* raw) {
                auto& out = *static_cast<std::string*>(raw);
                for (uint16_t i = 0; i < line.block->wordCount(); ++i) {
                  out += ' ';
                  out += line.block->wordText(i);
                }
                return true;
              },
              &words);
          found = words.find(marker) != std::string::npos;
        }
      }
      std::snprintf(line, sizeof(line), "%s: spine=%d page=%d/%d marker=%d\n", name, reader.currentSpineIndex, page,
                    reader.section ? static_cast<int>(reader.section->pageCount) : -1, found ? 1 : 0);
      log += line;
      LOG_INF("SMOKE", "T-ANCHOR %s", line);
      capture(("tanchor-" + std::string(name)).c_str());
      return found;
    };
    const auto open = [&](const int spine, const bool clearCache) {
      {
        RenderLock lock;
        reader.section.reset();
        reader.currentSpineIndex = spine;
        reader.nextPageNumber = 0;
        reader.pendingPageJump.reset();
        reader.requestUpdate();
      }
      settle();
      if (clearCache) {
        RenderLock lock;
        if (reader.section) reader.section->clearCache();
        reader.section.reset();
      }
    };
    // From chapter 1, a full jump to an id of chapter 2 (spine 1).
    const auto jump = [&](const char* id, const bool clearTargetCache) {
      if (clearTargetCache) open(1, true);
      open(0, false);
      reader.navigateToHref(std::string("chapter2.xhtml#") + id, false, false);
    };
    const uint8_t savedIndexing = SETTINGS.indexingMethod;
    SETTINGS.indexingMethod = CrossPointSettings::INDEXING_INCREMENTAL;
    jump("orbit-p-note", true);
    const bool paragraphCold = record("p-cold", "ORBITPNOTE");
    jump("orbit-p-note", false);
    const bool paragraphCached = record("p-cached", "ORBITPNOTE");
    jump("orbit-span-note", true);
    const bool spanCold = record("span-cold", "ORBITSPANNOTE");
    // Chapter 2 left half built by an ordinary opening, which knows nothing of the span.
    open(1, true);
    open(1, false);
    jump("orbit-span-note", false);
    const bool spanPartial = record("span-partial", "ORBITSPANNOTE");
    jump("orbit-span-note", false);
    const bool spanPartialAgain = record("span-partial-again", "ORBITSPANNOTE");
    jump("no-such-id", false);
    record("missing", "ORBITPNOTE");
    jump("no-such-id", false);
    record("missing-again", "ORBITPNOTE");
    // With full-section indexing, reading chapter 1 builds chapter 2 in the background:
    // a finished cache made before any link asked for the span.
    SETTINGS.indexingMethod = CrossPointSettings::INDEXING_FULL_SECTION;
    jump("orbit-span-note", true);
    const bool spanPrefetched = record("span-prefetched", "ORBITSPANNOTE");
    jump("orbit-span-note", false);
    const bool spanPrefetchedAgain = record("span-prefetched-again", "ORBITSPANNOTE");
    SETTINGS.indexingMethod = savedIndexing;

    FILE* out = std::fopen(dumpPath, "wb");
    if (!out) return false;
    std::fwrite(log.data(), 1, log.size(), out);
    std::fclose(out);
    return paragraphCold && paragraphCached && spanCold && spanPartial && spanPartialAgain && spanPrefetched &&
           spanPrefetchedAgain;
  }
  // T-PRE: a page shown by a page turn from the page prerendered during the previous turn's
  // gray refresh must equal the same page drawn by an ordinary repaint: frame buffer content
  // area and both gray planes sent to the panel. Turns forward and back, inside one chapter.
  static bool prerenderEquivalence(EpubReaderActivity& reader, const char* dumpPath) {
    std::string log;
    char line[256];
#if !ORBITINK_READER_PRERENDER
    (void)reader;
    log = "prerender not built\n";
    const bool passed = true;
#else
    LOG_INF("SMOKE", "T-PRE start");
    const auto settle = [&]() {
      activityManager.requestUpdateAndWait();
      for (int i = 0; i < 2000; ++i) {
        {
          RenderLock lock;
          if (!reader.section || !reader.section->isBuilding()) return;
        }
        reader.loop();
      }
    };
    struct Shown {
      int page = -1;
      bool hit = false;
      std::vector<uint8_t> content, lsb, msb;
    };
    const auto snapshot = [&](Shown& out) {
      RenderLock lock;
      out.page = reader.section ? reader.section->currentPage : -1;
      const int top = reader.pagePrerender.key.marginTop;
      const int bottom = renderer.getScreenHeight() - reader.pagePrerender.key.marginBottom;
      out.content.clear();
      for (int y = top; y < bottom; ++y) {
        for (int x = 0; x < renderer.getScreenWidth(); ++x) out.content.push_back(renderer.isPixelBlack(x, y) ? 1 : 0);
      }
      out.lsb = renderer.simulatorSentGrayPlanes[0];
      out.msb = renderer.simulatorSentGrayPlanes[1];
    };
    {
      RenderLock lock;
      SETTINGS.textAntiAliasing = 1;
      reader.section.reset();
      reader.currentSpineIndex = 1;
      reader.nextPageNumber = 0;
      reader.pendingPageJump.reset();
      reader.requestUpdate();
    }
    settle();
    settle();
    std::vector<Shown> shown;
    int hits = 0;
    for (const bool forward : {true, true, true, true, false, false, false, true, true}) {
      const uint32_t hitsBefore = reader.pagePrerender.hits;
      reader.pageTurn(forward, "prerender_equivalence");
      settle();
      Shown s;
      snapshot(s);
      s.hit = reader.pagePrerender.hits != hitsBefore;
      hits += s.hit ? 1 : 0;
      shown.push_back(std::move(s));
    }
    bool same = true;
    for (const auto& turned : shown) {
      {
        RenderLock lock;
        reader.section->currentPage = turned.page;
        reader.requestUpdate();
      }
      settle();
      Shown drawn;
      snapshot(drawn);
      const bool contentSame = drawn.page == turned.page && drawn.content == turned.content;
      const bool planesSame = drawn.lsb == turned.lsb && drawn.msb == turned.msb && !drawn.lsb.empty();
      size_t inked = 0;
      for (const uint8_t b : drawn.lsb) inked += b != 0;
      same = same && contentSame && planesSame && inked > 0;
      std::snprintf(line, sizeof(line), "page=%d hit=%d content_same=%d planes_same=%d gray_bytes=%u\n", turned.page,
                    turned.hit ? 1 : 0, contentSame ? 1 : 0, planesSame ? 1 : 0, static_cast<unsigned>(inked));
      log += line;
      LOG_INF("SMOKE", "T-PRE %s", line);
    }
    std::snprintf(line, sizeof(line), "hits=%d of %u turns, prerendered=%u skipped=%u no_idle=%u\n", hits,
                  static_cast<unsigned>(shown.size()), static_cast<unsigned>(reader.pagePrerender.prerendered),
                  static_cast<unsigned>(reader.pagePrerender.skipped),
                  static_cast<unsigned>(reader.pagePrerender.idleMissed));
    log += line;
    LOG_INF("SMOKE", "T-PRE %s", line);
    // Forward after forward and back after back land on the prerendered page: 6 of the 9 turns.
    const bool passed = same && hits >= 6;
#endif
    FILE* out = std::fopen(dumpPath, "wb");
    if (!out) return false;
    std::fwrite(log.data(), 1, log.size(), out);
    std::fclose(out);
    return passed;
  }
  static bool fontBrowserReturn(EpubReaderActivity& reader, const char* family) {
    RenderLock lock;
    const int fontId = sdFontSystem.resolveFontId(family, SETTINGS.readerFontPointSize);
    return fontId && SETTINGS.getReaderFontId() == fontId && reader.section && !reader.section->isBuilding() &&
           reader.activeSectionFontId == fontId;
  }
  static bool openStatusSettings(EpubReaderActivity& reader) {
    Section* original = nullptr;
    const bool firstEdit = !statusAnchor;
    {
      RenderLock lock;
      if (!reader.section || reader.section->isBuilding()) return false;
      original = reader.section.get();
      if (!statusAnchor && reader.section->pageCount > 1) reader.section->currentPage = 1;
      if (!statusAnchor) statusAnchor = reader.section->getVisibleTextOffsetForPage(reader.section->currentPage);
      if (!statusAnchor) return false;
      SETTINGS.displayStatusBarTextSize = 2;
    }
    reader.endGlobalSettingsEdit();
    if (reader.section.get() != original) return false;  // Global font cannot repaginate the book.
    if (firstEdit) {
      // Two settings changes before the chapter can rebuild must retain the
      // first content anchor even while there is no current Section.
      const bool originallyHidden = SETTINGS.bottomReaderStatusBar.hidden;
      for (const bool hidden : {!originallyHidden, originallyHidden}) {
        {
          RenderLock lock;
          SETTINGS.bottomReaderStatusBar.hidden = hidden;
        }
        reader.endGlobalSettingsEdit();
        if (reader.cachedVisibleTextOffset != statusAnchor || reader.statusBarRelayoutOffset != statusAnchor)
          return false;
      }
    }
    reader.onReaderMenuConfirm(EpubReaderMenuAction::STATUS_BAR_SETTINGS, false);
    return true;
  }
  static bool statusSettingsReturned(EpubReaderActivity& reader) {
    RenderLock lock;
    if (!reader.section || reader.pendingRelayoutReposition) return false;
    const auto page = reader.section->currentPage;
    const auto start = reader.section->getVisibleTextOffsetForPage(page);
    const auto next =
        page + 1 < reader.section->pageCount ? reader.section->getVisibleTextOffsetForPage(page + 1) : std::nullopt;
    return !statusAnchor || (start && *start <= *statusAnchor && (!next || *next > *statusAnchor));
  }
  // UPL-M-r (beta.3 n° 35): logs the page shown after accepting a kept position and the
  // words it holds. The script checks them against its own reading of the kept XPointer in
  // the fixture EPUB (no firmware mapper involved) and against the saved record.
  static bool logKeptPageShown(EpubReaderActivity& reader) {
    RenderLock lock;
    if (!reader.section || reader.section->isBuilding()) return false;
    const int page = reader.section->currentPage;
    const auto shown = reader.section->loadPage(page);
    if (!shown) return false;
    std::string words;
    shown->forEachTextLine(
        [](const PageTextLine& line, void* raw) {
          auto& out = *static_cast<std::string*>(raw);
          for (uint16_t i = 0; i < line.block->wordCount(); ++i) {
            if (!out.empty()) out += ' ';
            out += line.block->wordText(i);
          }
          return true;
        },
        &words);
    LOG_INF("SMOKE", "Kept position shown on spine %d page %d of %d", reader.currentSpineIndex, page,
            reader.section->pageCount);
    // In pieces: a log line is cut past a couple of hundred bytes.
    for (size_t at = 0; at < words.size(); at += 120)
      LOG_INF("SMOKE", "Kept page words: %s", words.substr(at, 120).c_str());
    return !words.empty();
  }
  static bool readingPace(EpubReaderActivity& reader) {
    for (const uint32_t sample : {20U, 40U}) {
      reader.stats.setAverageForwardPageMillis(30000);
      reader.stats.paceSampleCount = 100;
      reader.statsSession.sessionStartPaceMillis = 30000;
      reader.statsSession.sessionStartPaceSampleCount = 100;
      reader.statsSession.sessionPaceSampleSeconds = 0;
      reader.statsSession.sessionPaceSampleCount = 0;
      reader.statsSession.paceSampleWarmupPending = true;
      reader.recordForwardPagePaceSample(sample, "pace_smoke_warmup");
      reader.recordForwardPagePaceSample(1, "pace_smoke_fast");
      reader.recordForwardPagePaceSample(SETTINGS.getReadingIdleTimeThresholdSeconds() + 1, "pace_smoke_idle");
      if (reader.statsSession.sessionPaceSampleCount != 0 || reader.stats.paceSampleCount != 100) return false;
      for (uint16_t count = 1; count <= 12; ++count) {
        reader.recordForwardPagePaceSample(sample, "pace_smoke");
        const uint32_t expected = count < 10 ? 30000 + (static_cast<int>(sample) - 30) * 100 * count : sample * 1000;
        float seconds = 0;
        const char* source = nullptr;
        uint16_t samples = 0;
        if (!reader.getTimeLeftPaceSeconds(seconds, source, samples) || samples != count ||
            static_cast<uint32_t>(seconds * 1000.0f + 0.5f) != expected ||
            reader.stats.averageForwardPageMillis() != expected)
          return false;
      }
    }
    reader.resetReadingPaceData();
    float seconds = 0;
    const char* source = nullptr;
    uint16_t samples = 0;
    if (reader.stats.averageForwardPageMillis() != 0 || reader.getTimeLeftPaceSeconds(seconds, source, samples))
      return false;
    reader.recordForwardPagePaceSample(30, "pace_smoke_reset_warmup");
    for (int i = 0; i < 3; ++i) reader.recordForwardPagePaceSample(30, "pace_smoke_reset_sample");
    if (!reader.getTimeLeftPaceSeconds(seconds, source, samples) || seconds != 30.0f) return false;
    reader.recordForwardPagePaceSample(28, "pace_smoke_fraction");
    if (!reader.getTimeLeftPaceSeconds(seconds, source, samples) || seconds != 29.5f ||
        reader.stats.averageForwardPageMillis() != 29500)
      return false;
    LOG_INF("SMOKE", "EPUB reading pace: filters, gradual handover, persisted pace and reset passed");
    return true;
  }
  // Beta.3 n° 21c, L1 FIN-1: the last chapter of the smoke book, laid out step by step.
  // While it builds, its last built page is not the end of the book: no 100 % shown, none
  // sent, and the saved total stays past the page. Once built, its last page is the end.
  static bool bookEndTotals(EpubReaderActivity& active) {
    auto reader = std::make_unique<EpubReaderActivity>(renderer, mappedInputManager, nullptr,
                                                       EpubReaderActivity::BookReaderSettingsData{}, 1);
    reader->epub = active.epub;
    const int last = reader->epub->getSpineItemsCount() - 1;
    if (last < 0) return false;
    reader->currentSpineIndex = last;
    reader->section = std::make_unique<Section>(reader->epub, last, renderer, "_end_smoke");
    reader->section->clearCache();
    const auto spec = SETTINGS.readerRenderSpec(160, 200, EpubRenderMode::OrbitInkDefault);
    if (!reader->section->startBuild(spec)) return false;
    if (!reader->section->buildSomeMore(1)) return false;
    if (reader->section->isBuildComplete() || !reader->section->isBuilding() || reader->section->pageCount < 1) {
      LOG_ERR("SMOKE", "Book end: the last chapter must take more than one build step");
      return false;
    }
    const int built = reader->section->pageCount;
    reader->section->currentPage = built - 1;
    if (reader->sectionTotalIsExact() || reader->getCurrentBookProgressPercent() >= 100.0f) return false;
    // The worst case FIN-1 named: an estimate that settles on the pages built so far.
    CrossPointPosition building{last, built - 1, built};
    building.totalPagesExact = reader->sectionTotalIsExact();
    const auto sentWhileBuilding = ProgressMapper::toKOReader(reader->epub, building);
    if (!sentWhileBuilding.valid || sentWhileBuilding.percentage >= 1.0f) return false;
    if (progress_record::pageCountToSave(built - 1, built, true, reader->sectionTotalIsExact()) <= built - 1 + 1)
      return false;

    int guard = 0;
    while (!reader->section->isBuildComplete() && guard++ < 10000) {
      if (!reader->section->buildSomeMore(8)) return false;
    }
    if (!reader->sectionTotalIsExact()) {
      LOG_ERR("SMOKE", "Book end: the last chapter never finished building");
      return false;
    }
    const int total = reader->section->pageCount;
    if (total <= built) return false;  // the chapter had more than the first built pages
    reader->section->currentPage = total - 1;
    if (reader->getCurrentBookProgressPercent() != 100.0f) return false;
    reader->section->currentPage = total - 2;
    if (reader->getCurrentBookProgressPercent() >= 100.0f) return false;
    CrossPointPosition end{last, total - 1, total};
    end.totalPagesExact = reader->sectionTotalIsExact();
    const auto sentAtEnd = ProgressMapper::toKOReader(reader->epub, end);
    if (!sentAtEnd.valid || sentAtEnd.percentage != 1.0f) return false;
    if (progress_record::pageCountToSave(total - 1, total, true, true) != total) return false;
    reader->section->clearCache();
    LOG_INF("SMOKE", "Book end: %d of %d last-chapter pages built sent %.4f, the finished chapter sent %.4f", built,
            total, sentWhileBuilding.percentage, sentAtEnd.percentage);
    return true;
  }
  // A4 logs N3 (18/12): a page sent to BookOrbit came back one page early whenever it
  // started inside a paragraph, because the return trip refined by the paragraph's first
  // page only. Every page of a laid-out chapter must come back as itself.
  static bool remotePageRoundTrip(EpubReaderActivity& active) {
    const auto& epub = active.epub;
    const auto renderMode = static_cast<EpubRenderMode>(EpubReaderActivity::loadBookRenderMode(*epub));
    const char* suffix = sectionCacheSuffixForRenderMode(renderMode);
    const auto spec = SETTINGS.readerRenderSpec(160, 200, renderMode);
    int checked = 0;
    int exact = 0;
    for (int spine = 0; spine < epub->getSpineItemsCount() && checked < 40; ++spine) {
      auto section = std::make_unique<Section>(epub, spine, renderer, suffix);
      section->clearCache();
      if (!section->startBuild(spec)) return false;
      int guard = 0;
      while (!section->isBuildComplete() && guard++ < 10000) {
        if (!section->buildSomeMore(8)) return false;
      }
      const int total = section->pageCount;
      for (int page = 1; page < total && checked < 40; ++page) {
        const auto offset = section->getVisibleTextOffsetForPage(static_cast<uint16_t>(page));
        if (!offset) continue;
        CrossPointPosition local{spine, page, total};
        local.totalPagesExact = true;
        local.visibleTextOffset = *offset;
        local.hasVisibleTextOffset = true;
        const auto sent = ProgressMapper::toKOReader(epub, local);
        if (!sent.valid) continue;
        KOReaderProgress remote{};
        remote.progress = sent.xpath;
        remote.percentage = sent.percentage;
        const auto back = BookOrbitRemotePosition::toLocal(epub, renderer, remote, spine, total);
        ++checked;
        // Exact, or one page early: the known residual of the xpath counters (pages that
        // start in a text node after an inline element, beta.5 finding B5F-10). Never later,
        // never further off.
        if (back.spineIndex != spine || back.pageNumber > page || back.pageNumber < page - 1) {
          LOG_ERR("SMOKE", "Remote round trip: spine %d page %d/%d sent %s came back as spine %d page %d", spine, page,
                  total, sent.xpath.c_str(), back.spineIndex, back.pageNumber);
          return false;
        }
        if (back.pageNumber == page) ++exact;
      }
      section->clearCache();
    }
    if (checked == 0) {
      LOG_ERR("SMOKE", "Remote round trip: no page past a chapter start to check");
      return false;
    }
    // Before the visible-offset refinement 9 of the 40 smoke pages came back as themselves;
    // with it 32 do. Ratchet: at least four in five.
    if (exact * 5 < checked * 4) {
      LOG_ERR("SMOKE", "Remote round trip: only %d of %d pages came back as themselves", exact, checked);
      return false;
    }
    LOG_INF("SMOKE", "Remote round trip: %d of %d pages came back as themselves, the rest one page early", exact,
            checked);
    return true;
  }
  // CrossPoint #4860 (watch 20/12): power, side and chord shortcuts reach the reader
  // without passing the end-of-book menu. The ones that work on the covered page stay
  // inert while the menu shows; the same shortcut works again once it is gone.
  static bool endOfBookShortcuts(EpubReaderActivity& active) {
    for (const auto action : {CrossPointSettings::LONG_MENU_CREATE_CLIPPING, CrossPointSettings::LONG_MENU_LOOKUP_WORD,
                              CrossPointSettings::LONG_MENU_TOGGLE_BOOKMARK}) {
      if (!ReaderUtils::actsOnCoveredPage(action)) return false;
    }
    for (const auto action : {CrossPointSettings::LONG_MENU_SLEEP, CrossPointSettings::LONG_MENU_LIBRARY,
                              CrossPointSettings::LONG_MENU_SYNC_PROGRESS, CrossPointSettings::LONG_MENU_HOME_READER}) {
      if (ReaderUtils::actsOnCoveredPage(action)) return false;
    }
    std::filesystem::create_directories("fs_/eob-shortcuts");
    for (const char* name : {"a.epub", "b.epub"}) {
      FILE* file = std::fopen((std::filesystem::path("fs_/eob-shortcuts") / name).c_str(), "wb");
      if (!file) return false;
      std::fclose(file);
    }
    auto reader = std::make_unique<EpubReaderActivity>(renderer, mappedInputManager, nullptr,
                                                       EpubReaderActivity::BookReaderSettingsData{}, 1);
    reader->epub = active.epub;
    const int last = reader->epub->getSpineItemsCount() - 1;
    if (last < 0) return false;
    reader->currentSpineIndex = last;
    reader->section = std::make_unique<Section>(reader->epub, last, renderer, "_eob_shortcuts");
    reader->section->clearCache();
    if (!reader->section->startBuild(SETTINGS.readerRenderSpec(160, 200, EpubRenderMode::OrbitInkDefault)))
      return false;
    int guard = 0;
    while (!reader->section->isBuildComplete() && guard++ < 10000) {
      if (!reader->section->buildSomeMore(8)) return false;
    }
    if (reader->section->pageCount < 1) return false;
    reader->section->currentPage = reader->section->pageCount - 1;
    const size_t before = BOOKMARKS.getBookmarks().size();
    reader->endOfBookOptions = std::make_unique<EndOfBookOptions>(renderer);
    reader->endOfBookOptions->loadOnce("/eob-shortcuts/a.epub");
    if (!reader->endOfBookMenuShown()) {
      LOG_ERR("SMOKE", "End-of-book shortcuts: the fixture shows no menu");
      return false;
    }
    reader->executeReaderQuickAction(CrossPointSettings::LONG_MENU_TOGGLE_BOOKMARK);
    if (BOOKMARKS.getBookmarks().size() != before) {
      LOG_ERR("SMOKE", "End-of-book shortcuts: a bookmark was placed behind the menu");
      return false;
    }
    reader->endOfBookOptions.reset();
    reader->executeReaderQuickAction(CrossPointSettings::LONG_MENU_TOGGLE_BOOKMARK);
    const size_t placed = BOOKMARKS.getBookmarks().size();
    reader->executeReaderQuickAction(CrossPointSettings::LONG_MENU_TOGGLE_BOOKMARK);
    reader->section->clearCache();
    if (placed != before + 1 || BOOKMARKS.getBookmarks().size() != before) {
      LOG_ERR("SMOKE", "End-of-book shortcuts: the bookmark shortcut did not work without the menu (%zu, %zu, %zu)",
              before, placed, BOOKMARKS.getBookmarks().size());
      return false;
    }

    // CrossPoint #4471: the firmware's own root text files are never a "next book".
    bool created[2] = {false, false};
    const char* firmwareFiles[2] = {"fs_/My Clippings.txt", "fs_/crash_report.txt"};
    for (size_t i = 0; i < 2; ++i) {
      if (std::filesystem::exists(firmwareFiles[i])) continue;
      FILE* file = std::fopen(firmwareFiles[i], "wb");
      if (!file) return false;
      std::fclose(file);
      created[i] = true;
    }
    for (const char* name : {"fs_/0eob-a.txt", "fs_/0eob-b.txt"}) {
      FILE* file = std::fopen(name, "wb");
      if (!file) return false;
      std::fclose(file);
    }
    const auto next = NextBookFinder::findNextBooks("/0eob-a.txt", EndOfBookOptions::MAX_SUGGESTIONS);
    bool offered = false;
    bool firmwareOffered = false;
    for (const auto& name : next) {
      offered = offered || name == "0eob-b.txt";
      firmwareOffered = firmwareOffered || FsHelpers::isFirmwareWrittenFile("/" + name);
    }
    for (size_t i = 0; i < 2; ++i) {
      if (created[i]) std::filesystem::remove(firmwareFiles[i]);
    }
    std::filesystem::remove("fs_/0eob-a.txt");
    std::filesystem::remove("fs_/0eob-b.txt");
    if (!offered || firmwareOffered) {
      LOG_ERR("SMOKE", "End-of-book suggestions: next root book %s, firmware file %s", offered ? "offered" : "missing",
              firmwareOffered ? "offered" : "left out");
      return false;
    }
    LOG_INF("SMOKE", "End-of-book menu keeps page shortcuts inert and never offers the firmware's own files");
    return true;
  }
  static bool run(EpubReaderActivity& active, void (*capture)(const char*)) {
    if (!remotePageRoundTrip(active)) {
      LOG_ERR("SMOKE", "Remote page round trip failed");
      return false;
    }
    if (!bookEndTotals(active)) {
      LOG_ERR("SMOKE", "Book end totals failed");
      return false;
    }
    if (!endOfBookShortcuts(active)) {
      LOG_ERR("SMOKE", "End-of-book shortcuts failed");
      return false;
    }
    auto reader = std::make_unique<EpubReaderActivity>(renderer, mappedInputManager, nullptr,
                                                       EpubReaderActivity::BookReaderSettingsData{}, 1);
    if (!readingPace(*reader)) return false;
    reader->epub = active.epub;
    const int spineCount = reader->epub->getSpineItemsCount();
    if (spineCount <= 0) return false;

    if (reader->epub->hasStablePageNumbers()) {
      reader->section = std::make_unique<Section>(reader->epub, 0, renderer, "_eta_smoke");
      const auto spec = SETTINGS.readerRenderSpec(160, 200, EpubRenderMode::OrbitInkDefault);
      if (!reader->section->startBuild(spec)) return false;
      while (reader->section->pageCount < 5 && !reader->section->isBuildComplete()) {
        if (!reader->section->buildSomeMore(1)) return false;
      }
      if (!reader->section->isBuilding() || reader->section->pageCount < 5) return false;
      reader->section->currentPage = 0;
      reader->statsTrackingActive = false;
      reader->refreshStableTextProgress();
      if (!reader->hasStableTextPosition) return false;
      // An established book estimate survives a new session's text-pace warmup,
      // even before this incremental chapter supplies a usable page density.
      reader->lastBookTimeLeftSeconds = 1800;
      uint32_t retained = 0;
      if (!reader->estimateTimeLeftSeconds(true, retained) || retained != 1800) return false;
      char retainedLabel[24] = {};
      char expectedLabel[24] = {};
      formatCompactReadingDuration(1800, expectedLabel, sizeof(expectedLabel));
      if (!reader->formatTimeLeftLabel(retainedLabel, sizeof(retainedLabel), true) ||
          std::strcmp(retainedLabel, expectedLabel))
        return false;
      reader->refreshCachedTimeLeftEstimate();
      if (reader->stats.estimatedTimeLeftSeconds != 1800) return false;
      const auto captureEstimate = [&](const char* name) {
        RenderLock lock;
        const auto originalBar = SETTINGS.bottomReaderStatusBar;
        const int originalHeight = UITheme::getStatusBarHeight(renderer);
        SETTINGS.bottomReaderStatusBar.hidden = false;
        SETTINGS.bottomReaderStatusBar.slots = {};
        SETTINGS.bottomReaderStatusBar.slots[ReaderStatusBarConfig::CENTER] = ReaderStatusBarItem::TimeLeftBook;
        const int height = std::max(originalHeight, UITheme::getStatusBarHeight(renderer));
        int top, right, bottom, left;
        renderer.getOrientedViewableTRBL(&top, &right, &bottom, &left);
        renderer.fillRect(left, renderer.getScreenHeight() - bottom - height, renderer.getScreenWidth() - left - right,
                          height, ReaderUtils::readerDarkModeEnabled());
        reader->renderStatusBar();
        capture(name);
        SETTINGS.bottomReaderStatusBar = originalBar;
      };
      captureEstimate("book-time-left-warmup");
      const double start = reader->stableTextPosition;
      reader->statsSession.paceSampleWarmupPending = false;
      for (int page = 1; page <= 3; ++page) {
        reader->pageShownAtMs = millis() - 10000UL;
        reader->pageTurn(true, "stable_eta_smoke");
        if (reader->pendingStableReadSeconds != 10 || reader->section->currentPage != page) return false;
        reader->refreshStableTextProgress();
        if (page < 3 && (!reader->estimateTimeLeftSeconds(true, retained) || retained != 1800)) return false;
      }
      uint32_t actual = 0;
      const double distance = reader->stableTextPosition - start;
      if (distance <= 0) return false;
      const uint32_t expected =
          static_cast<uint32_t>((reader->stableTextTotal - reader->stableTextPosition) * 30.0 / distance + 0.5);
      if (!reader->estimateTimeLeftSeconds(true, actual) || actual != expected) return false;
      captureEstimate("book-time-left-learned");
      reader->section->suspendBuild();
      reader->refreshStableTextProgress();
      uint32_t suspended = 0;
      if (!reader->hasStableTextPosition || !reader->estimateTimeLeftSeconds(true, suspended) || suspended != actual)
        return false;
      reader->section.reset();
      reader->hasStableTextPosition = false;
      if (!reader->estimateTimeLeftSeconds(true, retained) || retained != actual) return false;
      reader->refreshCachedTimeLeftEstimate();
      if (reader->stats.estimatedTimeLeftSeconds != actual) return false;
      if (reader->estimateTimeLeftSeconds(false, retained)) return false;  // Never use book ETA as chapter ETA.
      reader->resetReadingPaceData();
      if (reader->estimateTimeLeftSeconds(true, retained)) return false;
      reader->stableReadingPace = {};
      reader->statsTrackingActive = true;
      if (!readingPace(*reader)) return false;
      LOG_INF("SMOKE",
              "Stable book ETA: retained warmup, fresh handover, missing chapter, saved fallback and reset passed");
    }

    // Exercise the real ETA path with a chapter count that changes 40 -> 100
    // between its first two pages. Established book density must survive both
    // the chapter switch and refresh; historical time cannot override measured pace.
    if (spineCount > 1) {
      reader->section = std::make_unique<Section>(reader->epub, 0, renderer);
      const uint32_t bytes = reader->epub->getCumulativeSpineItemSize(0);
      if (bytes == 0) return false;
      reader->bookPageEstimate.observe(spineCount, bytes, 100, 100, 32, true);
      reader->section->pageCount = 40;
      reader->section->currentPage = 0;
      reader->refreshBookPageEstimate();
      uint32_t first = 0;
      if (!reader->estimateTimeLeftSeconds(true, first)) return false;
      // Without a retained value, usable page pace bridges text-pace warmup.
      reader->lastBookTimeLeftSeconds = 0;
      reader->hasStableTextPosition = true;
      reader->stableTextSpine = reader->currentSpineIndex;
      reader->stableTextPage = reader->section->currentPage;
      reader->stableTextTotal = 200000;
      reader->stableTextPosition = 100000;
      uint32_t provisional = 0;
      if (!reader->estimateTimeLeftSeconds(true, provisional) || provisional != first) return false;
      reader->hasStableTextPosition = false;
      reader->section->pageCount = 100;
      reader->section->currentPage = 1;
      reader->refreshBookPageEstimate();
      uint32_t second = 0;
      if (!reader->estimateTimeLeftSeconds(true, second) || second > first || first - second > 31) return false;
      char label[24] = {};
      if (!reader->formatTimeLeftLabel(label, sizeof(label), true) || !label[0]) return false;
      // Stable distance and pace must override both chapter estimates and
      // accumulated historical time (which may include rereading).
      reader->hasStableTextPosition = true;
      reader->stableTextSpine = reader->currentSpineIndex;
      reader->stableTextPage = reader->section->currentPage;
      reader->stableTextTotal = 200000;
      reader->stableTextPosition = 100000;
      reader->stableReadingPace.record(30, 1000);
      reader->stableReadingPace.record(30, 1000);
      reader->stableReadingPace.record(30, 1000);
      reader->stats.totalReadingSeconds = 100000;
      uint32_t stableSeconds = 0;
      if (!reader->estimateTimeLeftSeconds(true, stableSeconds) || stableSeconds != 3000) return false;
      reader->section->pageCount = 400;
      reader->refreshBookPageEstimate();
      uint32_t revisedSeconds = 0;
      if (!reader->estimateTimeLeftSeconds(true, revisedSeconds) || revisedSeconds != stableSeconds) return false;
      reader->stableTextPosition += 1000;
      reader->stableReadingPace.record(30, 1000);
      if (!reader->estimateTimeLeftSeconds(true, revisedSeconds) || revisedSeconds != 2970) return false;
      reader->hasStableTextPosition = false;
      // Once the final section is indexed, its known remaining pages take
      // precedence even when there is no session density to extrapolate from.
      reader->statsTrackingActive = false;
      reader->currentSpineIndex = spineCount - 1;
      reader->bookPageEstimate = {};
      reader->section->pageCount = 3;
      reader->section->currentPage = 2;
      uint32_t finalSeconds = 0;
      if (!reader->estimateTimeLeftSeconds(true, finalSeconds) || finalSeconds != 30) return false;
      reader->statsTrackingActive = true;
      reader->stats.totalReadingSeconds = 0;
      reader->currentSpineIndex = 0;
      reader->prepareCurrentSectionForRelayout();
      if (reader->bookPageEstimate.pagesPerByte() != 0) return false;
      reader->section.reset();
      // Deleting book stats must clear both display fallback and text pace.
      if (!BookReadingStats::remove(reader->epub->getCachePath())) return false;
      reader->resetCurrentBookStatsAfterDelete();
      uint32_t deletedSeconds = 0;
      if (reader->estimateTimeLeftSeconds(true, deletedSeconds) ||
          reader->stableReadingPace.estimate(1000, deletedSeconds))
        return false;
      reader->pendingRelayoutReposition = false;
      reader->nextPageNumber = 0;
      LOG_INF("SMOKE", "Book time-left: chapter opening, revised count, stable pace, final page and relayout passed");
    }

    // Both shortcut entry points must tolerate a chapter that has not loaded yet.
    for (const auto action :
         {CrossPointSettings::SHORT_PWRBTN::PAGE_TURN, CrossPointSettings::SHORT_PWRBTN::PREVIOUS_PAGE}) {
      reader->handleShortcutAction(action);
      reader->handleShortcutAction(static_cast<uint8_t>(action));
      if (reader->section || reader->currentSpineIndex != 0) return false;
    }
    reader->pageTurn(true, "auto");
    reader->pageTurn(false, "test");

    // Previous-page shortcuts on the plain end screen return to the final page.
    for (const bool homeButton : {false, true}) {
      reader->currentSpineIndex = spineCount;
      reader->pendingPageJump = 0;
      if (homeButton) {
        reader->handleShortcutAction(static_cast<uint8_t>(CrossPointSettings::SHORT_PWRBTN::PREVIOUS_PAGE));
      } else {
        reader->handleShortcutAction(CrossPointSettings::SHORT_PWRBTN::PREVIOUS_PAGE);
      }
      if (reader->currentSpineIndex != spineCount - 1 || reader->nextPageNumber != 0 ||
          reader->pendingPageJump != std::numeric_limits<uint16_t>::max())
        return false;
    }
    reader->currentSpineIndex = spineCount;
    reader->handleShortcutAction(CrossPointSettings::SHORT_PWRBTN::PAGE_TURN);
    LOG_INF("SMOKE", "EPUB completion shortcuts: missing chapter and end-screen return passed");
    return true;
  }
};
std::optional<uint32_t> EpubReaderCompletionSmokeTest::statusAnchor;

// Inspect values after dispatching physical key edges through each real slider loop.
struct SliderOrientationSmokeTest {
  static int value(const IntervalSelectionActivity& slider) { return slider.value; }
  static bool clearsHeader(const IntervalSelectionActivity& slider) {
    const auto header = slider.pickerHeaderRect();
    const auto layout = slider.legacyLayout();
    const auto bar = slider.legacyBarRect();
    return layout.visible && layout.showSteps && layout.valueY > header.y + header.height &&
           bar.y - IntervalSelectionLayout::knobOverhang >=
               layout.valueY + slider.renderer.getLineHeight(UI_12_FONT_ID);
  }
  static bool routesTouches(IntervalSelectionActivity& slider) {
    const auto bar = slider.legacyBarRect();
    const auto layout = slider.legacyLayout();
    auto& input = slider.mappedInput;
    const int original = slider.value;
    const auto tap = [&](const int x, const int y) {
      input.simulatorInjectTouchDown(x, y);
      slider.loop();
      input.simulatorClearInputFrame();
      input.simulatorInjectTouchRelease(x, y);
      slider.loop();
      input.simulatorClearInputFrame();
    };
    tap(bar.x + bar.width * 3 / 4, bar.y + bar.height / 2);
    const int raised = slider.value;
    const auto safe = UITheme::getInstance().getScreenSafeArea(slider.renderer, false, false);
    tap(safe.x + safe.width / 8, layout.stepsY + 28);
    const bool ok = raised > original && slider.value == raised - slider.largeStep;
    slider.value = original;
    return ok;
  }
  static int value(const EpubReaderPercentSelectionActivity& slider) { return slider.value; }
  static void enterKeypad(EpubReaderPercentSelectionActivity& slider) { slider.enterKeypad(); }
  static void open(EpubReaderDrawerActivity& drawer, const ReaderDrawerPane pane, const uint8_t focus) {
    drawer.openPane(pane);
    drawer.buttonSliderState.focus = focus;
    drawer.draft.lineHeightPercent = 100;
    drawer.draft.wordSpacing = WordSpacing::fromLevel(0);
    drawer.draft.characterSpacing = 5;
    drawer.draft.screenMarginVertical = 20;
    drawer.draft.screenMarginHorizontal = 20;
    drawer.percent = 5000;
    drawer.autoPageTurnIntervalSeconds = 30;
  }
  static int focus(const EpubReaderDrawerActivity& drawer) { return drawer.buttonSliderState.focus; }
  static int value(const EpubReaderDrawerActivity& drawer) {
    switch (drawer.state.pane) {
      case ReaderDrawerPane::Spacing:
        return drawer.buttonSliderState.focus == 0 ? drawer.draft.lineHeightPercent
                                                   : WordSpacing::level(drawer.draft.wordSpacing);
      case ReaderDrawerPane::Margins:
        return drawer.buttonSliderState.focus == 0 ? drawer.draft.screenMarginVertical
                                                   : drawer.draft.screenMarginHorizontal;
      case ReaderDrawerPane::CharacterSpacing:
        return drawer.draft.characterSpacing;
      case ReaderDrawerPane::AutoPageTurn:
        return drawer.autoPageTurnIntervalSeconds;
      case ReaderDrawerPane::Percent:
        return drawer.percent;
      default:
        return -1;
    }
  }
};

struct ReaderDrawerLayoutSmokeTest {
  template <typename Capture>
  static bool verifyTextDarkness(const Capture& capture) {
    RenderLock lock;
    JsonDocument original;
    SETTINGS.toJson(original);
    bool valid = true;
    const auto settings = buildReaderFontSettingsList(getBaseSettingsList());
    valid &= std::any_of(settings.begin(), settings.end(), [](const SettingInfo& info) {
      return settingKeyIs(info, "textDarkness") && info.enumValues.size() == 3;
    });
    for (uint8_t level = 0; level <= 2; ++level) {
      SETTINGS.textDarkness = level;
      valid &= SETTINGS.saveToFile();
      SETTINGS.textDarkness = 255;
      smokeLoadSettings();
      valid &= SETTINGS.textDarkness == level;
    }
    EpubReaderDrawerActivity drawer(renderer, mappedInputManager, {}, nullptr, 0.0f, 0, 0, false, false, false, false,
                                    false, false, false, false, true, true, 0, 0, 5, false);
    drawer.onEnter();
    drawer.state.tab = ReaderDrawerTab::Font;
    for (uint8_t level = 0; level <= 2; ++level) {
      drawer.showEnumOptions(ReaderDrawerCatalogItem::TextDarkness);
      valid &= drawer.enumOptionValues.size() == 3;
      drawer.selectEnumOption(level);
      valid &= drawer.draft.textDarkness == level;
    }
    drawer.showEnumOptions(ReaderDrawerCatalogItem::TextDarkness);
    drawer.render(std::move(lock));
    capture("text-darkness-menu");
    drawer.onExit();

    // Test real bitmap and TTF glyphs through the same renderer. Host-only
    // vectors reconstruct the display's three passes for visual comparison.
    EpdFont bitmapFont(&bitter_12_regular);
    constexpr int bitmapId = 29000;
    renderer.insertFont(bitmapId, EpdFontFamily(&bitmapFont));
    const int ttfId = sdFontSystem.ensureBuiltInReaderFont(renderer);
    const int width = renderer.getScreenWidth(), height = renderer.getScreenHeight();
    const size_t count = static_cast<size_t>(width) * height;
    const char* output = std::getenv("ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_CAPTURES");
    for (const int fontId : {bitmapId, ttfId}) {
      std::vector<uint8_t> previous;
      for (uint8_t level = 0; level <= 2; ++level) {
        std::vector<uint8_t> pixels(count, 255), msb(count);
        {
          const GfxRenderer::TextDarknessScope darkness(renderer, level);
          for (const auto plane : {GfxRenderer::BW, GfxRenderer::GRAYSCALE_MSB, GfxRenderer::GRAYSCALE_LSB}) {
            renderer.setRenderMode(plane);
            renderer.clearScreen(plane == GfxRenderer::BW ? 0xff : 0x00);
            renderer.drawText(fontId, 24, 70, "The quick brown fox jumps.");
            renderer.drawText(fontId, 24, 115, "Smooth curves: a e g o s 012345");
            for (int y = 0; y < height; ++y) {
              for (int x = 0; x < width; ++x) {
                const size_t i = static_cast<size_t>(y) * width + x;
                const bool black = renderer.isPixelBlack(x, y);
                if (plane == GfxRenderer::BW)
                  pixels[i] = black ? 0 : 255;
                else if (plane == GfxRenderer::GRAYSCALE_MSB)
                  msb[i] = !black;
                else if (pixels[i] == 0 && msb[i])
                  pixels[i] = black ? 170 : 85;
              }
            }
          }
        }
        valid &= renderer.getTextDarkness() == 0;
        valid &= std::find(pixels.begin(), pixels.end(), 85) != pixels.end();
        if (!previous.empty()) {
          bool darker = false;
          for (size_t i = 0; i < count; ++i) {
            valid &= pixels[i] <= previous[i];
            darker |= pixels[i] < previous[i];
          }
          valid &= darker;
        }
        previous = pixels;
        if (output) {
          const auto path = std::filesystem::path(output) /
                            (std::string(fontId == bitmapId ? "bitmap-" : "ttf-") + std::to_string(level) + ".pgm");
          FILE* file = std::fopen(path.c_str(), "wb");
          if (!file) {
            valid = false;
            continue;
          }
          std::fprintf(file, "P5\n%d %d\n255\n", width, height);
          valid &= std::fwrite(pixels.data(), 1, pixels.size(), file) == pixels.size();
          std::fclose(file);
        }
      }
    }
    renderer.setRenderMode(GfxRenderer::BW);
    renderer.removeFont(bitmapId);
    smokeFromJson(original.as<JsonVariantConst>());
    valid &= SETTINGS.saveToFile();
    return valid;
  }
  template <typename Capture>
  static bool verifySettingsBackZones(RenderLock& lock, const Capture& capture) {
    const auto savedOrientation = renderer.getOrientation();
    const auto savedInsets = renderer.getCalibrationInsets();
    const auto savedTheme = smokeThemeValue;
    const auto savedScale = SETTINGS.uiScale;
    const auto savedStatusSize = SETTINGS.displayStatusBarTextSize;
    bool valid = true;
    unsigned cases = 0;
    for (uint8_t theme = 0; theme < smoke_theme::COUNT; ++theme) {
      if (CrossPointSettings::isRetiredUiTheme(theme)) continue;
      setSmokeTheme(theme);
      UITheme::getInstance().reload();
      for (unsigned orientation = 0; orientation < 4; ++orientation) {
        for (uint8_t scale = 0; scale < CrossPointSettings::UI_SCALE_COUNT; ++scale) {
          SETTINGS.uiScale = scale;
          for (uint8_t statusSize = 0; statusSize < 3; ++statusSize) {
            SETTINGS.displayStatusBarTextSize = statusSize;
            renderer.setViewableInsets(orientation % 2 ? ScreenInsets{{{24, 16, 32, 24}}} : ScreenInsets{});
            renderer.setOrientation(static_cast<GfxRenderer::Orientation>(orientation));
            SettingsActivity editor(renderer, mappedInputManager);
            editor.onEnter();
            editor.enterCategory(2);
            editor.openSubmenu(SettingAction::ControlsTapsGestures);
            editor.render(std::move(lock));
            const auto header = TouchHeaderBackButton::compactHeaderRect(renderer);
            const auto back = TouchHeaderBackButton::layout(header).touchRect;
            const auto standardBackHeader = TouchHeaderBackButton::headerRect(renderer, mappedInputManager);
            valid &= header.y == standardBackHeader.y && header.height == standardBackHeader.height;
            valid &= header.height == 81 + UITheme::getDisplayStatusBarHeightIncrease();
            valid &= back.height >= 80 && back.y + back.height < header.y + header.height;
            valid &= TouchHeaderBackButton::contentTop(renderer, mappedInputManager) == header.y + header.height;
            const auto arrowBand = [&]() {
              uint32_t hash = 2166136261u;
              // Exclude the last rule pixel shared with the Settings tabs.
              for (int y = header.y; y < header.y + header.height - 1; ++y) {
                for (int x = header.x; x < header.x + 52; ++x) {
                  hash = (hash ^ static_cast<uint32_t>(renderer.isPixelBlack(x, y))) * 16777619u;
                }
              }
              return hash;
            };
            const uint32_t expectedArrowBand = arrowBand();
            freeink::ui::Interaction tab;
            bool found = false;
            for (int y = header.y; y < renderer.getScreenHeight(); ++y) {
              if (editor.app.hitPublished(back.x + 10, y, 2 /* Settings category tab */, tab)) {
                found = true;
                break;
              }
            }
            // The larger back target lives inside the taller header, above the tabs.
            const bool geometry = found && tab.value == 0 && tab.rect.y >= header.y + 80;
            if (!geometry)
              LOG_ERR("SMOKE", "Settings geometry: found=%d tab=%d,%d back=%d", found, tab.value, tab.rect.y, back.y);
            valid &= geometry;
            if (found) {
              // At the quiet right edge, header and tab rules must form one
              // continuous divider band, not two rules with blank rows between.
              const int x = header.x + header.width - 10;
              unsigned dividerBands = 0;
              bool inDivider = false;
              for (int y = header.y + header.height / 2; y <= tab.rect.y; ++y) {
                const bool black = renderer.isPixelBlack(x, y);
                if (black && !inDivider) ++dividerBands;
                inDivider = black;
              }
              if (dividerBands > 1)
                LOG_ERR("SMOKE", "Settings divider bands=%u x=%d y=%d..%d", dividerBands, x,
                        header.y + header.height / 2, tab.rect.y);
              // Classic intentionally omits the header rule.
              valid &= dividerBands <= 1;
            }
            const auto tap = [&](int x, int y) {
              mappedInputManager.simulatorInjectTouchDown(x, y);
              editor.loop();
              mappedInputManager.simulatorClearInputFrame();
              mappedInputManager.simulatorInjectTouchRelease(x, y);
              editor.loop();
              mappedInputManager.simulatorClearInputFrame();
            };
            if (found) {
              // The lower-right header edge must go Back rather than select Display.
              tap(back.x + 79, tab.rect.y - 2);
              if (editor.selectedCategoryIndex != 2 || editor.activeSubmenu != SettingAction::None)
                LOG_ERR("SMOKE", "Settings back result: category=%d submenu=%d tap=%d,%d", editor.selectedCategoryIndex,
                        static_cast<int>(editor.activeSubmenu), back.x + 79, tab.rect.y - 2);
              valid &= editor.selectedCategoryIndex == 2 && editor.activeSubmenu == SettingAction::None;
              editor.openSubmenu(SettingAction::ControlsTapsGestures);
              editor.render(std::move(lock));
              // The end of the visible heading is also part of the Back target.
              const int titleEnd = TouchHeaderBackButton::layout(header).titleX +
                                   renderer.getTextWidth(UI_12_FONT_ID, tr(STR_SETTINGS_TITLE), EpdFontFamily::BOLD) -
                                   1;
              tap(titleEnd, tab.rect.y - 32);
              valid &= editor.selectedCategoryIndex == 2 && editor.activeSubmenu == SettingAction::None;
              editor.render(std::move(lock));
              if (scale == 0 && statusSize == 0) {
                capture("settings-back-theme-" + std::to_string(theme) + "-orientation-" + std::to_string(orientation));
              }
              tap(tab.rect.x + tab.rect.width / 2, tab.rect.y + tab.rect.height / 2);
              valid &= editor.selectedCategoryIndex == 0;
            }
            editor.onExit();
            const auto verifyScreen = [&](Activity& screen, const char* name) {
              renderer.setOrientation(static_cast<GfxRenderer::Orientation>(orientation));
              screen.onEnter();
              screen.render(std::move(lock));
              if (arrowBand() != expectedArrowBand) {
                LOG_ERR("SMOKE", "Back header shifted on %s: theme=%u orientation=%u scale=%u status=%u", name, theme,
                        orientation, scale, statusSize);
                valid = false;
              }
              if (scale == 0 && statusSize == 0 && theme == smoke_theme::BOOKORBIT) {
                capture(std::string("back-header-") + name + "-orientation-" + std::to_string(orientation));
              }
              screen.onExit();
              renderer.setOrientation(static_cast<GfxRenderer::Orientation>(orientation));
            };
            {
              AboutActivity screen(renderer, mappedInputManager);
              verifyScreen(screen, "about");
            }
            {
              KeyboardLayoutsActivity screen(renderer, mappedInputManager);
              verifyScreen(screen, "keyboard-layouts");
            }
            {
              NetworkModeSelectionActivity screen(renderer, mappedInputManager);
              verifyScreen(screen, "file-transfer");
            }
            {
              DictionarySelectActivity screen(renderer, mappedInputManager);
              verifyScreen(screen, "dictionary");
            }
            {
              OpdsServerListActivity screen(renderer, mappedInputManager);
              verifyScreen(screen, "opds-servers");
            }
            {
              OptionSelectionActivity screen(renderer, mappedInputManager, "HeaderOptions", StrId::STR_LANGUAGE,
                                             {"First", "Second"}, 0, false, true);
              verifyScreen(screen, "options");
            }
            {
              SavedItemsHomeActivity screen(renderer, mappedInputManager);
              verifyScreen(screen, "saved-items");
            }
            ++cases;
            if (!valid) {
              LOG_ERR("SMOKE", "Settings back zone failed: theme=%u orientation=%u scale=%u status=%u", theme,
                      orientation, scale, statusSize);
              break;
            }
          }
        }
      }
    }
    setSmokeTheme(savedTheme);
    SETTINGS.uiScale = savedScale;
    SETTINGS.displayStatusBarTextSize = savedStatusSize;
    UITheme::getInstance().reload();
    renderer.setViewableInsets(savedInsets);
    renderer.setOrientation(savedOrientation);
    LOG_INF("SMOKE", "Back header consistency checked: %u configurations across 10 screens", cases);
    return valid;
  }

  template <typename Capture>
  static bool verifyPublisherBodyFont(RenderLock& lock, Epub& book, Section& section, const uint8_t mode,
                                      const Capture& capture) {
    const auto family = section.publisherBodyFontFamily();
    if (family != CssParser::hashFontFamily("Publisher Body")) return false;
    auto borrowedBook = std::shared_ptr<Epub>(&book, [](Epub*) {});
    EpubReaderDrawerActivity editor(renderer, mappedInputManager, borrowedBook, nullptr, 0.0f, 0, 0, false, false,
                                    false, false, false, false, false, false, true, true, 0, 0, 5, false);
    struct Probe {
      uint32_t family;
      unsigned calls = 0;
    } probe{family};
    editor.setPublisherBodyFontProbe(
        [](void* context) {
          auto& probe = *static_cast<Probe*>(context);
          ++probe.calls;
          return probe.family;
        },
        &probe);
    const auto requestedBeforeMenu = bookFontSystem.requestedFaces();
    const auto loadedBeforeMenu = bookFontSystem.loadedFaces();
    editor.onEnter();
    editor.render(std::move(lock));
    if (probe.calls) return false;
    editor.openPane(ReaderDrawerPane::ReaderFont);
    editor.render(std::move(lock));
    char buffer[64];
    bool valid = editor.publisherBodyFontActive() == (mode == 2) && probe.calls == (mode == 2 ? 1U : 0U) &&
                 bookFontSystem.requestedFaces() == requestedBeforeMenu &&
                 bookFontSystem.loadedFaces() == loadedBeforeMenu;
    if (mode == 2) {
      valid &= std::strcmp(editor.rowValue(ReaderDrawerCatalogItem::FontFamily, buffer, sizeof(buffer)), "Bitter") == 0;
      // A disabled row publishes no touch target, and direct/button activation is inert.
      freeink::ui::Interaction hit;
      for (int y = 0; y < renderer.getScreenHeight(); y += 2) {
        if (editor.app.hitPublished(renderer.getScreenWidth() / 2, y, EpubReaderDrawerActivity::ACTION_ROW, hit) &&
            hit.value == 0)
          valid = false;
      }
      editor.activateRow(ReaderDrawerCatalogItem::FontFamily);
      valid &= editor.state.pane == ReaderDrawerPane::ReaderFont;
      capture("publisher-body-font-" + std::to_string(renderer.getOrientation()));
      editor.draft.publisherFonts = 0;
      valid &= !editor.publisherBodyFontActive();
      editor.draft.publisherFonts = 2;
      editor.draft.embeddedStyle = false;
      valid &= !editor.publisherBodyFontActive();
      editor.draft.embeddedStyle = true;
      editor.draft.epubRenderMode = static_cast<uint8_t>(EpubRenderMode::Light);
      valid &= !editor.publisherBodyFontActive();
      editor.draft.epubRenderMode = 0;
    }
    editor.draft.publisherFonts = 0;
    editor.render(std::move(lock));
    freeink::ui::Interaction fallbackHit;
    bool fallbackTouchable = false;
    for (int y = 0; y < renderer.getScreenHeight(); y += 2) {
      if (editor.app.hitPublished(renderer.getScreenWidth() / 2, y, EpubReaderDrawerActivity::ACTION_ROW,
                                  fallbackHit) &&
          fallbackHit.value == 0)
        fallbackTouchable = true;
    }
    valid &= fallbackTouchable;
    editor.publisherBodyFontName[0] = '\0';
    editor.publisherBodyFontNameResolved = false;
    probe.family = CssParser::hashFontFamily("Missing Body");
    editor.draft.publisherFonts = 2;
    editor.resolvePublisherBodyFontName();
    valid &= !editor.publisherBodyFontActive();
    editor.onExit();
    return valid;
  }
  template <typename Capture>
  static bool verifyImageDisplay(const Capture& capture) {
    JsonDocument original;
    SETTINGS.toJson(original);
    bool valid = true;
    const SettingInfo* images = nullptr;
    const auto settings = getBaseSettingsList();
    for (const auto& setting : settings) {
      if (settingKeyIs(setting, "imageGrayscale")) return false;
      if (settingKeyIs(setting, "imageRendering")) images = &setting;
    }
    if (!images || images->enumValues.size() != ImageDisplayMode::Count || !images->valueGetter || !images->valueSetter)
      return false;

    // Released global settings, including hidden/placeholder with grayscale off.
    for (uint8_t rendering = 0; rendering < 3; ++rendering) {
      for (uint8_t grayscale = 0; grayscale < 2; ++grayscale) {
        JsonDocument legacy;
        legacy["imageRendering"] = rendering;
        legacy["imageGrayscale"] = grayscale;
        smokeFromJson(legacy.as<JsonVariantConst>());
        valid &= images->valueGetter() == ImageDisplayMode::selected(rendering, grayscale);
        JsonDocument saved;
        SETTINGS.toJson(saved);
        valid &= saved["imageRendering"].as<int>() == rendering && saved["imageGrayscale"].as<int>() == grayscale;
        valid &= SETTINGS.saveToFile();
        SETTINGS.imageRendering = 0;
        SETTINGS.imageGrayscale = 1;
        smokeLoadSettings();
        valid &= SETTINGS.imageRendering == rendering && SETTINGS.imageGrayscale == grayscale;
      }
    }
    for (uint8_t mode = 0; mode < ImageDisplayMode::Count; ++mode) {
      images->valueSetter(mode);
      valid &= images->valueGetter() == mode;
      const uint8_t rendering = mode == ImageDisplayMode::Placeholder ? 1 : mode == ImageDisplayMode::Hidden ? 2 : 0;
      valid &= SETTINGS.imageRendering == rendering;
      if (rendering == 0) valid &= SETTINGS.imageGrayscale == (mode == ImageDisplayMode::Grayscale);
    }
    images->valueSetter(ImageDisplayMode::BlackAndWhite);
    {
      RenderLock lock;
      SettingsActivity menu(renderer, mappedInputManager);
      menu.onEnter();
      menu.selectedCategoryIndex = 1;
      menu.setCurrentSettingsForCategory();
      const auto it = std::find_if(menu.currentSettings->begin(), menu.currentSettings->end(),
                                   [](const SettingInfo& setting) { return settingKeyIs(setting, "imageRendering"); });
      valid &= it != menu.currentSettings->end();
      if (it != menu.currentSettings->end()) {
        menu.selectedSettingIndex = 1 + static_cast<int>(std::distance(menu.currentSettings->begin(), it));
        menu.render(std::move(lock));
        menu.toggleCurrentSetting();
        valid &= menu.optionPopup.isActive() && menu.optionPopup.simulatorSelectedIndex() == 1 &&
                 std::strcmp(menu.optionPopup.simulatorOptionLabel(1), tr(STR_IMAGES_DISPLAY_BW)) == 0;
        menu.render(std::move(lock));
        capture("image-display-settings");
      }
      menu.onExit();

      EpubReaderDrawerActivity drawer(renderer, mappedInputManager, {}, nullptr, 0.0f, 0, 0, false, false, false, false,
                                      false, false, false, false, true, true, 0, 0, 5, false);
      drawer.onEnter();
      drawer.state.tab = ReaderDrawerTab::Layout;
      for (int mode = 0; mode < ImageDisplayMode::Count; ++mode) {
        drawer.showEnumOptions(ReaderDrawerCatalogItem::Images);
        valid &= drawer.enumOptionValues.size() == ImageDisplayMode::Count;
        drawer.selectEnumOption(mode);
        valid &= ImageDisplayMode::selected(drawer.draft.imageRendering, drawer.draft.imageGrayscale) == mode;
      }
      drawer.showEnumOptions(ReaderDrawerCatalogItem::Images);
      drawer.selectEnumOption(ImageDisplayMode::BlackAndWhite);
      drawer.showEnumOptions(ReaderDrawerCatalogItem::Images);
      valid &= drawer.enumOptionSelectedIndex == 1;
      char label[32];
      valid &= std::strcmp(drawer.rowValue(ReaderDrawerCatalogItem::Images, label, sizeof(label)),
                           tr(STR_IMAGES_DISPLAY_BW)) == 0;
      drawer.render(std::move(lock));
      capture("image-display-reader");
      drawer.onExit();
    }
    smokeFromJson(original.as<JsonVariantConst>());
    valid &= SETTINGS.saveToFile();
    return valid;
  }

  template <typename Capture>
  static bool verifyPreview(const Capture& capture) {
    const auto savedInsets = renderer.getCalibrationInsets();
    const auto savedOrientation = renderer.getOrientation();
    const auto savedMargin = SETTINGS.screenMarginHorizontal;
    const auto savedAlignment = SETTINGS.paragraphAlignment;
    renderer.setViewableInsets(ScreenInsets{{{21, 7, 32, 13}}});
    bool valid = true;
    for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::PortraitInverted,
                                   GfxRenderer::LandscapeClockwise, GfxRenderer::LandscapeCounterClockwise}) {
      renderer.setOrientation(orientation);
      for (const uint8_t margin : {12, 48}) {
        SETTINGS.screenMarginHorizontal = margin;
        sdFontSystem.ensureLoaded(renderer);
        const int fontId = SETTINGS.getReaderFontId();
        int top, right, bottom, left;
        renderer.getOrientedViewableTRBL(&top, &right, &bottom, &left);
        const int clockReservation = ReaderUtils::getTopStatusBarReservedHeight(renderer);
        const int y =
            top + std::max(static_cast<int>(SETTINGS.screenMarginVertical),
                           clockReservation > 0 ? clockReservation + ReaderUtils::TOP_STATUS_BAR_TEXT_PADDING : 0);
        const int width = renderer.getScreenWidth() - left - right - margin * 2;
        for (const auto alignment : {CssTextAlign::Left, CssTextAlign::Right}) {
          SETTINGS.paragraphAlignment = static_cast<uint8_t>(alignment);
          BlockStyle style;
          style.alignment = alignment;
          const int wordX = alignment == CssTextAlign::Left
                                ? 0
                                : width - renderer.getTextAdvanceX(fontId, "Preview", EpdFontFamily::REGULAR);
          auto block = std::make_shared<TextBlock>(
              std::vector<std::string>{"Preview"}, std::vector<int16_t>{static_cast<int16_t>(wordX)},
              std::vector<EpdFontFamily::Style>{EpdFontFamily::REGULAR}, std::vector<uint8_t>{},
              std::vector<uint16_t>{}, std::vector<uint16_t>{}, std::vector<uint8_t>{}, std::vector<bool>{false},
              style);
          Page page;
          page.elements.push_back(std::make_unique<PageLine>(block, 0, 0));
          auto model = std::make_unique<TouchReaderPreviewModel>();
          valid &= model->capture(page, renderer, fontId, SETTINGS.lineHeightPercent, left + margin, y);
          EpubReaderDrawerActivity editor(renderer, mappedInputManager, {}, model.get(), 0.0f, 0, 0, false, false,
                                          false, false, false, false, false, false, true, true, 0, 0, 5, false);
          editor.onEnter();
          const auto bounds = [&]() {
            const auto area = editor.previewBounds();
            std::array<int, 4> result{renderer.getScreenWidth(), renderer.getScreenHeight(), -1, -1};
            for (int py = 0; py < area.bottom(); ++py) {
              for (int px = 0; px < renderer.getScreenWidth(); ++px) {
                if (!renderer.isPixelBlack(px, py)) continue;
                result[0] = std::min(result[0], px);
                result[1] = std::min(result[1], py);
                result[2] = std::max(result[2], px);
                result[3] = std::max(result[3], py);
              }
            }
            return result;
          };
          const auto draw = [&]() {
            renderer.clearScreen();
            editor.previewDirty = true;
            std::optional<FontCacheManager::PrewarmScope> prewarm;
            int previewFontId;
            return editor.renderPreview(previewFontId, prewarm);
          };
          const std::string stem = "reader-preview-o-" + std::to_string(orientation) + "-margin-" +
                                   std::to_string(margin) + "-align-" + std::to_string(static_cast<int>(alignment));
          valid &= draw();
          const auto source = bounds();
          capture(stem + "-source");
          // A rebuilt font uses the reflow path even at the original point size.
          // Its page edges must still match the captured reader layout.
          editor.previewFontMetricsChanged = true;
          valid &= draw();
          const auto reflow = bounds();
          const bool sameBounds = source[2] >= source[0] && source == reflow;
          if (!sameBounds) {
            LOG_ERR("SMOKE", "%s moved from x=%d..%d to x=%d..%d after preview reflow", stem.c_str(), source[0],
                    source[2], reflow[0], reflow[2]);
          }
          valid &= sameBounds;
          capture(stem + "-reflow");
          editor.draft.readerFontPointSize += 2;
          valid &= draw();
          valid &= bounds()[2] >= bounds()[0];
          capture(stem + "-larger-font");
          editor.onExit();
        }
      }
    }
    SETTINGS.screenMarginHorizontal = savedMargin;
    SETTINGS.paragraphAlignment = savedAlignment;
    renderer.setViewableInsets(savedInsets);
    renderer.setOrientation(savedOrientation);
    return valid;
  }

  template <typename Capture>
  static bool verify(RenderLock& lock, const Capture& capture) {
    namespace fui = freeink::ui;
    const auto savedScale = SETTINGS.uiScale;
    const auto savedOrientation = renderer.getOrientation();
    bool valid = verifyPreview(capture);
    for (const auto orientation :
         {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise, GfxRenderer::LandscapeCounterClockwise}) {
      renderer.setOrientation(orientation);
      for (uint8_t scale = 0; scale < CrossPointSettings::UI_SCALE_COUNT; ++scale) {
        SETTINGS.uiScale = scale;
        EpubReaderDrawerActivity editor(renderer, mappedInputManager, {}, nullptr, 0.0f, 0, 0, false, false, false,
                                        false, false, false, false, false, true, true, 0, 0, 5, false);
        editor.onEnter();
        editor.openPane(ReaderDrawerPane::ReaderFont);
        valid &= editor.paneRows.size() == 4;  // This regression needs an installed TTF family.
        const auto stem = "reader-font-o-" + std::to_string(orientation) + "-scale-" + std::to_string(scale);
        const auto checkRows = [&]() {
          fui::Interaction tab;
          if (!editor.app.hitPublished(renderer.getScreenWidth() / 10, renderer.getScreenHeight() - 28,
                                       editor.ACTION_TAB, tab))
            return false;
          bool found = false;
          for (int y = 0; y < renderer.getScreenHeight(); ++y) {
            fui::Interaction row;
            if (!editor.app.hitPublished(renderer.getScreenWidth() / 2, y, editor.ACTION_ROW, row)) continue;
            found = true;
            if (row.rect.bottom() > tab.rect.y) {
              LOG_ERR("SMOKE", "Reader row %d ends at %d, past navigation at %d", row.value, row.rect.bottom(),
                      tab.rect.y);
              return false;
            }
          }
          return found;
        };
        renderer.clearScreen();
        editor.render(std::move(lock));
        valid &= checkRows();
        capture(stem + "-top");
        if (editor.visibleRows < static_cast<int>(editor.paneRows.size())) {
          const int x = renderer.getScreenWidth() / 2;
          const int y = renderer.getScreenHeight() - 100;
          mappedInputManager.simulatorInjectTouchDown(x, y);
          editor.loop();
          mappedInputManager.simulatorClearInputFrame();
          mappedInputManager.simulatorInjectTouchRelease(x, y - 100);
          editor.loop();
          mappedInputManager.simulatorClearInputFrame();
          editor.render(std::move(lock));
          valid &= checkRows() && editor.state.paneTopIndex > 0;
          capture(stem + "-swipe");
          editor.scrollBy(-100);
          editor.render(std::move(lock));
        }
        // Traverse the production button path to bring the final row into view.
        for (int i = 0; i < 3; ++i) {
          mappedInputManager.simulatorInjectRelease(mappedInputManager.menuButton(MappedInputManager::Button::Down));
          editor.loop();
          mappedInputManager.simulatorClearInputFrame();
          editor.render(std::move(lock));
          valid &= checkRows() && editor.simulatorFocusedRowVisible();
        }
        capture(stem + "-last");
        // Find the published TTF target and activate it through touch routing.
        fui::Interaction ttf;
        bool foundTtf = false;
        for (int y = 0; y < renderer.getScreenHeight(); ++y) {
          if (editor.app.hitPublished(renderer.getScreenWidth() / 2, y, editor.ACTION_ROW, ttf) && ttf.value == 3) {
            foundTtf = true;
            break;
          }
        }
        valid &= foundTtf;
        if (foundTtf) {
          const int x = ttf.rect.x + ttf.rect.width / 2;
          const int y = ttf.rect.y + ttf.rect.height / 2;
          mappedInputManager.simulatorInjectTouchDown(x, y);
          editor.loop();
          mappedInputManager.simulatorClearInputFrame();
          mappedInputManager.simulatorInjectTouchRelease(x, y);
          editor.loop();
          mappedInputManager.simulatorClearInputFrame();
          valid &= editor.state.pane == ReaderDrawerPane::TtfRendering;
          editor.render(std::move(lock));
          valid &= checkRows();
          capture(stem + "-ttf");
          editor.scrollBy(100);
          editor.render(std::move(lock));
          valid &= checkRows() && editor.state.paneTopIndex ==
                                      std::max(0, static_cast<int>(editor.paneRows.size()) - editor.visibleRows);
          capture(stem + "-ttf-last");
        }
        editor.onExit();
      }
    }
    SETTINGS.uiScale = savedScale;
    renderer.setOrientation(savedOrientation);
    return valid;
  }
};

// Detached activities exercise real popup callbacks and fixed/flowing readers
// while the smoke runner holds the render mutex.
// Reads the focus state the list screens keep private (ListFocus-t smoke mode).
struct ListFocusSmokeTest {
  static bool shown(const OptionSelectionActivity& list) { return list.focus_.isShown(); }
  static int selected(const OptionSelectionActivity& list) { return list.selectedIndex_; }
  static bool marksCurrent(const OptionSelectionActivity& list) { return list.currentIndex_ >= 0; }
  static bool shown(const OpdsServerListActivity& list) { return list.focus.isShown(); }
  static bool popupOpen(const OpdsServerListActivity& list) { return list.optionPopup.isActive(); }
  static bool shown(const FileBrowserActionActivity& menu) { return menu.optionPopup.simulatorFocusShown(); }
  static int selected(const FileBrowserActionActivity& menu) { return menu.optionPopup.simulatorSelectedIndex(); }
  static bool chose(const FileBrowserActionActivity& menu) { return menu.selectionMade; }
  static bool shown(const NearbyBookTransferActivity& screen) { return screen.listFocus_.isShown(); }
  static int selected(const NearbyBookTransferActivity& screen) { return screen.selectedIndex_; }
};

struct StatusBarFeatureSmokeTest {
  using Capture = std::function<void(const std::string&)>;
  // Taps or confirms the selected row; false only when a touch row could not be found.
  static bool press(StatusBarSettingsActivity& editor) {
    if (mappedInputManager.hasTouchHardware()) {
      freeink::ui::Interaction hit;
      const int x = renderer.getScreenWidth() / 2;
      for (int y = 0; y < renderer.getScreenHeight(); y += 4) {
        if (!editor.app.hitPublished(x, y, StatusBarSettingsActivity::ACTION_ROW, hit) ||
            hit.value != editor.selectedIndex)
          continue;
        const int tapY = hit.rect.y + hit.rect.height / 2;
        mappedInputManager.simulatorInjectTouchDown(x, tapY);
        editor.loop();
        mappedInputManager.simulatorClearInputFrame();
        mappedInputManager.simulatorInjectTouchRelease(x, tapY);
        editor.loop();
        mappedInputManager.simulatorClearInputFrame();
        return true;
      }
      return false;
    }
    mappedInputManager.simulatorInjectPress(MappedInputManager::Button::Confirm);
    editor.loop();
    mappedInputManager.simulatorClearInputFrame();
    mappedInputManager.simulatorInjectRelease(MappedInputManager::Button::Confirm);
    editor.loop();
    mappedInputManager.simulatorClearInputFrame();
    return true;
  }
  static bool open(StatusBarSettingsActivity& editor) { return press(editor) && editor.optionPopup.isActive(); }
  // Toggle rows flip in place without opening a popup.
  static bool flip(StatusBarSettingsActivity& editor) { return press(editor) && !editor.optionPopup.isActive(); }
  static bool choose(StatusBarSettingsActivity& editor, int index, RenderLock& lock) {
    editor.render(std::move(lock));
    if (mappedInputManager.hasTouchHardware()) {
      const auto hit = editor.optionPopup.simulatorOptionRect(index);
      if (hit.width <= 0 || hit.height <= 0) return false;
      mappedInputManager.simulatorInjectTouchDown(hit.x + hit.width / 2, hit.y + hit.height / 2);
      editor.loop();
      mappedInputManager.simulatorClearInputFrame();
      mappedInputManager.simulatorInjectTouchRelease(hit.x + hit.width / 2, hit.y + hit.height / 2);
      editor.loop();
      mappedInputManager.simulatorClearInputFrame();
      return !editor.optionPopup.isActive();
    }
    // Start from the current option, and move through the real menu mapping.
    for (int i = 0; i < index; ++i) {
      mappedInputManager.simulatorInjectRelease(mappedInputManager.menuButton(MappedInputManager::Button::Down));
      editor.loop();
      mappedInputManager.simulatorClearInputFrame();
    }
    mappedInputManager.simulatorInjectPress(MappedInputManager::Button::Confirm);
    editor.loop();
    mappedInputManager.simulatorClearInputFrame();
    mappedInputManager.simulatorInjectRelease(MappedInputManager::Button::Confirm);
    editor.loop();
    mappedInputManager.simulatorClearInputFrame();
    return !editor.optionPopup.isActive();
  }
  static bool chapterPercentage(RenderLock& lock, const Capture& capture) {
    const auto framebufferHash = [] {
      uint64_t hash = 14695981039346656037ull;
      const auto* pixels = renderer.getFrameBuffer();
      for (size_t i = 0; i < renderer.getBufferSize(); ++i) hash = (hash ^ pixels[i]) * 1099511628211ull;
      return hash;
    };
    // Clock and Date precede it whenever the device can show the time (this fork: every board once set).
    const int chapterIndex = halClock.canDisplayTime() ? 8 : 6;
    const int emptyIndex = chapterIndex + 3;
    for (const auto position : {ReaderStatusBarPosition::Top, ReaderStatusBarPosition::Bottom}) {
      auto config = ReaderStatusBarConfig{};
      config.slots[0] = ReaderStatusBarItem::BookProgressPercentage;
      SETTINGS.setReaderStatusBar(position, config);
      StatusBarSettingsActivity editor(renderer, mappedInputManager, true);
      editor.onEnter();
      editor.selectedIndex = position == ReaderStatusBarPosition::Top ? 0 : 1;
      editor.handleSelection();
      editor.render(std::move(lock));
      if (!open(editor)) return false;
      editor.render(std::move(lock));
      const auto stem =
          position == ReaderStatusBarPosition::Top ? "chapter-percentage-top" : "chapter-percentage-bottom";
      capture(std::string(stem) + "-picker");
      if (std::strcmp(editor.optionPopup.simulatorOptionLabel(chapterIndex), tr(STR_CHAPTER_PROGRESS_PERCENTAGE)))
        return false;
      if (!choose(editor, mappedInputManager.hasTouchHardware() ? chapterIndex : 1, lock)) return false;
      editor.render(std::move(lock));
      editor.render(std::move(lock));
      capture(stem);
      if (SETTINGS.readerStatusBar(position).slots[0] != ReaderStatusBarItem::ChapterProgressPercentage) return false;
      if (!open(editor) || !choose(editor, mappedInputManager.hasTouchHardware() ? emptyIndex : 3, lock)) return false;
      if (SETTINGS.readerStatusBar(position).slots[0] != ReaderStatusBarItem::Empty) return false;
      editor.render(std::move(lock));
      editor.render(std::move(lock));
      if (!open(editor) ||
          !choose(editor, mappedInputManager.hasTouchHardware() ? chapterIndex : chapterIndex + 1, lock))
        return false;
      editor.onExit();
      if (!smokeLoadSettings() ||
          SETTINGS.readerStatusBar(position).slots[0] != ReaderStatusBarItem::ChapterProgressPercentage)
        return false;
      // Compare actual glyph pixels against the existing book-percentage formatter.
      // Different book/chapter values catch accidentally rendering the book value.
      config = SETTINGS.readerStatusBar(position);
      ReaderStatusBarContent content;
      content.bookProgress = 75.12f;
      content.chapterProgress = 35.25f;
      for (uint8_t format = 0; format < 3; ++format) {
        config.percentageFormat = format;
        SETTINGS.setReaderStatusBar(position, config);
        renderer.clearScreen();
        GUI.drawReaderStatusBar(renderer, position, content);
        capture(std::string(stem) + "-format-" + std::to_string(format));
        const auto chapterHash = framebufferHash();
        auto reference = config;
        reference.slots[0] = ReaderStatusBarItem::BookProgressPercentage;
        content.bookProgress = content.chapterProgress;
        renderer.clearScreen();
        GUI.drawReaderStatusBar(renderer, position, content, &reference);
        if (chapterHash != framebufferHash()) return false;
        content.bookProgress = 75.12f;
      }
      content.chapterProgress = -1;
      content.chapterPage = 1;
      content.chapterPageCount = 4;
      renderer.clearScreen();
      GUI.drawReaderStatusBar(renderer, position, content);
      const auto fallbackHash = framebufferHash();
      content.chapterProgress = 25;
      renderer.clearScreen();
      GUI.drawReaderStatusBar(renderer, position, content);
      if (fallbackHash != framebufferHash()) return false;
    }
    return true;
  }
  // Rows after the seven slots and five option rows: Center Status Bar, then Separator.
  static bool centeredBar(RenderLock& lock, const Capture& capture) {
    constexpr int centerRow = 12;
    constexpr int separatorRow = 13;
    const auto original = SETTINGS.readerStatusBar(ReaderStatusBarPosition::Bottom);
    auto config = ReaderStatusBarConfig{};
    config.slots = {ReaderStatusBarItem::TimeLeftChapter,
                    ReaderStatusBarItem::Empty,
                    ReaderStatusBarItem::Empty,
                    ReaderStatusBarItem::TitleChapter,
                    ReaderStatusBarItem::ChapterPageCount,
                    ReaderStatusBarItem::BookProgressPercentage,
                    ReaderStatusBarItem::Empty};
    SETTINGS.setReaderStatusBar(ReaderStatusBarPosition::Bottom, config);
    StatusBarSettingsActivity editor(renderer, mappedInputManager, true);
    editor.onEnter();
    editor.selectedIndex = 1;
    editor.handleSelection();
    if (editor.visibleItemCount != centerRow + 1) return false;
    editor.selectedIndex = centerRow;
    editor.render(std::move(lock));
    editor.render(std::move(lock));
    capture("centered-settings-off");
    if (!flip(editor) || !SETTINGS.readerStatusBar(ReaderStatusBarPosition::Bottom).centered) return false;
    if (editor.visibleItemCount != separatorRow + 1) return false;
    editor.selectedIndex = separatorRow;
    editor.render(std::move(lock));
    editor.render(std::move(lock));
    capture("centered-settings-on");
    if (!open(editor)) return false;
    editor.render(std::move(lock));
    capture("centered-separator-picker");
    if (std::strcmp(editor.optionPopup.simulatorOptionLabel(1), "\xE2\x80\x93") != 0) return false;
    if (std::strcmp(editor.optionPopup.simulatorOptionLabel(3), "\xC2\xB7") != 0) return false;
    if (!choose(editor, 3, lock)) return false;
    editor.render(std::move(lock));
    editor.render(std::move(lock));
    capture("centered-settings-middle-dot");
    editor.onExit();
    if (!smokeLoadSettings()) return false;
    const auto saved = SETTINGS.readerStatusBar(ReaderStatusBarPosition::Bottom);
    SETTINGS.setReaderStatusBar(ReaderStatusBarPosition::Bottom, original);
    SETTINGS.saveToFile();
    return saved.centered && saved.separator == ReaderStatusBarSeparator::MiddleDot;
  }
  // Opened with a finger, the list shows no focus ring: the first Down only shows it on the first
  // row and a Confirm with no ring opens nothing (OrbitInk charter, util/ListFocus.h).
  static bool touchOpenedFocus(RenderLock& lock) {
    if (!mappedInputManager.hasTouchHardware()) return true;
    InputFocus::buttonsInUse() = false;
    StatusBarSettingsActivity editor(renderer, mappedInputManager, false, false, true);
    editor.onEnter();
    editor.render(std::move(lock));
    const auto release = [&editor, &lock](const MappedInputManager::Button button) {
      mappedInputManager.simulatorInjectRelease(button);
      editor.loop();
      mappedInputManager.simulatorClearInputFrame();
      editor.render(std::move(lock));
    };
    bool ok = !editor.focus.isShown();
    release(MappedInputManager::Button::Confirm);
    ok = ok && editor.focus.isShown() && editor.selectedIndex == 0 && !editor.optionPopup.isActive();
    if (!ok) LOG_ERR("SMOKE", "Touch-opened status bar list: hidden ring not revealed by the first Confirm");
    release(mappedInputManager.menuButton(MappedInputManager::Button::Down));
    if (ok && editor.selectedIndex != 1) {
      LOG_ERR("SMOKE", "Touch-opened status bar list: Down after the reveal did not move (%d)", editor.selectedIndex);
      ok = false;
    }
    editor.onExit();
    return ok;
  }
  static bool settings(RenderLock& lock, const Capture& capture) {
    // The checks below set the focus mode; leave it as the next smoke step found it.
    struct FocusModeRestore {
      bool saved = InputFocus::buttonsInUse();
      ~FocusModeRestore() { InputFocus::buttonsInUse() = saved; }
    } restoreFocusMode;
    if (!touchOpenedFocus(lock)) return false;
    SETTINGS.legacyXtcTopUsesBottom = 1;
    const auto top = SETTINGS.topReaderStatusBar.slots;
    const auto bottom = SETTINGS.bottomReaderStatusBar.slots;
    const auto language = I18N.getLanguage();
    for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise,
                                   GfxRenderer::PortraitInverted, GfxRenderer::LandscapeCounterClockwise}) {
      renderer.setOrientation(orientation);
      for (int bar = 0; bar < 2; ++bar) {
        // A buttons user: the focus ring shows at once, so each Down moves it.
        InputFocus::buttonsInUse() = true;
        StatusBarSettingsActivity editor(renderer, mappedInputManager, true);
        editor.onEnter();
        editor.selectedIndex = bar;
        editor.handleSelection();
        editor.render(std::move(lock));
        // Reach the final Hide row through actual button navigation, including
        // the variable-height list's scrolling and section boundaries.
        for (int i = 0; i < 11; ++i) {
          mappedInputManager.simulatorInjectRelease(mappedInputManager.menuButton(MappedInputManager::Button::Down));
          editor.loop();
          mappedInputManager.simulatorClearInputFrame();
          editor.render(std::move(lock));
        }
        if (editor.selectedIndex != 11 || !editor.simulatorSelectedRowVisible) return false;
        for (int repeat = 0; repeat < 4; ++repeat) {
          const auto position = bar ? ReaderStatusBarPosition::Bottom : ReaderStatusBarPosition::Top;
          const bool before = SETTINGS.readerStatusBar(position).hidden;
          if (!flip(editor)) return false;
          if (SETTINGS.readerStatusBar(position).hidden == before || SETTINGS.topReaderStatusBar.slots != top ||
              SETTINGS.bottomReaderStatusBar.slots != bottom || SETTINGS.legacyXtcTopUsesBottom != 1)
            return false;
          editor.render(std::move(lock));
          if (!editor.simulatorSelectedRowVisible) return false;
          if (repeat == 0)
            capture("hide-row-lang-" + std::to_string(static_cast<int>(language)) + "-o-" +
                    std::to_string(orientation) + "-bar-" + std::to_string(bar));
        }
        editor.onExit();
      }
    }

    for (uint8_t size = 0; size < 3; ++size) {
      SETTINGS.displayStatusBarTextSize = 0;
      const auto readerSize = SETTINGS.statusBarTextSize;
      InputFocus::buttonsInUse() = true;
      StatusBarSettingsActivity editor(renderer, mappedInputManager, false, false, true);
      editor.onEnter();
      editor.render(std::move(lock));
      for (int i = 0; i < 4; ++i) {
        mappedInputManager.simulatorInjectRelease(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        editor.loop();
        mappedInputManager.simulatorClearInputFrame();
        editor.render(std::move(lock));
      }
      if (editor.selectedIndex != 4 || !editor.simulatorSelectedRowVisible) return false;
      if (!open(editor)) return false;
      if (!choose(editor, size, lock) || SETTINGS.displayStatusBarTextSize != size ||
          SETTINGS.statusBarTextSize != readerSize)
        return false;
      editor.render(std::move(lock));
      editor.render(std::move(lock));
      capture("global-size-editor-" + std::to_string(size));
      editor.onExit();
    }
    // Battery styles are per bar: changing one must leave the others untouched.
    const auto displayBattery = SETTINGS.displayStatusBar.batteryStyle;
    const auto readerTopBattery = SETTINGS.topReaderStatusBar.batteryStyle;
    const auto readerBottomBattery = SETTINGS.bottomReaderStatusBar.batteryStyle;
    for (int style = 2; style >= 0; --style) {
      SETTINGS.displayStatusBar.batteryStyle = ReaderStatusBarBatteryStyle::IconAndPercent;
      StatusBarSettingsActivity editor(renderer, mappedInputManager, false, false, true);
      editor.onEnter();
      editor.selectedIndex = 3;
      editor.render(std::move(lock));
      if (!open(editor) || !choose(editor, style, lock) ||
          SETTINGS.displayStatusBar.batteryStyle != static_cast<ReaderStatusBarBatteryStyle>(style) ||
          SETTINGS.topReaderStatusBar.batteryStyle != readerTopBattery ||
          SETTINGS.bottomReaderStatusBar.batteryStyle != readerBottomBattery)
        return false;
      editor.render(std::move(lock));
      editor.render(std::move(lock));
      capture("global-battery-editor-" + std::to_string(style));
      editor.onExit();
    }
    for (int style = 2; style >= 0; --style) {
      SETTINGS.bottomReaderStatusBar.batteryStyle = ReaderStatusBarBatteryStyle::IconAndPercent;
      StatusBarSettingsActivity editor(renderer, mappedInputManager, true);
      editor.onEnter();
      editor.selectedIndex = 1;
      editor.handleSelection();
      editor.selectedIndex = 7;
      editor.render(std::move(lock));
      if (!open(editor) || !choose(editor, style, lock) ||
          SETTINGS.bottomReaderStatusBar.batteryStyle != static_cast<ReaderStatusBarBatteryStyle>(style) ||
          SETTINGS.topReaderStatusBar.batteryStyle != readerTopBattery)
        return false;
      editor.render(std::move(lock));
      editor.render(std::move(lock));
      capture("bottom-battery-editor-" + std::to_string(style));
      editor.onExit();
    }
    SETTINGS.displayStatusBar.batteryStyle = displayBattery;
    SETTINGS.bottomReaderStatusBar.batteryStyle = readerBottomBattery;
    return true;
  }
  static bool tapRouting() {
    if (!mappedInputManager.hasTouchHardware()) return true;
    SETTINGS.disableReaderTouchscreen = 0;
    SETTINGS.disablePageTurnGestures = 0;
    SETTINGS.pageTurnGesture = CrossPointSettings::TAP_ONLY;
    SETTINGS.previousPageGesture = CrossPointSettings::TAP_ONLY;
    SETTINGS.topReaderStatusBar.hidden = false;
    SETTINGS.bottomReaderStatusBar.hidden = false;
    SETTINGS.topReaderStatusBar.slots.fill(ReaderStatusBarItem::Battery);
    SETTINGS.bottomReaderStatusBar.slots.fill(ReaderStatusBarItem::Battery);
    mappedInputManager.setReaderMode(true);
    for (int orientation = 0; orientation < 4; ++orientation) {
      renderer.setOrientation(static_cast<GfxRenderer::Orientation>(orientation));
      // A known page count isolates input routing from TXT pagination and SD caches.
      TxtReaderActivity reader(renderer, mappedInputManager,
                               std::make_unique<Txt>("/books/tap-routing.txt", ORBITINK_DATA_DIR), 1);
      reader.totalPages = 20;
      int top, right, bottom, left;
      renderer.getOrientedViewableTRBL(&top, &right, &bottom, &left);
      const int topY = UITheme::getTopStatusBarY(renderer);
      const int bottomY = renderer.getScreenHeight() - bottom - 1;
      // Include near misses beyond the old 32 px targets, both bezel margins,
      // and the first page-turn pixel just outside each expanded target.
      const int topEnd = topY + std::max(64, UITheme::getReaderStatusBarHeight(ReaderStatusBarPosition::Top, renderer));
      const int bottomStart = renderer.getScreenHeight() - bottom - std::max(64, UITheme::getStatusBarHeight(renderer));
      for (const bool hideOnTap : {false, true}) {
        SETTINGS.tapToHideStatusBar = hideOnTap;
        for (const int y : {0, topY, topY + 48, topEnd - 1, topEnd, renderer.getScreenHeight() / 2, bottomStart - 1,
                            bottomStart, bottomY - 48, bottomY, renderer.getScreenHeight() - 1}) {
          const bool toggleBars = hideOnTap && (y < topEnd || y >= bottomStart);
          for (const bool previous : {false, true}) {
            reader.currentPage = 5;
            reader.statusBarVisible = true;
            const int x = renderer.getScreenWidth() * (previous ? 1 : 5) / 6;
            // Tapping again must also restore bars hidden by the first tap.
            for (int tap = 0; tap < 2; ++tap) {
              mappedInputManager.simulatorInjectTouchDown(x, y);
              mappedInputManager.simulatorInjectTouchRelease(x, y);
              reader.loop();
              mappedInputManager.simulatorClearInputFrame();
              const int expectedPage = toggleBars ? 5 : 5 + (tap + 1) * (previous ? -1 : 1);
              if (reader.currentPage != expectedPage || reader.statusBarVisible != (!toggleBars || tap == 1))
                return false;
            }
          }
        }
      }
    }
    mappedInputManager.setReaderMode(false);
    LOG_INF("SMOKE", "Reader status-bar tap setting and page routing passed in all orientations");
    return true;
  }
  static bool txt(RenderLock& lock, const Capture& capture) {
    const char* path = "/books/status-feature.txt";
    auto file = Storage.open(path, O_WRONLY | O_CREAT | O_TRUNC);
    if (!file) return false;
    for (int i = 0; i < 1200; ++i) {
      const auto line =
          "Paragraph " + std::to_string(i) + " preserves the reading position through status bar edits.\n";
      if (file.write(reinterpret_cast<const uint8_t*>(line.data()), line.size()) != line.size()) return false;
    }
    file.close();
    auto book = std::make_unique<Txt>(path, ORBITINK_DATA_DIR);
    if (!book->load()) return false;
    book->setupCacheDir();
    TxtReaderActivity reader(renderer, mappedInputManager, std::move(book), 1);
    SETTINGS.topReaderStatusBar.hidden = false;
    SETTINGS.bottomReaderStatusBar.hidden = false;
    reader.render(std::move(lock));
    reader.currentPage = std::min(4, reader.totalPages - 1);
    const auto originalOffset = reader.pageOffsets[reader.currentPage];
    for (const unsigned mask : {0, 1, 3, 2, 0, 3, 0}) {
      const auto offset = originalOffset;
      SETTINGS.topReaderStatusBar.hidden = mask & 1;
      SETTINGS.bottomReaderStatusBar.hidden = mask & 2;
      reader.render(std::move(lock));
      const auto next = reader.currentPage + 1;
      if (reader.pageOffsets[reader.currentPage] > offset ||
          (next < reader.totalPages && reader.pageOffsets[next] <= offset))
        return false;
      if ((mask & 1) && reader.cachedTopStatusBarHeight != 0) return false;
      if ((mask & 2) && reader.cachedFooterReservedHeight != SETTINGS.screenMarginVertical) return false;
      capture("txt-hidden-" + std::to_string(mask));
    }
    if (!reader.saveProgress(reader.currentPage)) return false;
    auto reopened = std::make_unique<Txt>(path, ORBITINK_DATA_DIR);
    if (!reopened->load()) return false;
    TxtReaderActivity second(renderer, mappedInputManager, std::move(reopened), 1);
    second.render(std::move(lock));
    if (second.currentPage != reader.currentPage || second.pageOffsets != reader.pageOffsets) return false;

    // A page turn starts a new anchor; changing bars while the book is closed
    // restores the saved content offset rather than a now-obsolete page number.
    second.currentPage = std::min(second.currentPage + 2, second.totalPages - 1);
    second.render(std::move(lock));
    const auto turnedOffset = second.pageOffsets[second.currentPage];
    if (!second.saveProgress(second.currentPage)) return false;
    SETTINGS.topReaderStatusBar.hidden = true;
    SETTINGS.bottomReaderStatusBar.hidden = true;
    auto closedBook = std::make_unique<Txt>(path, ORBITINK_DATA_DIR);
    if (!closedBook->load()) return false;
    TxtReaderActivity third(renderer, mappedInputManager, std::move(closedBook), 1);
    third.render(std::move(lock));
    const auto contains = [](const TxtReaderActivity& activity, size_t offset) {
      return activity.pageOffsets[activity.currentPage] <= offset &&
             (activity.currentPage + 1 == activity.totalPages ||
              activity.pageOffsets[activity.currentPage + 1] > offset);
    };
    if (!contains(third, turnedOffset)) return false;
    SETTINGS.topReaderStatusBar.hidden = false;
    SETTINGS.bottomReaderStatusBar.hidden = false;
    second.render(std::move(lock));
    if (!contains(second, turnedOffset)) return false;

    // Preserve legacy page-only progress and tolerate an invalid modern offset.
    const auto progressPath = third.txt->getCachePath() + "/progress.bin";
    for (const size_t bytes : {2, 4, 6}) {
      const uint8_t record[6] = {2, 0, 255, 255, 255, 255};
      auto progress = Storage.open(progressPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC);
      if (!progress || progress.write(record, bytes) != bytes) return false;
      progress.close();
      third.loadProgress();
      if (third.currentPage != 2) return false;
    }
    const uint8_t invalidZero[6] = {2, 0, 0, 0, 0, 0};
    auto zeroProgress = Storage.open(progressPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC);
    if (!zeroProgress || zeroProgress.write(invalidZero, sizeof(invalidZero)) != sizeof(invalidZero)) return false;
    zeroProgress.close();
    third.loadProgress();
    if (third.currentPage != 2) return false;
    // Exiting during a font rebuild must not publish a made-up byte offset.
    const int pendingPage = third.currentPage;
    third.pageOffsets.clear();
    if (!third.saveProgress(pendingPage)) return false;
    auto progress = Storage.open(progressPath.c_str(), O_RDONLY);
    uint8_t pendingRecord[6]{};
    if (!progress || progress.size() != sizeof(pendingRecord) ||
        progress.read(pendingRecord, sizeof(pendingRecord)) != sizeof(pendingRecord))
      return false;
    progress.close();
    if (pendingRecord[0] != pendingPage || pendingRecord[1] != 0 || pendingRecord[2] != 255 ||
        pendingRecord[3] != 255 || pendingRecord[4] != 255 || pendingRecord[5] != 255)
      return false;
    return true;
  }
};

struct DictionaryPagingSmokeTest {
  static bool run(RenderLock& lock, const StatusBarFeatureSmokeTest::Capture& capture) {
    using B = MappedInputManager::Button;
    using C = CrossPointSettings;
    std::string definition;
    for (int i = 0; i < 60; ++i) definition += "Dictionary power button paging keeps this definition readable.\n";
    if (!Storage.writeFile(ORBITINK_DATA_DIR "/paging-dictionary.dict", definition.c_str()) ||
        !Storage.writeFile(ORBITINK_DATA_DIR "/paging-dictionary.ifo",
                           "StarDict's dict ifo file\nbookname=Paging\nsametypesequence=m\n"))
      return false;
    DictLocation location;
    location.folderPath = ORBITINK_DATA_DIR "/paging-dictionary";
    location.size = static_cast<uint32_t>(definition.size());
    location.found = true;
    const bool compressed = getenv("ORBITINK_SIMULATOR_SMOKE_DICTZIP") != nullptr;
    if (compressed) {
      location.folderPath = "/.dictionaries/Dictzip/dict";
      DictionaryRegistry registry;
      if (!registry.discover() || registry.indexOf(location.folderPath) < 0) return false;
    }
    SETTINGS.sideButtonUpShort = C::PREVIOUS_PAGE;
    SETTINGS.sideButtonDownShort = C::QUICK_LOCK;
    mappedInputManager.setReaderMode(false);
    bool valid = true;
    for (const bool modal : {false, true}) {
      auto dictionary =
          std::make_unique<DictionaryDefinitionActivity>(renderer, mappedInputManager, "Paging", location, true);
      if (modal) {
        dictionary->backgroundContext_ = &valid;
        dictionary->backgroundRender_ = [](void*) { renderer.clearScreen(); };
      }
      dictionary->wrapText();
      if (dictionary->definitionReadFailed_ || dictionary->totalPages < 3) return false;
      const std::string sourcePath = dictionary->definitionSource_.path();
      if (compressed && (sourcePath == location.folderPath + ".dict" || !Storage.exists(sourcePath.c_str())))
        return false;
      const auto checkPage = [&](const int expected) {
        if (dictionary->currentPage == expected && !dictionary->isWordSelectMode) return true;
        LOG_ERR("SMOKE", "Dictionary page expected=%d actual=%d word-select=%d", expected, dictionary->currentPage,
                dictionary->isWordSelectMode);
        return false;
      };
      const auto releasePower = [&] {
        mappedInputManager.simulatorInjectRelease(B::Power);
        // Model the non-reader Power-to-Confirm fallback as well as the page edge.
        mappedInputManager.injectRelease(B::Confirm);
        dictionary->loop();
        mappedInputManager.clearInjectedReleases();
        mappedInputManager.simulatorClearInputFrame();
      };
      SETTINGS.shortPwrBtn = C::PAGE_TURN;
      SETTINGS.longPwrBtn = C::SLEEP;
      dictionary->render(std::move(lock));
      capture(modal ? "dictionary-modal-page-1" : "dictionary-page-1");
      releasePower();
      if (!checkPage(1)) return false;
      dictionary->render(std::move(lock));
      capture(modal ? "dictionary-modal-page-2" : "dictionary-page-2");
      releasePower();
      if (!checkPage(2)) return false;
      SETTINGS.shortPwrBtn = C::PREVIOUS_PAGE;
      releasePower();
      if (!checkPage(1)) return false;
      releasePower();
      if (!checkPage(0)) return false;
      releasePower();
      if (!checkPage(0)) return false;
      SETTINGS.shortPwrBtn = C::PAGE_TURN;
      dictionary->currentPage = dictionary->totalPages - 1;
      dictionary->loadPage(dictionary->currentPage);
      releasePower();
      if (!checkPage(dictionary->totalPages - 1)) return false;
      // A long release must use the long assignment, not the short one.
      SETTINGS.longPwrBtn = C::PREVIOUS_PAGE;
      mappedInputManager.simulatorInjectPress(B::Power);
      delay(SETTINGS.getPowerButtonLongPressDuration() + 1);
      dictionary->loop();
      if (!checkPage(dictionary->totalPages - 1)) return false;
      releasePower();
      if (!checkPage(dictionary->totalPages - 2)) return false;
      // Existing side navigation and word-selection Confirm remain available.
      mappedInputManager.simulatorInjectRelease(B::PageBack);
      dictionary->loop();
      mappedInputManager.simulatorClearInputFrame();
      if (!checkPage(dictionary->totalPages - 3)) return false;
      mappedInputManager.simulatorInjectRelease(B::Confirm);
      dictionary->loop();
      mappedInputManager.simulatorClearInputFrame();
      valid &= dictionary->isWordSelectMode;
      if (compressed) {
        valid &= dictionary->definitionSource_.path() == sourcePath;
        dictionary.reset();
        valid &= !Storage.exists(sourcePath.c_str());
      }
    }
    return valid;
  }
};

struct ScreenCalibrationSmokeTest {
  // Screens draw in the renderer's logical viewport, which starts (x, y) into the
  // panel when the calibration exceeds the default. Physical bounds are checked in
  // panel coordinates: logical + (x, y), against the full panel size.
  struct PanelFrame {
    int x, y, width, height;
  };
  static PanelFrame panelFrame() {
    PanelFrame frame{renderer.getViewportX(), renderer.getViewportY(), 0, 0};
    renderer.setFullPanel(true);
    frame.width = renderer.getScreenWidth();
    frame.height = renderer.getScreenHeight();
    renderer.setFullPanel(false);
    return frame;
  }
  // True when any black panel pixel lies within `margin` of a panel edge.
  // allowRules: a separator row drawn solid across the whole viewport (Minimal's header
  // rule) may reach the viewport's side edges, as it does at the default calibration.
  static bool inkWithinPanelMargin(const int margin, const bool allowRules = false) {
    const int viewX = renderer.getViewportX(), viewWidth = renderer.getScreenWidth();
    renderer.setFullPanel(true);
    const int width = renderer.getScreenWidth(), height = renderer.getScreenHeight();
    bool found = false;
    for (int y = 0; y < height && !found; ++y) {
      bool rule = allowRules && y >= margin && y <= height - margin;
      for (int x = viewX; rule && x < viewX + viewWidth; ++x) rule = renderer.isPixelBlack(x, y);
      if (rule) continue;
      for (int x = 0; x < width; ++x)
        if (renderer.isPixelBlack(x, y) && (x < margin || x > width - margin || y < margin || y > height - margin)) {
          found = true;
          break;
        }
    }
    renderer.setFullPanel(false);
    return found;
  }
  static bool coverFixture(const std::string& path, const int width, const int height,
                           const bool pixelPattern = false) {
    const int stride = ((width + 31) / 32) * 4;
    BmpHeader header{};
    header.fileHeader.bfType = 0x4d42;
    header.fileHeader.bfSize = sizeof(header) + stride * height;
    header.fileHeader.bfOffBits = sizeof(header);
    header.infoHeader.biSize = 40;
    header.infoHeader.biWidth = width;
    header.infoHeader.biHeight = height;
    header.infoHeader.biPlanes = 1;
    header.infoHeader.biBitCount = 1;
    header.infoHeader.biSizeImage = stride * height;
    header.infoHeader.biClrUsed = 2;
    header.colors[1] = {255, 255, 255, 0};
    auto file = Storage.open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC);
    if (!file) return false;
    bool ok = file.write(reinterpret_cast<const uint8_t*>(&header), sizeof(header)) == sizeof(header);
    std::vector<uint8_t> row(stride, 0xff);
    std::fill_n(row.begin(), stride / 2, 0);
    for (int y = 0; y < height; ++y) {
      if (pixelPattern) {
        std::fill(row.begin(), row.end(), 0xff);
        for (int x = 0; x < width; ++x) {
          if (((x / 2 + (height - 1 - y) / 2) % 2) == 0) row[x / 8] &= ~(0x80 >> (x % 8));
        }
      }
      ok &= file.write(row.data(), row.size()) == row.size();
    }
    file.close();
    return ok;
  }
  static bool themeCoverFixture(const Epub& epub, const int width, const int height, const bool pixelPattern = false) {
    return coverFixture(epub.getAdaptiveThumbBmpPath(width, height), width, height, pixelPattern);
  }
  static bool coverPixels(const Rect& rect) {
    // Check every interior pixel: scaling an already dithered thumbnail merges
    // dots and must fail even when the artwork remains inside the safe area.
    if (rect.width <= 20 || rect.height <= 20) return false;
    for (int y = 10; y < rect.height - 10; ++y) {
      for (int x = 10; x < rect.width - 10; ++x) {
        const bool black = ((x / 2 + y / 2) % 2) == 0;
        if (renderer.isPixelBlack(rect.x + x, rect.y + y) != black) {
          LOG_ERR("SMOKE", "Theme thumbnail was rescaled at %d,%d (%dx%d)", x, y, rect.width, rect.height);
          return false;
        }
      }
    }
    return true;
  }
  static bool legacyIconPixels() {
    // Three columns stored right to left, with two bytes per nine-pixel column.
    constexpr uint8_t icon[] = {0x7f, 0x7f, 0xf7, 0xff, 0xfe, 0xff};
    for (int rotation = 0; rotation < 4; ++rotation) {
      renderer.setOrientation(static_cast<GfxRenderer::Orientation>(rotation));
      for (bool black : {true, false}) {
        renderer.clearScreen(black ? 0xff : 0);
        if (black) {
          renderer.drawIcon(icon, 13, 17, 3, 9);
        } else {
          renderer.drawIconInverted(icon, 13, 17, 3, 9);
        }
        for (int y = -1; y <= 9; ++y) {
          for (int x = -1; x <= 3; ++x) {
            const bool marked = (x == 2 && (y == 0 || y == 8)) || (x == 1 && y == 4) || (x == 0 && y == 7);
            if (renderer.isPixelBlack(13 + x, 17 + y) != (marked == black)) {
              LOG_ERR("SMOKE", "Legacy icon pixel mismatch: rotation=%d at %d,%d", rotation, x, y);
              return false;
            }
          }
        }
      }
    }
    return true;
  }
  // n° 9 (CAL-1): OrbitInk screens place their chrome for the default calibration. A wider
  // calibration gives them a smaller logical viewport (GfxRenderer::updateViewport()); on the
  // panel, no ink may then sit in the declared hidden border. Only rules that run solid across
  // the whole viewport (separators) may cross the side margins, as in safeAreaContract().
  static bool orbitInkViewport(RenderLock& lock, const StatusBarFeatureSmokeTest::Capture& capture) {
    const auto originalInsets = renderer.getCalibrationInsets();
    const auto originalOrientation = renderer.getOrientation();
    const auto originalTheme = smokeThemeValue;
    setSmokeTheme(smoke_theme::BOOKORBIT);
    UITheme::getInstance().reload();
    renderer.setOrientation(GfxRenderer::Portrait);
    bool valid = OrbitInkUi::chromeApplies();
    const ScreenInsets cases[] = {ScreenInsets{{{32, 32, 32, 32}}}, ScreenInsets{{{21, 7, 32, 13}}},
                                  ScreenInsets{{{20, 10, 20, 10}}}};  // D6: the A4 field report
    for (unsigned index = 0; index < std::size(cases); ++index) {
      renderer.setViewableInsets(cases[index]);
      const auto edges = cases[index].rotated(GfxRenderer::Portrait).edges;
      const auto check = [&](const char* screen, Activity& activity) {
        renderer.clearScreen();
        activity.onEnter();
        activity.render(std::move(lock));
        const auto panel = panelFrame();
        const int viewportWidth = renderer.getScreenWidth();
        renderer.setFullPanel(true);
        bool inside = true;
        for (int y = 0; y < panel.height && inside; ++y) {
          bool solid = true;
          for (int x = panel.x; x < panel.x + viewportWidth && solid; ++x) solid = renderer.isPixelBlack(x, y);
          for (int x = 0; x < panel.width; ++x) {
            const bool sideMargin = x < edges[3] || x >= panel.width - edges[1];
            const bool hidden = y < edges[0] || y >= panel.height - edges[2] || sideMargin;
            if (!hidden || !renderer.isPixelBlack(x, y)) continue;
            if (solid && sideMargin && y >= edges[0] && y < panel.height - edges[2]) continue;
            LOG_ERR("SMOKE", "OrbitInk ink in the hidden border screen=%s case=%u pixel=%d,%d", screen, index, x, y);
            inside = false;
            break;
          }
        }
        renderer.setFullPanel(false);
        capture(std::string("calibration-orbitink-") + screen + "-case-" + std::to_string(index));
        activity.onExit();
        valid &= inside;
      };
      {
        HomeActivity home(renderer, mappedInputManager);
        check("home", home);
        // D5: with a book open, every Essentials card (the sync line by its text) ends above
        // the page dots, and no card starts before the previous one ends.
        using OrbitInkTokens::r3;
        const auto grid = BookOrbitHomeLayout::grid(renderer, BookOrbitHomePages::Layout::Essentials, true);
        const int dotsTop = renderer.getScreenHeight() - BookOrbitHomeLayout::kNavBarHeight - r3(14);
        int above = 0;
        for (int slot = 0; slot < 6; ++slot) {
          const int* r = grid.editorialSlots[slot];
          if (r[3] <= 0) continue;
          const int top = r[1] + (slot == 5 ? r3(630) - r3(622) : 0);
          // The sync line's text: its baseline (655) and a descender's depth.
          const int bottom = slot == 5 ? r[1] + r3(660) - r3(622) : r[1] + r[3];
          if (bottom > dotsTop || (slot != 2 && top < above)) {
            LOG_ERR("SMOKE", "OrbitInk Home card under the page dots case=%u slot=%d top=%d bottom=%d dots=%d", index,
                    slot, top, bottom, dotsTop);
            valid = false;
          }
          if (slot != 1) above = std::max(above, bottom);
        }
        // The book-first Home (the default): the card, the other books, "Reading stats" and
        // the sync line follow in that order, with the most rows the screen lists. The sync line
        // sits on the navigation bar, at the left of the page dots.
        const auto focus = BookOrbitHomeLayout::grid(renderer, BookOrbitHomePages::Layout::Focus, true);
        const int* hero = focus.editorialSlots[0];
        const int* stats = focus.editorialSlots[1];
        const int* row = focus.editorialSlots[2];
        const int* sync = focus.editorialSlots[3];
        const int navTop = renderer.getScreenHeight() - BookOrbitHomeLayout::kNavBarHeight;
        const int dotsLeft = renderer.getScreenWidth() - OrbitInkTokens::kMargin - r3(40);
        const Rect cover = BookOrbitHomeLayout::focusCoverRect(Rect{hero[0], hero[1], hero[2], hero[3]});
        if (cover.y + cover.height > hero[1] + hero[3] || hero[1] + hero[3] > row[1] || row[1] + row[3] > stats[1] ||
            stats[1] + stats[3] > dotsTop ||
            (sync[3] > 0 &&
             (stats[1] + stats[3] > sync[1] || sync[1] + sync[3] > navTop || sync[0] + sync[2] > dotsLeft))) {
          LOG_ERR("SMOKE", "OrbitInk book-first Home overlaps case=%u hero=%d rows=%d..%d stats=%d sync=%d dots=%d",
                  index, hero[1] + hero[3], row[1], row[1] + row[3], stats[1], sync[1] + sync[3], dotsTop);
          valid = false;
        }
      }
      {
        LibraryActivity library(renderer, mappedInputManager);
        check("library", library);
        // D6: the cover grid keeps two rows (slightly shorter tiles) instead of dropping one.
        if (library.r3Layout && library.gridRows() < 2) {
          LOG_ERR("SMOKE", "OrbitInk Library grid lost a row case=%u rows=%d", index, library.gridRows());
          valid = false;
        }
      }
      {
        SettingsActivity settings(renderer, mappedInputManager);
        check("settings", settings);
        // D6: every root row, About (firmware and updates) included, stays reachable.
        if (settings.r3Layout && settings.r3RootRowsShown() != SettingsActivity::r3RootRowCount()) {
          LOG_ERR("SMOKE", "OrbitInk Settings rows hidden case=%u shown=%d", index, settings.r3RootRowsShown());
          valid = false;
        }
      }
      {
        FileBrowserActivity files(renderer, mappedInputManager, "/books");
        check("files", files);
      }
    }
    renderer.setViewableInsets(originalInsets);
    renderer.setOrientation(originalOrientation);
    setSmokeTheme(originalTheme);
    UITheme::getInstance().reload();
    LOG_INF("SMOKE", "OrbitInk screens inside a wide calibration: %s", valid ? "passed" : "failed");
    return valid;
  }
  static bool themeArtwork(const StatusBarFeatureSmokeTest::Capture& capture) {
    const auto originalInsets = renderer.getCalibrationInsets();
    const auto originalOrientation = renderer.getOrientation();
    const auto originalTheme = smokeThemeValue;
    const auto originalTracking = SETTINGS.trackReadingStats;
    bool valid = legacyIconPixels();
    const ScreenInsets cases[] = {ScreenInsets{}, ScreenInsets{{{32, 32, 32, 32}}}, ScreenInsets{{{32, 0, 32, 32}}},
                                  ScreenInsets{{{0, 32, 0, 0}}}};
    RecentBook book;
    book.path = "/books/calibration.epub";
    book.title = "A long book title that wraps onto two lines inside the calibrated screen";
    book.author = "An author with a long name";
    Epub epub(book.path, ORBITINK_DATA_DIR);
    Storage.mkdir(epub.getCachePath().c_str());
    if (!themeCoverFixture(epub, MinimalMetrics::homeCoverImageWidth, MinimalMetrics::homeCoverImageHeight) ||
        !themeCoverFixture(epub, DashboardMetrics::homeCoverImageWidth, DashboardMetrics::homeCoverImageHeight))
      return false;
    BookReadingStats stats{};
    stats.totalReadingSeconds = 123456789;
    stats.totalPagesTurned = 12345;
    stats.sessionCount = 42;
    GlobalReadingStats global{};
    global.totalReadingSeconds = 123456789;
    global.completedBooks = 12345;
    MinimalTheme minimal;
    DashboardTheme dashboard;
    // Home is checked with the Minimal theme (the Dashboard theme was removed);
    // the Dashboard sleep screen is still a sleep option and is checked with it.
    for (const auto theme : {smoke_theme::MINIMAL}) {
      setSmokeTheme(theme);
      UITheme::getInstance().reload();
      for (unsigned index = 0; index < 4; ++index) {
        renderer.setViewableInsets(cases[index]);
        for (unsigned rotation = 0; rotation < 4; ++rotation) {
          renderer.setOrientation(static_cast<GfxRenderer::Orientation>(rotation));
          const auto check = [&](const char* screen, const bool backgroundBlack, const bool hints) {
            const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, hints, false);
            int ink = 0;
            for (int y = 0; y < renderer.getScreenHeight(); ++y) {
              for (int x = 0; x < renderer.getScreenWidth(); ++x) {
                if (renderer.isPixelBlack(x, y) == backgroundBlack) continue;
                ++ink;
                if (x < safe.x || y < safe.y || x >= safe.x + safe.width || y >= safe.y + safe.height) {
                  LOG_ERR("SMOKE", "Theme calibration: %s theme=%d case=%u rotation=%u pixel=%d,%d", screen, theme,
                          index, rotation, x, y);
                  return false;
                }
              }
            }
            return ink > 100;
          };
          const auto homeCover = MinimalTheme::getHomeCoverRect(renderer);
          const auto sleepCover = MinimalTheme::getSleepCoverRect(renderer);
          const auto dashboardSleepCover = DashboardTheme::getSleepCoverRect(renderer);
          const auto statsCover = MinimalTheme::getSleepCoverRect(renderer, true);
          if (!themeCoverFixture(epub, homeCover.width, homeCover.height, true) ||
              !themeCoverFixture(epub, sleepCover.width, sleepCover.height, true) ||
              !themeCoverFixture(epub, dashboardSleepCover.width, dashboardSleepCover.height, true) ||
              !themeCoverFixture(epub, statsCover.width, statsCover.height, true))
            return false;
          for (const bool tracking : {false, true}) {
            SETTINGS.trackReadingStats = tracking;
            uint64_t missingCoverHash = 0;
            for (const int coverMode : {0, 1, 2}) {
              const bool empty = coverMode == 2;
              book.coverBmpPath = coverMode == 1 ? "/calibration-cover.bmp" : "";
              renderer.clearScreen();
              const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
              const auto& metrics = UITheme::getInstance().getMetrics();
              const int top = metrics.homeTopPadding + UITheme::getHeaderRect(renderer, 0).y - metrics.topPadding;
              bool rendered = false, stored = false, restored = false;
              GUI.drawRecentBookCover(
                  renderer, Rect{safe.x, top, safe.width, metrics.homeCoverTileHeight},
                  empty ? std::vector<RecentBook>{} : std::vector<RecentBook>{book}, 0, rendered, stored, restored,
                  [] { return false; }, &stats, 42.0f, &global, "A long chapter title that must stay above the footer");
              valid &= check(empty ? "empty-home" : "home", false, true);
              if (coverMode == 1) valid &= coverPixels(homeCover);
              uint64_t hash = 1469598103934665603ull;
              for (size_t i = 0; i < renderer.getBufferSize(); ++i)
                hash = (hash ^ renderer.getFrameBuffer()[i]) * 1099511628211ull;
              if (coverMode == 0) missingCoverHash = hash;
              if (coverMode == 1 && hash == missingCoverHash) {
                LOG_ERR("SMOKE", "Calibrated cover was replaced by its placeholder");
                valid = false;
              }
              if (coverMode == 1 && tracking && rotation == 0 && index == 2)
                capture("calibrated-home-" + std::to_string(theme));
            }
            book.coverBmpPath = "/calibration-cover.bmp";
            for (const bool inverted : {false, true}) {
              minimal.drawSleepScreen(renderer, book, &stats, 42.0f, inverted);
              valid &= check("minimal-sleep", !inverted, false);
              valid &= coverPixels(sleepCover);
              minimal.drawStatsSleepScreen(renderer, book, &stats, &global, 42.0f, inverted);
              valid &= check("minimal-stats-sleep", !inverted, false);
              valid &= coverPixels(statsCover);
              if (tracking && rotation == 0 && index == 2)
                capture("calibrated-sleep-" + std::to_string(theme) + (inverted ? "-inverted" : ""));
              dashboard.drawSleepScreen(renderer, book, &stats, &global, 42.0f, "Chapter title", inverted);
              valid &= check("dashboard-sleep", !inverted, false);
              valid &= coverPixels(dashboardSleepCover);
              if (tracking && rotation == 0 && index == 2)
                capture(std::string("calibrated-sleep-dashboard") + (inverted ? "-inverted" : ""));
              if (tracking && !inverted && index == 2 && rotation == 2) capture("calibrated-sleep-rotated-dashboard");
            }
          }
        }
      }
      // Home can remain alive while its drawer opens Settings. Restoring its
      // retained cover after a stats toggle must equal a completely fresh draw.
      renderer.setOrientation(GfxRenderer::Portrait);
      renderer.setViewableInsets(cases[2]);
      const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
      const auto& metrics = UITheme::getInstance().getMetrics();
      const int top = metrics.homeTopPadding + UITheme::getHeaderRect(renderer, 0).y - metrics.topPadding;
      const Rect content{safe.x, top, safe.width, metrics.homeCoverTileHeight};
      const auto cover = MinimalTheme::getHomeCoverRect(renderer);
      if (!themeCoverFixture(epub, cover.width, cover.height, true)) return false;
      std::vector<uint8_t> coverBuffer(renderer.getBufferSize());
      bool rendered = false, stored = false, restored = false;
      SETTINGS.trackReadingStats = false;
      renderer.clearScreen();
      GUI.drawRecentBookCover(
          renderer, content, {book}, 0, rendered, stored, restored,
          [&] {
            std::copy_n(renderer.getFrameBuffer(), coverBuffer.size(), coverBuffer.data());
            return true;
          },
          &stats, 42.0f, &global, "Chapter title");
      SETTINGS.trackReadingStats = true;
      std::copy(coverBuffer.begin(), coverBuffer.end(), renderer.getFrameBuffer());
      restored = true;
      GUI.drawRecentBookCover(
          renderer, content, {book}, 0, rendered, stored, restored, [] { return false; }, &stats, 42.0f, &global,
          "Chapter title");
      const std::vector<uint8_t> cached(renderer.getFrameBuffer(),
                                        renderer.getFrameBuffer() + renderer.getBufferSize());
      renderer.clearScreen();
      rendered = stored = restored = false;
      GUI.drawRecentBookCover(
          renderer, content, {book}, 0, rendered, stored, restored, [] { return false; }, &stats, 42.0f, &global,
          "Chapter title");
      if (!std::equal(cached.begin(), cached.end(), renderer.getFrameBuffer())) {
        LOG_ERR("SMOKE", "Stats toggle retained stale Home artwork for theme %d", theme);
        valid = false;
      }
    }
    setSmokeTheme(originalTheme);
    SETTINGS.trackReadingStats = originalTracking;
    UITheme::getInstance().reload();
    renderer.setViewableInsets(originalInsets);
    renderer.setOrientation(originalOrientation);
    return valid;
  }

  static bool thumbnailFits(const std::string& path, const Rect& cover) {
    FsFile file;
    if (!Storage.openFileForRead("SMOKE", path, file)) return false;
    Bitmap bitmap(file);
    const bool valid = bitmap.parseHeaders() == BmpReaderError::Ok &&
                       (bitmap.is1Bit() || (ORBITINK_UI_DENSITY_HIGH && bitmap.isGreyCover())) &&
                       bitmap.getWidth() <= cover.width && bitmap.getHeight() <= cover.height &&
                       (bitmap.getWidth() == cover.width || bitmap.getHeight() == cover.height);
    file.close();
    return valid;
  }

  static bool themeCoverGeneration(const StatusBarFeatureSmokeTest::Capture& capture) {
    RecentBook book;
    book.path = std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK");
    Epub epub(book.path, ORBITINK_DATA_DIR);
    if (!epub.load(true, true, Epub::XLocationLoadMode::Skip) || !epub.hasCoverImage()) return false;
    book.coverBmpPath = epub.getThumbBmpPath();
    HomeActivity home(renderer, mappedInputManager);
    home.recentBooks = {book};
    // Home with the Minimal theme; both sleep layouts that reuse its covers.
    {
      setSmokeTheme(smoke_theme::MINIMAL);
      UITheme::getInstance().reload();
      for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise}) {
        renderer.setOrientation(orientation);
        renderer.setViewableInsets(ScreenInsets{{{32, 0, 32, 32}}});
        const auto cover = MinimalTheme::getHomeCoverRect(renderer);
        const auto path = epub.getAdaptiveThumbBmpPath(cover.width, cover.height);
        Storage.remove(path.c_str());
        const auto& metrics = UITheme::getInstance().getMetrics();
        home.loadRecentCovers(metrics.homeCoverHeight);
        if (!thumbnailFits(path, cover)) return false;
        bool rendered = false, stored = false, restored = false;
        const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
        const int top = metrics.homeTopPadding + UITheme::getHeaderRect(renderer, 0).y - metrics.topPadding;
        renderer.clearScreen();
        GUI.drawRecentBookCover(renderer, Rect{safe.x, top, safe.width, metrics.homeCoverTileHeight}, {book}, 0,
                                rendered, stored, restored, [] { return false; });
        capture(std::string("minimal-generated-") + (orientation == GfxRenderer::Portrait ? "portrait" : "landscape"));
        // Sleep, Stats Sleep and the Dashboard sleep screen can reserve different amounts of space.
        const auto dashboardSleep = DashboardTheme::getSleepCoverRect(renderer);
        if (!SleepCoverAssets::prepareDashboardCoverForPath(book.path, renderer) ||
            SleepCoverAssets::cachedDashboardCoverPathFor(book.path, renderer).empty() ||
            !thumbnailFits(epub.getAdaptiveThumbBmpPath(dashboardSleep.width, dashboardSleep.height), dashboardSleep))
          return false;
        for (const bool statsSleep : {false, true}) {
          const auto sleep = MinimalTheme::getSleepCoverRect(renderer, statsSleep);
          if (!SleepCoverAssets::prepareMinimalCoverForPath(book.path, renderer, statsSleep) ||
              SleepCoverAssets::cachedMinimalCoverPathFor(book.path, renderer, statsSleep).empty() ||
              !thumbnailFits(epub.getAdaptiveThumbBmpPath(sleep.width, sleep.height), sleep))
            return false;
        }
      }
    }
    return true;
  }

  static bool dictionaryHints(RenderLock& lock, const StatusBarFeatureSmokeTest::Capture& capture) {
    const auto orientation = renderer.getOrientation();
    const auto insets = renderer.getCalibrationInsets();
    const auto theme = smokeThemeValue;
    bool valid = true;
    renderer.setViewableInsets(ScreenInsets{});
    for (const auto variant : {smoke_theme::CLASSIC, smoke_theme::LYRA, smoke_theme::MINIMAL, smoke_theme::BOOKORBIT}) {
      setSmokeTheme(variant);
      UITheme::getInstance().reload();
      for (unsigned rotation = 0; rotation < 4; ++rotation) {
        renderer.setOrientation(GfxRenderer::Portrait);
        const int x = variant == smoke_theme::CLASSIC ? (renderer.getScreenWidth() >= 528 ? 43 : 30)
                                                      : (renderer.getScreenWidth() >= 528 ? 70 : 63);
        const int y = renderer.getScreenHeight() - UITheme::getButtonHintsBottomInset(renderer) - 30;
        renderer.clearScreen();
        renderer.fillRect(x, y, 2, 2);
        renderer.setOrientation(static_cast<GfxRenderer::Orientation>(rotation));
        GUI.drawButtonHints(renderer, "", nullptr, nullptr, nullptr);
        valid &= renderer.getOrientation() == static_cast<GfxRenderer::Orientation>(rotation);
        renderer.setOrientation(GfxRenderer::Portrait);
        valid &= renderer.isPixelBlack(x, y);  // Above the inactive marker, inside the old full-size clear.
      }

      // Exercise both entry paths with a real selectable word and ink between the hints.
      for (const bool prepared : {false, true}) {
        auto page = std::make_unique<Page>();
        auto block = std::make_shared<TextBlock>(
            std::vector<std::string>{"Reader", "text"}, std::vector<int16_t>{0, 120},
            std::vector<EpdFontFamily::Style>{EpdFontFamily::REGULAR, EpdFontFamily::REGULAR}, std::vector<uint8_t>{},
            std::vector<uint16_t>{}, std::vector<uint16_t>{}, std::vector<uint8_t>{}, std::vector<bool>{false, true});
        for (int y = 40; y < renderer.getScreenHeight() - 20; y += 36)
          page->elements.push_back(std::make_unique<PageLine>(block, 20, y));
        const int sentinelY = renderer.getScreenHeight() - 30;
        page->elements.push_back(std::make_unique<PageHorizontalRule>(20, 1, 0, sentinelY));
        auto selection = std::make_unique<DictionaryWordSelectActivity>(renderer, mappedInputManager, std::move(page),
                                                                        0, 0, "", "", false, prepared);
        if (!selection->buildWorkingSet(false) || selection->navigator.isEmpty()) return false;
        if (prepared) selection->renderDefinitionBackground();
        selection->render(std::move(lock));
        valid &= renderer.isPixelBlack(5, sentinelY);
        capture("dictionary-selection-theme-" + std::to_string(variant) + (prepared ? "-prepared" : "-full"));
        selection->onExit();
      }

      // Returning from selection must restore old full-size labels from the book,
      // rather than letting an inactive marker erase an oversized white rectangle.
      const char* path = ORBITINK_DATA_DIR "/hints-dictionary";
      constexpr char definitionText[] = "Reader text remains visible around the hints.";
      if (!Storage.writeFile(ORBITINK_DATA_DIR "/hints-dictionary.dict", definitionText) ||
          !Storage.writeFile(ORBITINK_DATA_DIR "/hints-dictionary.ifo",
                             "StarDict's dict ifo file\nbookname=Hints\nsametypesequence=m\n"))
        return false;
      DictLocation location;
      location.folderPath = path;
      location.size = sizeof(definitionText) - 1;
      location.found = true;
      int redraws = 0;
      const auto background = [](void* context) {
        ++*static_cast<int*>(context);
        renderer.clearScreen();
        for (int y = 0; y < renderer.getScreenHeight(); y += 32)
          renderer.drawText(UI_10_FONT_ID, 4, y, "Reader text visible around dictionary hints");
      };
      auto definition = std::make_unique<DictionaryDefinitionActivity>(
          renderer, mappedInputManager, "Reader", location, false, "", false, "", LookupHistory::Status::NotFound,
          &redraws, background);
      definition->onEnter();
      definition->render(std::move(lock));
      const std::vector<uint8_t> initial(renderer.getFrameBuffer(),
                                         renderer.getFrameBuffer() + renderer.getBufferSize());
      if (!definition->enterWordSelectMode()) return false;
      definition->render(std::move(lock));
      definition->isWordSelectMode = false;
      definition->render(std::move(lock));
      valid &= redraws == 2 && std::equal(initial.begin(), initial.end(), renderer.getFrameBuffer());
      capture("dictionary-inactive-hints-theme-" + std::to_string(variant));
      definition->onExit();
    }
    setSmokeTheme(theme);
    UITheme::getInstance().reload();
    renderer.setViewableInsets(insets);
    renderer.setOrientation(orientation);
    return valid;
  }
  // Check actual ink, not just layout metadata, across the default/custom boundary.
  static bool safeAreaContract(RenderLock& lock, const StatusBarFeatureSmokeTest::Capture& capture) {
    const auto original = renderer.getCalibrationInsets();
    const auto orientation = renderer.getOrientation();
    const auto theme = smokeThemeValue;
    const ScreenInsets cases[] = {ScreenInsets{}, ScreenInsets{{{9, 3, 3, 3}}}, ScreenInsets{{{32, 32, 32, 32}}},
                                  ScreenInsets{{{21, 7, 32, 13}}}, ScreenInsets{{{16, 8, 16, 8}}}};
    std::string definition;
    for (int i = 0; i < 60; ++i) {
      definition +=
          "Calibration keeps long dictionary definitions readable inside the visible screen, "
          "including the final line on each page.\n";
    }
    const char* dictionaryPath = ORBITINK_DATA_DIR "/calibration-dictionary";
    if (!Storage.writeFile(ORBITINK_DATA_DIR "/calibration-dictionary.dict", definition.c_str()) ||
        !Storage.writeFile(ORBITINK_DATA_DIR "/calibration-dictionary.ifo",
                           "StarDict's dict ifo file\nbookname=Calibration\nsametypesequence=m\n"))
      return false;
    DictLocation dictionaryLocation;
    dictionaryLocation.folderPath = dictionaryPath;
    dictionaryLocation.size = static_cast<uint32_t>(definition.size());
    dictionaryLocation.found = true;
    std::vector<FootnoteEntry> entries(40);
    for (auto& entry : entries) std::strcpy(entry.number, "Calibration boundary row");
    bool valid = true;
    for (int variant = 0; variant < smoke_theme::COUNT; ++variant) {
      if (CrossPointSettings::isRetiredUiTheme(variant)) continue;
      setSmokeTheme(variant);
      UITheme::getInstance().reload();
      for (unsigned index = 0; index < std::size(cases); ++index) {
        renderer.setViewableInsets(cases[index]);
        for (unsigned rotation = 0; rotation < 4; ++rotation) {
          renderer.setOrientation(static_cast<GfxRenderer::Orientation>(rotation));
          // The case edges are physical: they hold on the whole panel. Screens draw in the
          // renderer's logical viewport, which starts at (vx, vy) of that panel when the
          // case exceeds the default calibration, so every bound below is checked in
          // panel coordinates.
          const auto edges = cases[index].rotated(rotation).edges;
          const int vx = renderer.getViewportX();
          const int vy = renderer.getViewportY();
          renderer.setFullPanel(true);
          const int panelW = renderer.getScreenWidth();
          const int panelH = renderer.getScreenHeight();
          renderer.setFullPanel(false);
          const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
          valid &= safe.x + vx >= edges[3] && safe.y + vy >= edges[0] &&
                   safe.x + vx + safe.width <= panelW - edges[1] && safe.y + vy + safe.height <= panelH - edges[2];
          const auto& metrics = UITheme::getInstance().getMetrics();
          const auto headerBand =
              UITheme::getHeaderRect(renderer, std::max(metrics.headerHeight, CompactHeader::height(metrics)));
          const auto solidRow = [&](int y, int left, int right) {
            for (int x = left; x < right; ++x) {
              if (!renderer.isPixelBlack(x, y)) return false;
            }
            return true;
          };
          const auto checkInkInHeader = [&](const char* screen, const Rect& screenHeaderBand, bool frontHints) {
            // Landscape button hints paint over the separator at one end. Its
            // entire uncovered span must still be solid to qualify as header bleed.
            const int reserve =
                frontHints && !mappedInputManager.hasTouchHardware() ? UITheme::getButtonHintsReserve(renderer) : 0;
            const int left = vx + (rotation == GfxRenderer::LandscapeClockwise ? reserve : 0);
            const int right =
                vx + renderer.getScreenWidth() - (rotation == GfxRenderer::LandscapeCounterClockwise ? reserve : 0);
            // Read the whole panel, hidden border included: ink drawn at negative or
            // oversized logical coordinates lands there.
            renderer.setFullPanel(true);
            bool inside = true;
            for (int y = 0; y < panelH && inside; ++y) {
              // Only solid header separators may cross the horizontal safe
              // margins. Text, controls and the remaining UI stay inset.
              if (y >= screenHeaderBand.y + vy && y < screenHeaderBand.y + vy + screenHeaderBand.height &&
                  solidRow(y, left, right))
                continue;
              for (int x = 0; x < panelW; ++x) {
                if (renderer.isPixelBlack(x, y) &&
                    (x < edges[3] || y < edges[0] || x >= panelW - edges[1] || y >= panelH - edges[2])) {
                  LOG_ERR("SMOKE", "Unsafe ink screen=%s theme=%d case=%u rotation=%u pixel=%d,%d", screen, variant,
                          index, rotation, x, y);
                  inside = false;
                  break;
                }
              }
            }
            renderer.setFullPanel(false);
            return inside;
          };
          const auto checkInk = [&](const char* screen) { return checkInkInHeader(screen, headerBand, false); };
          renderer.clearScreen();
          const auto titleHeader = UITheme::getHeaderRect(renderer, metrics.headerHeight);
          GUI.drawHeader(renderer, titleHeader, "Calibration header", nullptr, false, false);
          bool separatorSpansScreen = false;
          for (int y = titleHeader.y + titleHeader.height - 4; y < titleHeader.y + titleHeader.height; ++y) {
            separatorSpansScreen |= solidRow(y, 0, renderer.getScreenWidth());
          }
          // OrbitInk chrome headings have no rule (UIThemeTokens sets headerUnderline to 0).
          const bool hasSeparator =
              (metrics.headerUnderlineSize > 0 && !OrbitInkUi::chromeApplies()) || variant == smoke_theme::MINIMAL;
          valid &= (!hasSeparator || separatorSpansScreen) && checkInk("Header content");
          if (index == std::size(cases) - 1) {
            capture("header-a4-theme-" + std::to_string(variant) + "-rotation-" + std::to_string(rotation));
          }
          auto list = std::make_unique<EpubReaderFootnotesActivity>(renderer, mappedInputManager, entries);
          list->onEnter();
          list->render(std::move(lock));
          valid &= checkInkInHeader("Footnotes", TouchHeaderBackButton::headerRect(renderer, mappedInputManager, safe),
                                    true);
          const auto deviceSafe = list->app.device().safeRect();
          valid &= deviceSafe.x + vx == edges[3] && deviceSafe.y + vy == edges[0];
          list->onExit();
          renderer.clearScreen();
          const char* options[] = {"One", "Two", "Three", "Four", "Five", "Six", "Seven", "Eight"};
          GUI.drawOptionPopup(
              renderer, "Calibration options",
              OptionLabels(options, 8,
                           [](const void* context, size_t i) { return static_cast<const char* const*>(context)[i]; }),
              7, true);
          valid &= checkInk("Options");
          renderer.clearScreen();
          const auto header = TouchHeaderBackButton::headerRect(renderer, mappedInputManager, safe);
          const int menuTop = header.y + header.height;
          GUI.drawButtonMenu(
              renderer, Rect{safe.x, menuTop, safe.width, std::max(0, safe.y + safe.height - menuTop)}, 8, 7,
              [](int) { return "Menu action"; }, nullptr);
          valid &= checkInk("Home menu");
          bool labelsValid = true;
          GUI.drawButtonMenu(
              renderer, Rect{safe.x, menuTop, safe.width, GUI.getMenuRowHeight(renderer) + 4}, 8, -3,
              [&](int i) {
                labelsValid &= i >= 0 && i < 8;
                return "Menu action";
              },
              nullptr);
          valid &= labelsValid;
          // Exercise direct activity renderers that bypass the SDK's normal list layout.
          if ((variant == smoke_theme::CLASSIC || variant == smoke_theme::MINIMAL) && index >= 2) {
            auto ota = std::make_unique<OtaUpdateActivity>(renderer, mappedInputManager);
            ota->state = OtaUpdateActivity::WAITING_CONFIRMATION;
            ota->render(std::move(lock));
            valid &= checkInk("OTA confirmation");
            ota->state = OtaUpdateActivity::FINISHED;
            ota->render(std::move(lock));
            valid &= checkInk("OTA finished");
            auto download = std::make_unique<FontDownloadActivity>(renderer, mappedInputManager);
            download->state_ = FontDownloadActivity::DOWNLOADING;
            download->activeDownloadFamilyName_ = "Long font family name for download feedback";
            download->render(std::move(lock));
            valid &= checkInk("Font download");
            auto qr = std::make_unique<QrDisplayActivity>(renderer, mappedInputManager, std::string(100, 'A'));
            qr->render(std::move(lock));
            valid &= checkInk("QR display");
            auto settings = std::make_unique<SettingsActivity>(renderer, mappedInputManager, false, true);
            settings->onEnter();
            settings->selectedCategoryIndex = 3;
            settings->setCurrentSettingsForCategory();
            settings->render(std::move(lock));
            valid &= checkInk("Settings System footer");
            settings->onExit();
            for (const bool modal : {false, true}) {
              auto dictionary = std::make_unique<DictionaryDefinitionActivity>(renderer, mappedInputManager,
                                                                               "Calibration", dictionaryLocation);
              if (modal) {
                dictionary->backgroundContext_ = &valid;
                dictionary->backgroundRender_ = [](void*) { renderer.clearScreen(); };
              }
              dictionary->wrapText();
              valid &=
                  !dictionary->definitionReadFailed_ && !dictionary->layoutLines.empty() && dictionary->totalPages > 1;
              dictionary->render(std::move(lock));
              // The full-screen definition keeps its header below the inverted-portrait
              // hint gutter: its own header rect is the band its separator may span.
              const auto checkDictionary = [&](const char* screen) {
                return modal ? checkInk(screen) : checkInkInHeader(screen, dictionary->definitionHeaderRect(), false);
              };
              valid &= checkDictionary(modal ? "Dictionary modal" : "Dictionary fullscreen");
              valid &= dictionary->leftPadding >= safe.x &&
                       renderer.getScreenWidth() - dictionary->rightPadding <= safe.x + safe.width;
              dictionary->currentPage = dictionary->totalPages - 1;
              dictionary->loadPage(dictionary->currentPage);
              dictionary->render(std::move(lock));
              valid &= !dictionary->layoutLines.empty() &&
                       checkDictionary(modal ? "Dictionary modal last page" : "Dictionary fullscreen last page");
            }
            renderer.clearScreen();
            auto panel = std::make_unique<FrontlightPanelActivity>(renderer, mappedInputManager);
            panel->onEnter();
            panel->render(std::move(lock));
            valid &= checkInk("Frontlight panel");
            const auto handle = panel->simulatorHandleRect();
            valid &= handle.x >= safe.x && handle.right() <= safe.x + safe.width && handle.y >= safe.y &&
                     handle.bottom() <= safe.y + safe.height &&
                     panel->simulatorContentBottom <= panel->simulatorActionBarTop;
            panel->onExit();
          }
          if (rotation == 0) {
            capture("calibration-bounds-theme-" + std::to_string(variant) + "-case-" + std::to_string(index));
          }
        }
      }
    }
    renderer.setViewableInsets(original);
    renderer.setOrientation(orientation);
    setSmokeTheme(theme);
    UITheme::getInstance().reload();
    LOG_INF("SMOKE", "Calibration default/legacy/maximum/asymmetric/A4 UI matrix: %s", valid ? "passed" : "failed");
    return valid;
  }
  static bool geometry(RenderLock& lock, const StatusBarFeatureSmokeTest::Capture& capture) {
    const auto original = renderer.getCalibrationInsets();
    const auto orientation = renderer.getOrientation();
    const auto theme = smokeThemeValue;
    const auto topStatus = SETTINGS.topReaderStatusBar;
    SETTINGS.topReaderStatusBar = ReaderStatusBarConfig{};
    SETTINGS.topReaderStatusBar.progressBar = CrossPointSettings::BOOK_PROGRESS;
    renderer.setViewableInsets(ScreenInsets{{{32, 32, 32, 32}}});
    // Heap-owned fixture/activity are simulator-only; never add their large
    // activity state to a firmware task stack.
    std::vector<FootnoteEntry> entries(2);
    std::strcpy(entries[0].number, "1. Calibration first footnote");
    std::strcpy(entries[1].number, "2. Calibration second footnote");
    bool valid = true;
    // Only the OrbitInk screens: since the single theme (beta.3 n° 4) no firmware can show
    // the button screens on a touch panel (UITheme::hasBookOrbitHome() is constexpr true
    // on device; simulatorButtonScreens exists only in the simulator). Their 2 px
    // status/back-icon overlap on the Metalio (list n° 40) was in that configuration only.
    for (const auto variant : {smoke_theme::BOOKORBIT}) {
      setSmokeTheme(variant);
      UITheme::getInstance().reload();
      for (unsigned rotation = 0; rotation < 4; ++rotation) {
        renderer.setOrientation(static_cast<GfxRenderer::Orientation>(rotation));
        auto list = std::make_unique<EpubReaderFootnotesActivity>(renderer, mappedInputManager, entries);
        list->onEnter();
        list->render(std::move(lock));
        // The 32 px edges are physical. Screens draw in the logical viewport, which
        // starts (vx, vy) into the panel, so a 32 px panel edge sits at 32 - vx/vy there.
        const int vx = renderer.getViewportX();
        const int vy = renderer.getViewportY();
        renderer.setFullPanel(true);
        const int panelW = renderer.getScreenWidth();
        renderer.setFullPanel(false);
        const int edgeTop = 32 - vy;
        const int edgeBottom = renderer.getViewableInsets().rotated(rotation).edges[2];
        const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
        const auto header = TouchHeaderBackButton::headerRect(renderer, mappedInputManager, safe);
        const auto back = TouchHeaderBackButton::layout(header);
        const int statusY = UITheme::getTopStatusBarY(renderer);
        const auto& metrics = UITheme::getInstance().getMetrics();
        valid &= header.x + vx >= 32 && header.x + vx + header.width <= panelW - 32 && header.y + vy >= 32;
        const int displayY = std::max(edgeTop, header.y + UITheme::getTopStatusBarInset(renderer));
        const int iconTop = back.iconRect.y + (back.iconRect.height - TouchHeaderBackButton::ICON_SIZE) / 2 +
                            TouchHeaderBackButton::TITLE_VERTICAL_OFFSET;
        valid &= statusY + vy >= 32 &&
                 displayY + UITheme::getDisplayStatusBarTextHeight(renderer) + ReaderStatusBarConfig::TOP_TEXT_INSET <=
                     iconTop;
        // The visible back action stays inside the calibrated edge. Its touch target may
        // run to the edge of the viewport, as it does at the default calibration: a tap
        // on the hidden border lands on that edge (GfxRenderer::tapToLogical()).
        valid &= (back.touchRect.x == 0 || back.touchRect.x + vx >= 32) && back.touchRect.y + vy >= 32 &&
                 back.iconRect.x + vx >= 32 && back.iconRect.y + vy >= 32;
        valid &=
            ReaderUtils::getTopStatusBarReservedHeight(renderer) ==
            std::max(0, statusY + UITheme::getReaderStatusBarHeight(ReaderStatusBarPosition::Top, renderer) - edgeTop);
        const int rowHeight = uiListRowHeight(list->app.theme(), UiListRowType::SingleLine);
        const int expectedHitY = TouchHeaderBackButton::contentTop(renderer, mappedInputManager, safe.y) +
                                 metrics.verticalSpacing - std::max(0, list->app.device().minTouchSize - rowHeight) / 2;
        freeink::ui::Interaction hit;
        bool found = false;
        for (int y = header.y + header.height; y < renderer.getScreenHeight() - edgeBottom; ++y) {
          if (!list->app.hitPublished(renderer.getScreenWidth() / 2, y, 1, hit) || hit.value != 0) continue;
          found = true;
          // FreeInkUI snaps a hit rect within 12 px of the screen edge to that edge
          // (ensureMinTouchRect, EDGE_SNAP_PX); the row itself starts at the inset.
          const int rowX = safe.x + list->app.theme().listInset;
          valid &= hit.rect.x == (rowX < 12 ? 0 : rowX);
          valid &= hit.rect.y == expectedHitY;
          break;
        }
        valid &= found;
        LOG_INF("SMOKE",
                "Geometry theme=%d rotation=%u header=%d,%d,%d,%d status=%d+%d iconY=%d back=%d,%d first=%d,%d "
                "expected=%d,%d found=%d",
                static_cast<int>(variant), rotation, header.x, header.y, header.width, header.height, statusY,
                metrics.batteryBarHeight,
                back.iconRect.y + (back.iconRect.height - TouchHeaderBackButton::ICON_SIZE) / 2, back.touchRect.x,
                back.touchRect.y, hit.rect.x, hit.rect.y, safe.x + list->app.theme().listInset, expectedHitY, found);
        if (mappedInputManager.hasTouchHardware()) {
          const int x = back.touchRect.x + back.touchRect.width / 2;
          const int y = back.touchRect.y + back.touchRect.height / 2;
          mappedInputManager.simulatorInjectTouchDown(x, y);
          mappedInputManager.simulatorClearInputFrame();
          mappedInputManager.simulatorInjectTouchRelease(x, y);
          const bool tapped = TouchHeaderBackButton::wasTapped(mappedInputManager, header);
          LOG_INF("SMOKE", "Geometry tap=%d statusBottom=%d iconTop=%d reservation=%d", tapped,
                  displayY + UITheme::getDisplayStatusBarTextHeight(renderer) + ReaderStatusBarConfig::TOP_TEXT_INSET,
                  iconTop, ReaderUtils::getTopStatusBarReservedHeight(renderer));
          valid &= tapped;
          mappedInputManager.simulatorClearInputFrame();
        }
        capture("calibration-max32-theme-" + std::to_string(static_cast<int>(variant)) + "-rotation-" +
                std::to_string(rotation));
        renderer.clearScreen();
        ReaderStatusBarContent progress;
        progress.bookProgress = 50;
        progress.showProgress = true;
        GUI.drawReaderStatusBar(renderer, ReaderStatusBarPosition::Top, progress);
        valid &= renderer.isPixelBlack(renderer.getScreenWidth() / 4, statusY);
        valid &= !renderer.isPixelBlack(renderer.getScreenWidth() / 4, edgeTop - 1);
        capture("calibration-reader-progress-theme-" + std::to_string(static_cast<int>(variant)) + "-rotation-" +
                std::to_string(rotation));
        if (rotation == 0) {
          renderer.setViewableInsets(ScreenInsets{});
          list->render(std::move(lock));
          const auto restored = list->app.device().safeRect();
          valid &= restored.x == ScreenInsets{}.edges[3] && restored.y == ScreenInsets{}.edges[0];
          capture("calibration-suspended-menu-reset-theme-" + std::to_string(static_cast<int>(variant)));
          renderer.setViewableInsets(ScreenInsets{{{32, 32, 32, 32}}});
        }
        list->onExit();
      }
    }
    renderer.setViewableInsets(original);
    renderer.setOrientation(orientation);
    setSmokeTheme(theme);
    SETTINGS.topReaderStatusBar = topStatus;
    UITheme::getInstance().reload();
    LOG_INF("SMOKE", "Calibration max32 headers/back targets/list geometry: %s", valid ? "passed" : "failed");
    return valid;
  }
  // Every screen must draw the clock/battery bar on the reader's calibrated row, whichever header rect it passes.
  static bool calibrationEditor(RenderLock& lock, const StatusBarFeatureSmokeTest::Capture& capture) {
    const auto saved = renderer.getCalibrationInsets();
    auto editor = makeUniqueNoThrow<ScreenCalibrationActivity>(renderer, mappedInputManager);
    if (!editor) return false;
    editor->onEnter();
    bool valid = true;
    const auto device = editor->uiTarget.deviceContext();
    for (int height : {768, 800, 960}) {
      auto sized = device;
      sized.height = height;
      sized.safeArea = freeink::ui::Insets{48, 48, 48, 48};
      editor->app.setDevice(sized);
      editor->selected = 4;
      editor->draft = ScreenInsets{{{16, 8, 16, 8}}};
      editor->render(std::move(lock));
      std::array<freeink::ui::Rect, 21> hits{};
      std::array<bool, 21> seen{};
      for (int y = 0; y < height; y += 2)
        for (int x = 0; x < renderer.getScreenWidth(); x += 2) {
          freeink::ui::Interaction hit;
          if (!editor->simulatorHit(x, y, hit)) continue;
          if (hit.value < 0 || hit.value >= 21) {
            valid = false;
            continue;
          }
          seen[hit.value] = true;
          hits[hit.value] = hit.rect;
        }
      for (int i = 0; i < 21; ++i) {
        valid &= seen[i] && hits[i].y >= 48 && hits[i].bottom() <= height - 48;
        if (mappedInputManager.hasTouch()) valid &= hits[i].height >= 48;
      }
      for (int row = 0; row < 5; ++row) {
        valid &= hits[9 + row].bottom() + 10 <= hits[10 + row].y;
        freeink::ui::Interaction hit;
        valid &= !editor->simulatorHit(hits[9 + row].x + 4, hits[9 + row].bottom() + 4, hit);
      }
      valid &= renderer.getCalibrationInsets() == saved;
    }
    auto restored = device;
    restored.safeArea = freeink::ui::Insets{48, 48, 48, 48};
    editor->app.setDevice(restored);
    for (int selected : {0, 4, 5}) {
      editor->selected = selected;
      editor->editing = true;
      editor->draft.cornerInsets = {{64, 64}};
      editor->render(std::move(lock));
      valid &= renderer.getCalibrationInsets() == saved;
      capture("calibration-redesign-row-" + std::to_string(selected));
    }
    editor->onExit();
    LOG_INF("SMOKE", "Calibration responsive controls, row gaps and draft preview isolation: %s",
            valid ? "passed" : "failed");
    return valid;
  }
  static bool cornerClearance(const StatusBarFeatureSmokeTest::Capture& capture) {
    const auto original = renderer.getCalibrationInsets();
    const auto orientation = renderer.getOrientation();
    bool valid = true;
    ReaderStatusBarConfig config;
    config.slots[ReaderStatusBarConfig::LEFT_FIRST] = ReaderStatusBarItem::Clock;
    config.slots[ReaderStatusBarConfig::RIGHT_FIRST] = ReaderStatusBarItem::Battery;
    ReaderStatusBarContent content;
    content.previewClock = "12:34";
    content.batteryPercentage = 75;
    ScreenInsets insets{{{16, 8, 16, 8}}};
    for (unsigned rotation = 0; rotation < 4; ++rotation) {
      renderer.setOrientation(static_cast<GfxRenderer::Orientation>(rotation));
      for (const auto position : {ReaderStatusBarPosition::Top, ReaderStatusBarPosition::Bottom}) {
        std::array<int, 4> before{};
        for (const bool custom : {false, true}) {
          insets.cornerInsets = custom ? std::array<uint8_t, 2>{{80, 56}} : std::array<uint8_t, 2>{{24, 40}};
          renderer.setViewableInsets(insets);
          renderer.clearScreen();
          GUI.drawReaderStatusBar(renderer, position, content, &config);
          std::array<int, 4> bounds{{renderer.getScreenWidth(), renderer.getScreenHeight(), -1, -1}};
          for (int y = 0; y < renderer.getScreenHeight(); ++y)
            for (int x = 0; x < renderer.getScreenWidth(); ++x)
              if (renderer.isPixelBlack(x, y)) {
                bounds[0] = std::min(bounds[0], x);
                bounds[1] = std::min(bounds[1], y);
                bounds[2] = std::max(bounds[2], x);
                bounds[3] = std::max(bounds[3], y);
              }
          if (!custom)
            before = bounds;
          else
            valid &= bounds[0] > before[0] && bounds[2] < before[2] && bounds[1] == before[1] && bounds[3] == before[3];
          capture(std::string("calibration-corners-") +
                  (position == ReaderStatusBarPosition::Top ? "top-" : "bottom-") + (custom ? "custom-" : "default-") +
                  std::to_string(rotation));
        }
      }
    }
    renderer.setViewableInsets(original);
    renderer.setOrientation(orientation);
    LOG_INF("SMOKE", "Corner clearance moves bar items horizontally only: %s", valid ? "passed" : "failed");
    return valid;
  }
  static bool statusBarOrigin(RenderLock& lock) {
    const auto original = renderer.getCalibrationInsets();
    const auto orientation = renderer.getOrientation();
    const auto theme = smokeThemeValue;
    bool valid = true;
    for (const auto& insets :
         {ScreenInsets{}, ScreenInsets{{{0, 0, 0, 0}}}, ScreenInsets{{{15, 6, 3, 3}}}, ScreenInsets{{{4, 3, 3, 3}}},
          HalScreenCalibration::defaults(), ScreenInsets{{{32, 32, 32, 32}}}}) {
      renderer.setViewableInsets(insets);
      for (const auto variant :
           {smoke_theme::CLASSIC, smoke_theme::LYRA, smoke_theme::MINIMAL, smoke_theme::BOOKORBIT}) {
        setSmokeTheme(variant);
        UITheme::getInstance().reload();
        for (const auto rotation :
             {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise, GfxRenderer::PortraitInverted}) {
          renderer.setOrientation(rotation);
          // The OrbitInk chrome draws one fixed status band on every screen (inside the
          // renderer's viewport) instead of the reader's calibrated row: every screen must
          // report that same band, taken from the first screen checked.
          const bool chrome = OrbitInkUi::chromeApplies();
          int expected = chrome ? -1 : UITheme::getTopStatusBarY(renderer);
          const auto check = [&](const char* screen, Activity& activity) {
            renderer.setOrientation(rotation);  // activity exits restore the saved orientation
            BaseTheme::takeLastDisplayStatusBarOriginY();
            activity.onEnter();
            activity.render(std::move(lock));
            const int actual = BaseTheme::takeLastDisplayStatusBarOriginY();
            activity.onExit();
            if (chrome && expected < 0 && actual >= 0) expected = actual;
            LOG_INF("SMOKE", "Status bar origin screen=%s theme=%d rotation=%d top=%d actual=%d expected=%d", screen,
                    static_cast<int>(variant), static_cast<int>(rotation), insets.edges[0], actual, expected);
            if (actual != expected) {
              LOG_ERR("SMOKE", "Status bar origin mismatch on %s: %d, reader row is %d", screen, actual, expected);
              valid = false;
            }
          };
          HomeActivity home(renderer, mappedInputManager);
          check("Home", home);
          SettingsActivity settings(renderer, mappedInputManager);
          check("Settings", settings);
          FileBrowserActivity files(renderer, mappedInputManager, "/books");
          check("FileBrowser", files);
          AlertActivity alert(renderer, mappedInputManager);
          check("Alert", alert);
          OptionSelectionActivity options(renderer, mappedInputManager, "Options", StrId::STR_SCREEN_CALIBRATION,
                                          {"A", "B"}, 0);
          check("OptionSelection", options);
          // The OrbitInk chrome (touch only) has no header status row of its own.
          if (rotation == GfxRenderer::PortraitInverted && !chrome) {
            // Headers pushed below the top hint gutter keep the bar on their own row.
            renderer.setOrientation(rotation);
            const Rect header = TouchHeaderBackButton::headerRect(
                renderer, mappedInputManager, UITheme::getInstance().getScreenSafeArea(renderer, true, false));
            BaseTheme::takeLastDisplayStatusBarOriginY();
            GUI.drawHeader(renderer, header, "");
            const int actual = BaseTheme::takeLastDisplayStatusBarOriginY();
            const int gutterExpected = header.y + expected - UITheme::getHeaderRect(renderer, 0).y;
            // Button devices: a top hint gutter pushes the header down and the bar keeps
            // to the header's own row. Touch devices have no gutter: the bar sits exactly
            // its inset above the header (measured 16/12: header 16, bar 10 at the A4
            // default, the same inside the viewport at 32 px).
            const int inset = UITheme::getTopStatusBarInset(renderer);
            const bool rowOk = mappedInputManager.hasTouchHardware() ? inset < 0 || actual == header.y - inset
                                                                     : inset < 0 || actual >= header.y;
            if (actual != gutterExpected || !rowOk) {
              LOG_ERR("SMOKE", "Status bar origin below hint gutter: %d, expected %d (header %d)", actual,
                      gutterExpected, header.y);
              valid = false;
            }
          }
        }
      }
    }
    renderer.setViewableInsets(original);
    renderer.setOrientation(orientation);
    setSmokeTheme(theme);
    UITheme::getInstance().reload();
    LOG_INF("SMOKE", "Calibration status bar origin consistency: %s", valid ? "passed" : "failed");
    return valid;
  }
  static bool keyboardAndHints(RenderLock& lock, const StatusBarFeatureSmokeTest::Capture& capture) {
    const auto original = renderer.getCalibrationInsets();
    const auto orientation = renderer.getOrientation();
    const auto theme = smokeThemeValue;
    bool valid = true;
    for (const auto variant : {smoke_theme::CLASSIC, smoke_theme::LYRA, smoke_theme::MINIMAL, smoke_theme::BOOKORBIT}) {
      setSmokeTheme(variant);
      UITheme::getInstance().reload();
      for (const bool custom : {false, true}) {
        renderer.setViewableInsets(custom ? ScreenInsets{{{32, 32, 32, 32}}} : ScreenInsets{});
        const int reserve = UITheme::getButtonHintsReserve(renderer);
        valid &= reserve == (mappedInputManager.hasTouchHardware() ? 0 : custom ? 72 : 43);
        for (unsigned rotation = 0; rotation < 4; ++rotation) {
          renderer.setOrientation(static_cast<GfxRenderer::Orientation>(rotation));
          renderer.clearScreen();
          GUI.drawButtonHints(renderer, "Back", "OK", "Up", "Down", true);
          GUI.drawSideButtonHints(renderer, ">", "<");
          if (custom) {
            const int width = renderer.getScreenWidth(), height = renderer.getScreenHeight();
            // Outline endpoints use renderer's inclusive rectangle convention.
            // Every glyph and outline must be within these physical boundaries.
            if (inkWithinPanelMargin(32)) valid = false;
            const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
            if (!mappedInputManager.hasTouchHardware()) {
              if (rotation == 0) valid &= safe.y + safe.height == height - reserve;
              if (rotation == 1) valid &= safe.x == reserve;
              if (rotation == 2) valid &= safe.y == reserve;
              if (rotation == 3) valid &= safe.x + safe.width == width - reserve;
            }
          }
          capture("calibration-hints-theme-" + std::to_string(static_cast<int>(variant)) +
                  (custom ? "-max32-rotation-" : "-default-rotation-") + std::to_string(rotation));
        }
      }
    }
    setSmokeTheme(theme);
    UITheme::getInstance().reload();
    renderer.setOrientation(GfxRenderer::Portrait);
    renderer.setViewableInsets(ScreenInsets{{{32, 32, 32, 32}}});
    {
      auto download = makeUniqueNoThrow<FontDownloadActivity>(renderer, mappedInputManager);
      if (!download) return false;
      download->manifestFamilies_ = makeUniqueNoThrow<FontDownloadActivity::ManifestFamily[]>(1);
      if (!download->manifestFamilies_) return false;
      download->manifestFamilyCount_ = 1;
      download->manifestFamilies_[0].name = "Installed font";
      download->manifestFamilies_[0].installed = true;
      download->state_ = FontDownloadActivity::FAMILY_LIST;
      applySharedUiTheme(download->app_, download->uiTarget_);
      download->app_.setScreen(&FontDownloadActivity::listScreen, download.get());
      valid &= download->rebuildListItems();
      if (download->listItemCount_ != 1) return false;
      valid &= !(download->listItems_[0].state & freeink::ui::StateDisabled);
      download->render(std::move(lock));
      capture("upstream-installed-font-selection");
    }
    auto keyboard =
        std::make_unique<KeyboardEntryActivity>(renderer, mappedInputManager, "Password", "", 64, InputType::Password);
    keyboard->onEnter();
    keyboard->text = "café";
    keyboard->cursorPos = keyboard->text.size();
    keyboard->passwordVisible = false;
    keyboard->cursorMode = false;
    valid &= keyboard->displayTextForCurrentState() == "***é";
    keyboard->render(std::move(lock));
    capture("upstream-password-utf8");
    keyboard->text.clear();
    keyboard->cursorPos = 0;
    keyboard->render(std::move(lock));
    const auto keys = keyboard->keyboardRect();
    const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
    const auto panel = panelFrame();
    valid &=
        keys.x + panel.x >= 32 && keys.right() + panel.x <= panel.width - 32 && keys.bottom() <= safe.y + safe.height;
    valid &= keyboard->textFieldMargin() + panel.x >= 32;
    const auto& metrics = UITheme::getInstance().getMetrics();
    const int fieldBottom = TouchHeaderBackButton::contentTop(renderer, mappedInputManager) +
                            metrics.verticalSpacing * 5 + metrics.keyboardVerticalOffset + keyboard->inputLineHeight;
    const int viewportWidth = renderer.getScreenWidth();
    renderer.setFullPanel(true);
    for (int y = fieldBottom + panel.y; y < keys.y + panel.y; ++y) {
      int hidden = 0, black = 0;
      for (int x = 0; x < panel.width; ++x) {
        if (!renderer.isPixelBlack(x, y)) continue;
        ++black;
        if (x < 32 || x > panel.width - 32) ++hidden;
      }
      // The keyboard panel's top rule may run solid across the whole viewport.
      valid &= hidden == 0 || black == viewportWidth;
    }
    renderer.setFullPanel(false);
    bool firstLetter = false, lastLetter = false, mode = false, ok = false;
    for (unsigned i = 0; i < keyboard->interactions.publishedCount(); ++i) {
      const auto& hit = keyboard->interactions.publishedData()[i];
      valid &= hit.rect.x + panel.x >= 32 && hit.rect.right() + panel.x <= panel.width - 32;
      // A bottom-row target may snap to the screen edge when the safe area ends within
      // FreeInkUI's 12 px edge snap (ensureMinTouchRect): a tap below lands there.
      const int safeBottom = safe.y + safe.height;
      valid &= hit.rect.bottom() <= safeBottom ||
               (hit.rect.bottom() == renderer.getScreenHeight() && renderer.getScreenHeight() - safeBottom < 12);
      const int16_t value = hit.value;
      firstLetter |= value == 'q';
      lastLetter |= value == 'p';
      mode |= value == freeink::ui::QWERTY_KEY_MODE;
      ok |= value == freeink::ui::QWERTY_KEY_ENTER;
      if (mappedInputManager.hasTouchHardware() && (value == 'q' || value == 'p')) {
        mappedInputManager.simulatorInjectTouchDown(hit.rect.x + hit.rect.width / 2, hit.rect.y + hit.rect.height / 2);
        keyboard->loop();
        mappedInputManager.simulatorClearInputFrame();
        mappedInputManager.simulatorInjectTouchRelease(hit.rect.x + hit.rect.width / 2,
                                                       hit.rect.y + hit.rect.height / 2);
        keyboard->loop();
        mappedInputManager.simulatorClearInputFrame();
      }
    }
    valid &= firstLetter && lastLetter && mode && ok;
    if (mappedInputManager.hasTouchHardware())
      valid &= keyboard->text.find('q') != std::string::npos && keyboard->text.find('p') != std::string::npos;
    capture("calibration-password-keyboard-max32");
    keyboard->onExit();
    auto fonts = std::make_unique<FontSelectionActivity>(renderer, mappedInputManager, nullptr);
    fonts->updateLayoutMetrics();
    // Panel coordinates: the canvas itself moves with insets over the model's own.
    const int customTop = fonts->afterHeader + panelFrame().y;
    const int customHeight = fonts->usableHeight;
    renderer.setViewableInsets(ScreenInsets{});
    fonts->updateLayoutMetrics();
    valid &= fonts->afterHeader + panelFrame().y < customTop && fonts->usableHeight > customHeight;
    renderer.setViewableInsets(original);
    renderer.setOrientation(orientation);
    LOG_INF("SMOKE", "Calibration front/side hints, keyboard edge keys, font picker resume: %s",
            valid ? "passed" : "failed");
    return valid;
  }
  // Detailed trace smoke: the centre of a published keyboard key, and the text typed so far.
  static bool keyboardKeyCenter(const KeyboardEntryActivity& keyboard, const int16_t value, int& x, int& y) {
    for (unsigned i = 0; i < keyboard.interactions.publishedCount(); ++i) {
      const auto& hit = keyboard.interactions.publishedData()[i];
      if (hit.value != value) continue;
      x = hit.rect.x + hit.rect.width / 2;
      y = hit.rect.y + hit.rect.height / 2;
      return true;
    }
    return false;
  }
  static const std::string& keyboardText(const KeyboardEntryActivity& keyboard) { return keyboard.text; }

  static bool timePickerHit(const FrontlightTimePickerActivity& picker, const int16_t value,
                            freeink::ui::Interaction& hit, const int margin = 32) {
    bool found = false;
    const auto panel = panelFrame();
    for (unsigned i = 0; i < picker.keyboardInteractions.publishedCount(); ++i) {
      const auto& key = picker.keyboardInteractions.publishedData()[i];
      if (key.rect.x + panel.x < margin || key.rect.y + panel.y < margin ||
          key.rect.right() + panel.x > panel.width - margin || key.rect.bottom() + panel.y > panel.height - margin)
        return false;
      if (key.value == value) {
        hit = key;
        found = true;
      }
    }
    // Include the fixed time fields and backspace artwork, which do not all
    // publish active touch targets until a numeric entry is pending.
    if (inkWithinPanelMargin(margin, true)) return false;
    return found;
  }
  // Midnight: "12 AM" in 12-hour mode, "00" in 24-hour mode.
  static bool timePickerHourIsTwelve(const FrontlightTimePickerActivity& picker) { return picker.hour == 0; }
  static unsigned timePickerHour(const FrontlightTimePickerActivity& picker) { return picker.hour; }
  static bool timePickerShowsPeriod(const FrontlightTimePickerActivity& picker) {
    return !picker.use24h || picker.fieldCount() != 2;
  }
  static bool txt(RenderLock& lock) {
    const char* path = "/books/calibration.txt";
    auto file = Storage.open(path, O_WRONLY | O_CREAT | O_TRUNC);
    if (!file) return false;
    constexpr char line[] = "Screen calibration keeps this paragraph visible and preserves its reading position.\n";
    for (int i = 0; i < 600; ++i)
      if (file.write(reinterpret_cast<const uint8_t*>(line), sizeof(line) - 1) != sizeof(line) - 1) return false;
    file.close();
    auto book = std::make_unique<Txt>(path, ORBITINK_DATA_DIR);
    if (!book->load()) return false;
    book->setupCacheDir();
    TxtReaderActivity reader(renderer, mappedInputManager, std::move(book), 1);
    reader.render(std::move(lock));
    if (reader.totalPages < 3) return false;
    reader.currentPage = 2;
    const auto offset = reader.pageOffsets[reader.currentPage];
    const auto original = renderer.getCalibrationInsets();
    auto changed = original;
    changed.adjust(1, 1);
    changed.adjust(3, 1);
    const int width = reader.viewportWidth;
    renderer.setViewableInsets(changed);
    reader.render(std::move(lock));
    if (reader.cachedViewableInsets != changed || reader.viewportWidth != width - 2) return false;
    // The left margin as placed on the panel: the viewport origin moves with it.
    const int left = reader.cachedOrientedMarginLeft + renderer.getViewportX();
    changed.adjust(3, 1);
    changed.adjust(1, -1);
    renderer.setViewableInsets(changed);
    reader.render(std::move(lock));
    if (reader.viewportWidth != width - 2 || reader.cachedOrientedMarginLeft + renderer.getViewportX() != left + 1 ||
        reader.pageOffsets[reader.currentPage] > offset ||
        (reader.currentPage + 1 < reader.totalPages && reader.pageOffsets[reader.currentPage + 1] <= offset))
      return false;
    renderer.setViewableInsets(original);
    return true;
  }
  static std::optional<uint32_t> epubOffset;
  static int epubWidth;
  static bool epubReady(const EpubReaderActivity& reader) {
    return reader.section && !reader.section->isBuilding() && !reader.pendingRelayoutReposition;
  }
  static bool reflowEpub(EpubReaderActivity& reader) {
    {
      RenderLock lock;
      reader.section->currentPage = std::min(1, reader.section->pageCount - 1);
      epubOffset = reader.section->getVisibleTextOffsetForPage(reader.section->currentPage);
      epubWidth = reader.buildViewportWidth;
      auto changed = renderer.getCalibrationInsets();
      changed.adjust(1, 1);
      changed.adjust(3, 1);
      renderer.setViewableInsets(changed);
    }
    reader.endGlobalSettingsEdit();
    RenderLock lock;
    return !reader.section && reader.cachedVisibleTextOffset == epubOffset;
  }
  static bool reflowedEpub(const EpubReaderActivity& reader) {
    const int page = reader.section->currentPage;
    const auto start = reader.section->getVisibleTextOffsetForPage(page);
    const auto next =
        page + 1 < reader.section->pageCount ? reader.section->getVisibleTextOffsetForPage(page + 1) : std::nullopt;
    return reader.buildViewportWidth == epubWidth - 2 && epubOffset && start && *start <= *epubOffset &&
           (!next || *next > *epubOffset);
  }
};
std::optional<uint32_t> ScreenCalibrationSmokeTest::epubOffset;
int ScreenCalibrationSmokeTest::epubWidth = 0;

struct ReaderMenuOrientationSmokeTest {
  template <typename Reader>
  static bool resetCounter(Reader& reader, const std::string& cache) {
    if (!Storage.ensureDirectoryExists(cache.c_str())) return false;
    reader.stats = BookReadingStats::load(cache);
    reader.stats.totalReadingSeconds = 3600;
    if (!reader.stats.save(cache) || !BookReadingStats::remove(cache)) return false;
    const auto reset = BookReadingStats::load(cache);
    if (reset.counterId.bytes == StatsCounterId{}.bytes) return false;
    reader.resetCurrentBookStatsAfterDelete();
    if (reader.stats.totalReadingSeconds != 0 || reader.stats.counterId.bytes != reset.counterId.bytes) return false;
    reader.stats.totalReadingSeconds = 60;
    if (!reader.stats.save(cache)) return false;
    const auto saved = BookReadingStats::load(cache);
    return saved.totalReadingSeconds == 60 && saved.counterId.bytes == reset.counterId.bytes;
  }
  static bool resetCounters() {
    auto epub = std::make_unique<Epub>("/books/counter.epub", ORBITINK_DATA_DIR);
    const auto epubCache = epub->getCachePath();
    EpubReaderActivity epubReader(renderer, mappedInputManager, std::move(epub),
                                  EpubReaderActivity::BookReaderSettingsData{}, 1);
    return resetCounter(epubReader, epubCache);
  }
  template <typename Reader>
  static OptionPopup& popup(Reader& reader) {
    return reader.quickActionsPopup;
  }
};

namespace {
// What SETTINGS.loadFromFile() left at boot, before any smoke step changes it.
uint8_t bootUpdateChannel = 0;
bool bootHadSettingsFile = true;
// What's New has one action, OK: English and French are built in, so there is nothing to download.
constexpr int kReleaseNotesDismissAction = 0;

enum class SmokeStep : uint8_t {
  Start,
  HomeReaderReader,
  HomeReaderNested,
  HomeReaderConfirmation,
  HomeReaderTrigger,
  HomeReaderUnwound,
  HomeReaderReturnedHome,
  HomeReaderNonReaderParent,
  HomeReaderNonReaderNested,
  HomeReaderNonReaderHome,
  BackHomeReader,
  BackHomeNested,
  BackHomeReturnedReader,
  BackHomeReturnedHome,
  NavigationLongReader,
  NavigationLongHeld,
  NavigationLongReleased,
  NavigationPicker,
  Home,
  FileBrowser,
  FileBrowserSettings,
  Library,
  StatsUploadEntry,
  SyncServerCaptureBottom,
  SyncServerCaptureUnsupported,
  SyncServerCaptureStats,
  SyncServerCaptureFileTransfer,
  StatsUploadReturn,
  StatsUploadEmptyDone,
  KeptPositionDone,
  MatchingChangeDone,
  RecentLibrary,
  Settings,
  SideButtons,
  ReaderMenu,
  Sleep,
  Reader,
  ReaderInput,
  CompletionReturnedHome,
  CompletionReaderRestored,
  StatusBarReaderSettings,
  StatusBarReaderReturned,
  FrontlightLayout,
  FrontlightLayoutRendered,
  ThemeHome,
  ThemeSettings,
  ThemeReturned,
  ThemeFresh,
  StatusBarEditor,
  StatusBarPicker,
  Done,
};

class HomeReaderSmokeActivity final : public Activity {
 public:
  HomeReaderSmokeActivity(const char* activityName, const bool reader, GfxRenderer& renderer,
                          MappedInputManager& mappedInput, const bool bookReader = false)
      : Activity(activityName, renderer, mappedInput), reader(reader), bookReader(bookReader) {}

  bool isReaderActivity() const override { return reader; }
  bool isBookReaderActivity() const override { return bookReader; }

 private:
  bool reader;
  bool bookReader;
};

// Stands in for a reader hosting Reading Stats: its result handler must run
// before the sync replaces the stack, even when it pushes another screen.
bool statsParentHandlerRan = false;
bool secondSyncStarted = false;

class StatsParentSmokeActivity final : public Activity {
 public:
  StatsParentSmokeActivity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("StatsParent", renderer, input) {}

  void onEnter() override {
    Activity::onEnter();
    startActivityForResult(
        std::make_unique<BookStatsActivity>(renderer, mappedInput, "Fixture", std::string{}, BookReadingStats{}, -1.0f,
                                            false, 0, GlobalReadingStats{}),
        [this](const ActivityResult&) {
          // Same as EpubReaderActivity importing edits, then reopening its menu.
          statsParentHandlerRan = activityManager.hasDeferredReplace();
          startActivityForResult(
              std::make_unique<ConfirmationActivity>(renderer, mappedInput, "Pushed by parent", "Pushed by parent"),
              [](const ActivityResult&) {});
        });
  }
  void loop() override {}
  void render(RenderLock&&) override {
    renderer.clearScreen();
    renderer.displayBuffer();
  }
};

class EntryRenderSmokeActivity final : public Activity {
  std::atomic<bool> ready{false};
  std::atomic<unsigned> renders{0};

  static void check(bool passed, const char* message) {
    if (passed) return;
    LOG_ERR("SMOKE", "%s", message);
    std::_Exit(1);
  }

 public:
  EntryRenderSmokeActivity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("EntryRenderSmoke", renderer, input) {}

  void onEnter() override {
    Activity::onEnter();
    requestUpdate(true);
    delay(80);
    check(renders == 0, "Activity rendered before entry state was ready");
    ready = true;
    check(requestUpdateAndWait() == RequestUpdateResult::Rendered, "Entry loading render was rejected");
    check(renders > 0, "Entry loading screen was not rendered");
    ready = false;
    const unsigned previous = renders;
    requestUpdate(true);
    delay(80);
    check(renders == previous, "Asynchronous render ran while entry resumed initialization");
    ready = true;
    requestUpdate();
    LOG_INF("SMOKE", "Entry render isolation and synchronous short-note popup passed");
  }

  void render(RenderLock&&) override {
    check(ready, "Render observed incomplete entry state");
    renderer.clearScreen();
    static const char* const options[] = {"Cancel", "Save"};
    const OptionLabels labels(options, 2,
                              [](const void* owner, size_t i) { return static_cast<const char* const*>(owner)[i]; });
    GUI.drawOptionPopup(renderer, "Popup regression", labels, 0, false, nullptr, nullptr, false, -1,
                        "Note:", "Short note.");
    ++renders;
    renderer.displayBuffer();
  }
};

class NavigationPickerSmokeActivity final : public Activity {
  OptionPopup popup;

 public:
  NavigationPickerSmokeActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("NavigationPicker", renderer, mappedInput) {}
  void onEnter() override {
    Activity::onEnter();
    const auto setting = buildShortcutSetting(StrId::STR_SHORT_PWR_BTN, &CrossPointSettings::shortPwrBtn, "shortPwrBtn",
                                              ShortcutOptionCatalog::PowerButton);
    std::vector<std::string> labels;
    labels.reserve(setting.enumValues.size());
    for (const auto label : setting.enumValues) labels.emplace_back(I18N.get(label));
    popup.show(StrId::STR_SHORT_PWR_BTN, labels, labels.size() - 2, [](int) {});
    requestUpdate();
  }
  void render(RenderLock&&) override {
    renderer.clearScreen();
    popup.processRender(renderer, mappedInput);
  }
};

// While armed, network reboot requests are recorded here instead of relaunching the simulator,
// so a scenario can check the boot target and keep driving the same process.
struct CapturedNetworkRestart {
  bool armed = false;
  int count = 0;
  uint32_t target = 0;
  uint32_t payload = 0;
} capturedNetworkRestart;

class SimulatorSmokeTest {
 public:
  void tick() {
    if (!enabled()) return;

    try {
      if (std::getenv("ORBITINK_SIMULATOR_SMOKE_TOUCH_AVAILABILITY")) {
        tickTouchAvailability();
        return;
      }
      static bool checkedSpaces = false;
      if (!checkedSpaces && std::getenv("ORBITINK_SIMULATOR_SMOKE_UNICODE_SPACES")) {
        checkedSpaces = true;
        verifyUnicodeSpaces();
      }
      tickImpl();
    } catch (const std::exception& e) {
      fail("Unhandled exception: %s", e.what());
    } catch (...) {
      fail("Unhandled non-standard exception");
    }
  }

 private:
  void tickTouchAvailability() {
    // Change the simulated hardware readiness without navigation or input.
    // Exercise the real Home render and activity loop, as with EEGO's async init.
    struct TouchAvailabilityHome : Activity {
      HomeActivity home{::renderer, mappedInputManager};
      unsigned renders = 0;
      bool renderedTouch = false;
      TouchAvailabilityHome() : Activity("Home", ::renderer, mappedInputManager) {}
      bool isHomeActivity() const override { return true; }
      void onEnter() override { home.onEnter(); }
      void onExit() override { home.onExit(); }
      void render(RenderLock&& lock) override {
        ++renders;
        renderedTouch = mappedInputManager.hasTouchHardware();
        home.render(std::move(lock));
      }
    };
    static TouchAvailabilityHome* home = nullptr;
    static unsigned phase = 0;
    static unsigned priorRenders = 0;
    static unsigned stableTicks = 0;
    static unsigned long started = millis();
    if (millis() - started > 15000) fail("Touch availability did not refresh Home");
    if (phase == 0) {
      {
        RenderLock lock;
        setSmokeTheme(smoke_theme::MINIMAL);
        UITheme::getInstance().reload();
        BoardConfig::selectDevice(BoardConfig::Board::XteinkX4);
      }
      auto activity = std::make_unique<TouchAvailabilityHome>();
      home = activity.get();
      activityManager.replaceActivity(std::move(activity));
      ++phase;
      return;
    }
    RenderLock lock;
    if (phase == 1) {
      if (!home->renders || home->renderedTouch) return;
      if (UITheme::getInstance().getMetrics().buttonHintsHeight <= 0) fail("Missing button fallback");
      captureStatusBarScreen("minimal-touch-starting");
      priorRenders = home->renders;
      BoardConfig::selectDevice(BoardConfig::Board::Sticky);
      ++phase;
    } else if (phase == 2) {
      if (home->renders == priorRenders || !home->renderedTouch) return;
      if (UITheme::getInstance().getMetrics().buttonHintsHeight != 0) fail("Touch retained hint space");
      captureStatusBarScreen("minimal-touch-ready");
      priorRenders = home->renders;
      ++phase;
    } else if (phase == 3) {
      if (home->renders != priorRenders) fail("Unchanged touch readiness repeated a render");
      if (++stableTicks < 5) return;
      BoardConfig::selectDevice(BoardConfig::Board::XteinkX4);
      ++phase;
    } else {
      if (home->renders == priorRenders || home->renderedTouch) return;
      captureStatusBarScreen("minimal-touch-unavailable");
      LOG_INF("SMOKE", "Simulator smoke test passed: touch availability refresh and button fallback");
      std::_Exit(0);
    }
  }

  static void verifyUnicodeSpaces() {
    RenderLock lock;
    // Deliberately omit every special space while providing a visible replacement.
    static const EpdUnicodeInterval intervals[] = {{0x20, 0x20, 0}, {'M', 'M', 1}, {0xFFFD, 0xFFFD, 2}};
    static const EpdGlyph glyphs[] = {{0, 0, 80, 0, 0, 0, 0}, {8, 8, 320, 0, 8, 8, 0}, {8, 8, 160, 0, 8, 8, 0}};
    static const uint8_t bitmap[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    static const EpdFontData data = [] {
      EpdFontData value{};
      value.bitmap = bitmap;
      value.glyph = glyphs;
      value.intervals = intervals;
      value.intervalCount = 3;
      value.ascender = 8;
      return value;
    }();
    static const EpdFont face(&data);
    constexpr int fontId = -2009;
    const EpdFontFamily family(&face);
    renderer.insertFont(fontId, family);
    const auto blank = [&] {
      const auto* buffer = renderer.getFrameBuffer();
      return std::all_of(buffer, buffer + renderer.getBufferSize(), [](uint8_t byte) { return byte == 0xFF; });
    };
    for (const uint32_t cp :
         {0x00A0u, 0x1680u, 0x2000u, 0x2001u, 0x2002u, 0x2003u, 0x2004u, 0x2005u, 0x2006u, 0x2007u, 0x2008u,
          0x2009u, 0x200Au, 0x200Bu, 0x2028u, 0x2029u, 0x202Fu, 0x205Fu, 0x2060u, 0x2063u, 0x3000u, 0xFEFFu}) {
      char text[5]{};
      *utf8AppendCodepoint(text, cp) = 0;
      int32_t advance = 0;
      int top = -1;
      const int expected = fp4::toPixel(family.getSpaceAdvanceX(cp));
      if (!renderer.getCodepointMetrics(fontId, cp, EpdFontFamily::REGULAR, advance, top) ||
          advance != family.getSpaceAdvanceX(cp) || top != 0 ||
          renderer.getTextAdvanceX(fontId, text, EpdFontFamily::REGULAR) != expected)
        fail("Unicode space metrics mismatch U+%04X", cp);
      renderer.clearScreen();
      renderer.drawText(fontId, 40, 40, text);
      renderer.drawTextRotated90CW(fontId, 40, 200, text);
      const int scaled = renderer.drawScaledCodepoint(fontId, cp, EpdFontFamily::REGULAR, 40, 80, 512);
      if (scaled != fp4::toPixel(advance * 2) || !blank()) fail("Unicode space painted ink U+%04X", cp);
      // A following glyph must land exactly after the measured blank advance.
      char followed[8]{};
      char* end = utf8AppendCodepoint(followed, cp);
      *end++ = 'M';
      *end = 0;
      renderer.drawText(fontId, 40, 40, followed);
      if (!renderer.isPixelBlack(40 + expected, 40)) fail("Unicode space cursor mismatch U+%04X", cp);
    }
    renderer.clearScreen();
    renderer.drawScaledCodepoint(fontId, 0x2603, EpdFontFamily::REGULAR, 40, 80, 256);
    if (blank()) fail("Unicode spaces suppressed an unrelated missing-glyph box");
    static const EpdUnicodeInterval oghamInterval[] = {{0x1680, 0x1680, 1}};
    static const EpdFontData oghamData = [] {
      auto value = data;
      value.intervals = oghamInterval;
      value.intervalCount = 1;
      return value;
    }();
    static const EpdFont oghamFace(&oghamData);
    renderer.removeFont(fontId);
    renderer.insertFont(fontId, EpdFontFamily(&oghamFace));
    renderer.clearScreen();
    renderer.drawText(fontId, 40, 40, "\xE1\x9A\x80");
    if (blank() || renderer.getTextAdvanceX(fontId, "\xE1\x9A\x80", EpdFontFamily::REGULAR) != 20)
      fail("Native Ogham stemline or advance was lost");
    renderer.clearScreen();
    renderer.drawScaledCodepoint(fontId, 0x1680, EpdFontFamily::REGULAR, 40, 80, 512);
    if (blank()) fail("Scaled native Ogham stemline was lost");
    renderer.removeFont(fontId);
    renderer.clearScreen();
    LOG_INF("SMOKE", "Unicode space metrics, blank rendering, rotation and scaling passed");
  }

  enum class ScriptActionType : uint8_t {
    TouchDrawerRowDown,
    TouchDrawerRowRelease,
    AssertReaderMenuPane,
    Press,
    Release,
    HomeTap,
    HomeLongPress,
    ConfigureChapterShortcuts,
    RestoreChapterShortcuts,
    ConfigureChapterHomeDoubleTap,
    WaitForChapterSelection,
    WaitForHomeTapWindow,
    WaitForMenuLongPress,
    ConfigureHomeButtonPowerLock,
    WaitForPowerLongPress,
    AssertHomeButtonDisabled,
    AssertHomeButtonEnabled,
    AssertTouchscreenDisabled,
    AssertTouchscreenEnabled,
    AssertTtfProfileNative,
    OpenSmokeBook,
    OpenHomeSwipeScreen,
    OpenBackSwipeBrowser,
    AssertBackSwipeBrowser,
    OpenFrontlightSettings,
    ClearFrontlightSyncBook,
    PrepareFrontlightSync,
    OpenFrontlightSync,
    CheckFrontlightSync,
    DisableReadingStats,
    EnableReadingStats,
    DisableReaderTouch,
    EnableReaderTouch,
    TouchDown,
    TouchDrawerHandle,
    TouchFrontlightQuickAction,
    TouchFrontlightClose,
    TouchReaderTopDrawerHome,
    TouchMove,
    TouchRelease,
    TouchListRowDown,
    WaitForListRowHold,
    TouchListRowRelease,
    AssertListLongPressMenu,
    AssertReaderMenu,
    AssertSettingsNavigation,
    AssertMenuNavigation,
    WaitForSettingsCategory,
    CaptureMenuNavigation,
    AssertAboutTopIndex,
    WaitForNavigationHold,
    AssertActivity,
    Render
  };

  struct ScriptAction {
    ScriptActionType type;
    MappedInputManager::Button button;
    const char* label;
    int settleFrames;
    int x;
    int y;
  };

  uint8_t savedChapterShortcuts[7]{};
  uint32_t lastInjectedHomeAt = 0;
  static constexpr uint32_t kHomeDoubleTapWindowMs = 350;  // 300 ms in main.cpp, plus margin
  bool reopenedRuledLayout = false;
  SmokeStep step = SmokeStep::Start;
  int settleFrames = 0;
  const char* activeStepName = nullptr;
  std::vector<ScriptAction> inputScript;
  size_t scriptIndex = 0;
  int drawerRowTapX = 0;
  // A real long press on a File Browser or Library row (CI-39-r): where it landed, when it
  // started, the list that took it and the row it must keep selected.
  int listRowTapX = 0;
  int listRowTapY = 0;
  uint32_t listRowPressedAt = 0;
  Activity* listRowOwner = nullptr;
  int listRowExpected = -1;
  int drawerRowTapY = 0;
  unsigned libraryRefreshPass = 0;
  uint16_t libraryBaselineBooks = 0;
  SmokeStep inputCompletionStep = SmokeStep::Done;
  unsigned frontlightLayoutPass = 0;
  unsigned supportPhase = 0;
  unsigned tracePhase = 0;
  unsigned traceWaitTicks = 0;
  size_t traceSizeAfterOff = 0;
  std::string priorSupportExport;
  unsigned filenameFontPhase = 0;
  unsigned filenameFontErrorPhase = 0;
  unsigned hyphenationPhase = 0;
  unsigned aboutPhase = 0;
  unsigned aboutPass = 0;
  unsigned releaseNotesPhase = 0;
  unsigned releaseNotesWait = 0;
  unsigned releaseNotesPass = 0;
  int releaseNotesPortraitPages = 0;
  int releaseNotesPortraitWidth = 0;
  std::vector<uint8_t> releaseNotesHintStrip;
  uint32_t aboutSnapshotUptime = 0;
  unsigned homeThemePass = 0;
  unsigned calibrationPhase = 0;
  unsigned receiveFolderPhase = 0;
  unsigned receiveFolderPass = 0;
  bool receiveFolderReturned = false;
  bool receiveFolderCancelled = false;
  std::string receiveFolderResult;
  unsigned calibrationPickerPass = 0;
  int calibrationPickerResult = -1;
  ScreenInsets calibrationExpected;
  Activity* calibrationResumedHome = nullptr;
  std::string calibrationStoragePath;
  uint64_t homeThemeScreenHash = 0;
  std::vector<uint8_t> homeThemeScreen;  // the returned Home, to locate a mismatch
  std::string homeThemeBookPath;

  uint8_t homeReaderReaderKind = 0;
  uint8_t homeReaderCancelledMask = 0;
  Activity* homeReaderSmokeReader = nullptr;
  bool homeReaderConfirmationAccepted = false;
  bool backHomeChildCancelled = false;
  uint8_t navigationLongPass = 0;
  uint8_t savedNavigationMenu = 0;
  uint8_t savedNavigationBack = 0;
  unsigned long navigationPressAt = 0;
  Activity* navigationExpected = nullptr;

  void prepareRecentLibrary() {
    SETTINGS.librarySortMethod = 4;
    SETTINGS.librarySortDescending = 1;
    SETTINGS.libraryUseMetadata = 1;
    SETTINGS.libraryShowTxt = 1;
    SETTINGS.libraryStatusFilter = 0;
    for (int i = 0; i < 20; ++i) {
      const std::string path = "/books/recent-smoke-" + std::to_string(i) + ".txt";
      if (!Storage.writeFile(path.c_str(), "Recent Library smoke fixture")) fail("Cannot create recent fixture");
      RECENT_BOOKS.addOrUpdateBook(path, "Title " + std::to_string(i), "Author " + std::to_string(i), "");
    }
    Storage.remove(library::libraryIndexPath());
    library::invalidateLibraryIndex();
  }

  static const char* homeReaderSmokeReaderName(const uint8_t kind) {
    switch (kind) {
      case 0:
        return "EpubReader";
      default:
        return "TxtReader";
    }
  }

  static void verifyDictionaryElisions() {
    Dictionary::setLookupDictPathOverride("/dictionary-smoke/dict");
    static constexpr const char* cases[][2] = {
        {"l'histoire", "histoire"}, {"l’inspecteur", "inspecteur"},
        {"d'histoire", "histoire"}, {"qu'après", "après"},
        {"QU’Après", "après"},      {"Lʼécole", "école"},
        {"l’école", "école"},       {"j'aime", "aime"},
        {"n’aime", "aime"},         {"m'aime", "aime"},
        {"s’aime", "aime"},         {"t'aime", "aime"},
        {"c’est", "est"},
    };
    for (const auto& entry : cases) {
      bool matchedStem = false;
      const auto result = Dictionary::locateWithStemVariants(Dictionary::cleanWord(entry[0]), &matchedStem);
      if (!result.found || result.readError || result.headword != entry[1] || !matchedStem)
        fail("French dictionary lookup failed: %s -> %s", entry[0], entry[1]);
    }
    bool matchedStem = true;
    const auto exact = Dictionary::locateWithStemVariants("d'accord", &matchedStem);
    if (!exact.found || exact.headword != "d'accord" || matchedStem)
      fail("Exact dictionary headword must take priority over elision");
    for (const char* word : {"don't", "aujourd’hui", "l'", "qu’", "élèves"}) {
      const auto variants = Dictionary::getStemVariants(word);
      if (!variants.empty()) fail("Unexpected dictionary variant for %s", word);
    }
    const auto nameVariants = Dictionary::getStemVariants("O'Brien");
    if (std::find(nameVariants.begin(), nameVariants.end(), "brien") != nameVariants.end() ||
        std::find(nameVariants.begin(), nameVariants.end(), "Brien") != nameVariants.end())
      fail("Unrecognized apostrophe prefix was stripped");
    const auto stems = Dictionary::getStemVariants("running");
    if (std::find(stems.begin(), stems.end(), "run") == stems.end()) fail("English stemming regressed");
    const DictLookupCallbacks cancelled{nullptr, nullptr, [](void*) { return true; }};
    if (Dictionary::locateWithStemVariants("l'histoire", &matchedStem, cancelled).found)
      fail("Cancelled dictionary lookup returned a match");
    Dictionary::clearLookupDictPathOverride();
    LOG_INF("SMOKE", "Simulator smoke test passed: French dictionary elisions and exact-match priority");
    std::_Exit(0);
  }

  static bool enabled() { return std::getenv("ORBITINK_SIMULATOR_SMOKE_TEST") != nullptr; }

  static int pageTurnCount() {
    const char* raw = std::getenv("ORBITINK_SIMULATOR_SMOKE_PAGE_TURNS");
    if (raw == nullptr || raw[0] == '\0') {
      return 2;
    }
    return std::max(0, std::atoi(raw));
  }

  static bool landscapeReaderRequested() {
    const char* raw = std::getenv("ORBITINK_SIMULATOR_SMOKE_LANDSCAPE_READER");
    return raw != nullptr && raw[0] != '\0' && raw[0] != '0';
  }

  static void applyRequestedTheme() {
    const char* raw = std::getenv("ORBITINK_SIMULATOR_SMOKE_THEME");
    if (raw == nullptr || raw[0] == '\0') {
      return;
    }

    const int theme = std::atoi(raw);
    if (theme < 0 || theme >= smoke_theme::COUNT) {
      fail("Invalid smoke test theme index: %d", theme);
    }

    setSmokeTheme(static_cast<uint8_t>(theme));
    UITheme::getInstance().reload();
    LOG_INF("SMOKE", "Using theme index %d", theme);
  }

  static void verifyGestureShortcutChanges() {
    JsonDocument original;
    SETTINGS.toJson(original);
    using C = CrossPointSettings;
    const auto all = getSettingsList();
    for (const auto& setting : getBaseSettingsList()) {
      if (settingKeyIs(setting, "touchReaderControls") || settingKeyIs(setting, "longPressButtonBehavior"))
        fail("Retired setting still in shared device/web catalog");
    }
    for (const uint8_t legacyMode :
         {C::OFF, C::CHAPTER_SKIP, C::FONT_SIZE_CHANGE, C::ORIENTATION_CHANGE, C::ORIENTATION_FLIP}) {
      JsonDocument old;
      old["touchReaderControls"] = 0;
      old["longPressButtonBehavior"] = legacyMode;
      old["pageTurnGesture"] = C::SWIPE_ONLY;
      old["previousPageGesture"] = C::INVERTED_TAP;
      // An upstream CrossInk file: the side-button keys tell it from this fork's unversioned
      // files, whose 33 (LIBRARY here) was BookOrbit Sync and is carried over.
      old["sideButtonUpShort"] = original["sideButtonUpShort"];
      smokeFromJson(old.as<JsonVariantConst>());
      const uint8_t left = legacyMode == C::CHAPTER_SKIP         ? C::SIDE_PREVIOUS_CHAPTER
                           : legacyMode == C::FONT_SIZE_CHANGE   ? C::SIDE_DECREASE_FONT
                           : legacyMode == C::ORIENTATION_FLIP   ? C::SIDE_ROTATE_FLIP
                           : legacyMode == C::ORIENTATION_CHANGE ? C::SIDE_ROTATE_CLOCKWISE
                                                                 : uint8_t{C::IGNORE};
      const uint8_t right = legacyMode == C::CHAPTER_SKIP         ? C::SIDE_NEXT_CHAPTER
                            : legacyMode == C::FONT_SIZE_CHANGE   ? C::SIDE_INCREASE_FONT
                            : legacyMode == C::ORIENTATION_FLIP   ? C::SIDE_ROTATE_FLIP
                            : legacyMode == C::ORIENTATION_CHANGE ? C::SIDE_ROTATE_COUNTERCLOCKWISE
                                                                  : uint8_t{C::IGNORE};
      if (SETTINGS.frontButtonLeftLong != left || SETTINGS.frontButtonRightLong != right ||
          SETTINGS.disablePageTurnGestures || SETTINGS.pageTurnGesture != C::SWIPE_ONLY ||
          SETTINGS.previousPageGesture != C::INVERTED_TAP)
        fail("Legacy front/touch migration failed");
      old["frontButtonLeftLong"] = C::LIBRARY;
      smokeFromJson(old.as<JsonVariantConst>());
      if (SETTINGS.frontButtonLeftLong != C::LIBRARY || SETTINGS.frontButtonRightLong != right)
        fail("Partial front migration replaced explicit choice");
      JsonDocument saved;
      SETTINGS.toJson(saved);
      if (!saved["touchReaderControls"].isNull() || !saved["longPressButtonBehavior"].isNull())
        fail("Retired settings exported again");
      smokeFromJson(saved.as<JsonVariantConst>());
      if (SETTINGS.frontButtonLeftLong != C::LIBRARY || SETTINGS.frontButtonRightLong != right)
        fail("Front assignments did not survive round trip");
    }
    {
      // A file from this fork before bookOrbitShortcutIds (v1.6.0+bookorbit.2): no version and
      // no side-button keys, so 33, 31 and 24 were BookOrbit Sync and are carried over.
      JsonDocument unversioned;
      unversioned["shortPwrBtn"] = 33;
      unversioned["frontButtonLeftLong"] = 33;
      unversioned["powerChordAction"] = 31;
      unversioned["longPressMenuAction"] = 24;
      smokeFromJson(unversioned.as<JsonVariantConst>());
      if (SETTINGS.shortPwrBtn != C::BOOKORBIT_SYNC || SETTINGS.frontButtonLeftLong != C::BOOKORBIT_SYNC ||
          SETTINGS.powerChordAction != C::CHORD_BOOKORBIT_SYNC ||
          SETTINGS.longPressMenuAction != C::LONG_MENU_BOOKORBIT_SYNC)
        fail("Unversioned fork shortcuts were not carried over to BookOrbit Sync");
      // A beta.1 file is already on the current numbers (bookOrbitShortcutIds 3): Library
      // and BookOrbit Sync both stay as saved.
      JsonDocument beta1;
      beta1["bookOrbitShortcutIds"] = 3;
      beta1["shortPwrBtn"] = C::BOOKORBIT_SYNC;
      beta1["frontButtonLeftLong"] = C::LIBRARY;
      beta1["powerChordAction"] = C::CHORD_LIBRARY;
      beta1["longPressMenuAction"] = C::LONG_MENU_BOOKORBIT_SYNC;
      smokeFromJson(beta1.as<JsonVariantConst>());
      if (SETTINGS.shortPwrBtn != C::BOOKORBIT_SYNC || SETTINGS.frontButtonLeftLong != C::LIBRARY ||
          SETTINGS.powerChordAction != C::CHORD_LIBRARY || SETTINGS.longPressMenuAction != C::LONG_MENU_BOOKORBIT_SYNC)
        fail("beta.1 shortcuts changed on load");
    }
    for (const auto catalog :
         {ShortcutOptionCatalog::PowerButton, ShortcutOptionCatalog::ButtonChord, ShortcutOptionCatalog::LongPress,
          ShortcutOptionCatalog::HomeButton, ShortcutOptionCatalog::SideButton}) {
      const auto setting = buildShortcutSetting(StrId::STR_LONG_PRESS_ACTION, &C::shortPwrBtn, "test", catalog);
      const auto raw = shortcutRawValue(catalog, C::TOGGLE_PAGE_TURN_GESTURES);
      if (gpio.hasTouch() &&
          (raw == SHORTCUT_OPTION_UNAVAILABLE ||
           std::find(setting.enumRawValues.begin(), setting.enumRawValues.end(), raw) == setting.enumRawValues.end()))
        fail("Page gesture shortcut missing from catalog");
    }
    std::filesystem::create_directories("fs_/page-button-end");
    for (const char* name : {"a.epub", "b.epub"}) {
      const auto path = std::filesystem::path("fs_/page-button-end") / name;
      FILE* file = std::fopen(path.c_str(), "wb");
      if (!file) fail("Cannot create page-button end-menu fixture");
      std::fclose(file);
    }
    // Page-only buttons should respond before release, exactly once per press.
    SETTINGS.frontButtonLeftLong = SETTINGS.frontButtonRightLong = C::IGNORE;
    SETTINGS.sideButtonUpLong = SETTINGS.sideButtonDownLong = C::IGNORE;
    SETTINGS.sideButtonUpShort = C::PREVIOUS_PAGE;
    SETTINGS.sideButtonDownShort = C::PAGE_TURN;
    mappedInputManager.setReaderMode(true);
    for (const auto button : {MappedInputManager::Button::Left, MappedInputManager::Button::Right,
                              MappedInputManager::Button::Up, MappedInputManager::Button::Down}) {
      ReaderButtonShortcuts tracker;
      const auto action = (button == MappedInputManager::Button::Left || button == MappedInputManager::Button::Up)
                              ? C::PREVIOUS_PAGE
                              : C::PAGE_TURN;
      for (const unsigned long start : {100UL, 2000UL}) {
        mappedInputManager.simulatorInjectPress(button);
        const auto result = tracker.update(mappedInputManager, start);
        if (!result.consumed || !result.triggered || result.longPress || result.action != action)
          fail("Page-only button did not fire on press");
        mappedInputManager.simulatorClearInputFrame();
        if (tracker.update(mappedInputManager, start + 1000).triggered) fail("Page-only hold repeated");
        mappedInputManager.simulatorInjectRelease(button);
        // End-of-book menus run before the reader tracker: they must not see
        // the release from the page turn that opened them.
        EndOfBookOptions suggestions(renderer);
        suggestions.loadOnce("/page-button-end/a.epub");
        if (!suggestions.menuActive()) fail("Page-button end-menu fixture has no suggestions");
        mappedInputManager.setMenuMode(true);
        if (suggestions.handleMenuInput(mappedInputManager, nullptr) != EndOfBookOptions::Action::None)
          fail("Page-button release moved the end-of-book menu");
        mappedInputManager.setMenuMode(false);
        if (mappedInputManager.wasReleased(button) || tracker.update(mappedInputManager, start + 1100).triggered)
          fail("Page-only release was not swallowed");
        mappedInputManager.simulatorClearInputFrame();
        mappedInputManager.update();
        if (tracker.update(mappedInputManager, start + 1200).triggered) fail("Page-only release repeated");
      }
      mappedInputManager.simulatorInjectPress(button);
      mappedInputManager.simulatorClearInputFrame();
      ReaderButtonShortcuts freshTracker;
      if (freshTracker.update(mappedInputManager, 4000).triggered) fail("Already-held button fired on reader entry");
      mappedInputManager.simulatorInjectRelease(button);
      if (freshTracker.update(mappedInputManager, 4100).triggered) fail("Untracked release fired a shortcut");
      mappedInputManager.simulatorClearInputFrame();
    }
    // Non-page shortcuts still wait for release even without a long action.
    SETTINGS.sideButtonUpShort = C::LIBRARY;
    ReaderButtonShortcuts nonPageTracker;
    mappedInputManager.simulatorInjectPress(MappedInputManager::Button::Up);
    if (nonPageTracker.update(mappedInputManager, 100).triggered) fail("Non-page shortcut fired on press");
    mappedInputManager.simulatorClearInputFrame();
    mappedInputManager.simulatorInjectRelease(MappedInputManager::Button::Up);
    const auto nonPage = nonPageTracker.update(mappedInputManager, 200);
    if (!nonPage.triggered || nonPage.longPress || nonPage.action != C::LIBRARY)
      fail("Non-page shortcut did not fire on release");
    mappedInputManager.simulatorClearInputFrame();
    static_assert(ReaderUtils::SKIP_HOLD_MS == 600);
    SETTINGS.frontButtonLeftLong = C::LIBRARY;
    SETTINGS.frontButtonRightLong = C::FORCE_REFRESH;
    mappedInputManager.setReaderMode(true);
    for (const auto button : {MappedInputManager::Button::Left, MappedInputManager::Button::Right}) {
      ReaderButtonShortcuts tracker;
      mappedInputManager.simulatorInjectPress(button);
      auto result = tracker.update(mappedInputManager, 100);
      if (result.triggered || !result.consumed) fail("Front shortcut fired on press");
      mappedInputManager.simulatorClearInputFrame();
      if (tracker.update(mappedInputManager, 699).triggered) fail("Front hold fired before 600 ms");
      result = tracker.update(mappedInputManager, 700);
      if (!result.triggered || !result.longPress || !result.front ||
          result.action != (button == MappedInputManager::Button::Left ? C::LIBRARY : C::FORCE_REFRESH))
        fail("Independent front long action failed");
      if (tracker.update(mappedInputManager, 2000).triggered) fail("Front hold repeated");
      mappedInputManager.suppressNextFrontRelease(button);
      if (mappedInputManager.isPressed(button)) fail("Front hold leaked into shortcut destination");
      mappedInputManager.simulatorClearInputFrame();
      mappedInputManager.simulatorInjectRelease(button);
      if (mappedInputManager.wasReleased(button) || tracker.update(mappedInputManager, 2100).triggered)
        fail("Front hold leaked a release/page turn");
      mappedInputManager.simulatorClearInputFrame();
      mappedInputManager.simulatorInjectPress(button);
      tracker.update(mappedInputManager, 2200);
      mappedInputManager.simulatorClearInputFrame();
      mappedInputManager.simulatorInjectRelease(button);
      result = tracker.update(mappedInputManager, 2300);
      if (!result.triggered || result.longPress ||
          result.action != (button == MappedInputManager::Button::Left ? C::PREVIOUS_PAGE : C::PAGE_TURN))
        fail("Short page turn lost after front long action");
      mappedInputManager.simulatorClearInputFrame();
    }
    for (const auto trigger : {QuickLockTrigger::FrontLeftLong, QuickLockTrigger::FrontRightLong}) {
      ButtonShortcutController lock;
      lock.toggleQuickLock(100, trigger);
      const bool left = trigger == QuickLockTrigger::FrontLeftLong;
      if (lock.tryUnlockFront(200, left, left, false, !left, !left, false, 700)) fail("Front unlocked on press");
      if (!lock.tryUnlockFront(900, left, false, false, !left, false, false, 700) || lock.isQuickLocked())
        fail("Front Quick Lock could not unlock");
    }
    QuickActions::applyTrigger(SETTINGS, QuickActions::Trigger::FrontLeftLong);
    QuickActions::synchronize(SETTINGS);
    if (SETTINGS.frontButtonLeftLong != C::QUICK_ACTIONS) fail("Front Quick Actions trigger lost");
    QuickActions::applyTrigger(SETTINGS, QuickActions::Trigger::FrontRightLong);
    if (SETTINGS.frontButtonLeftLong != C::IGNORE || SETTINGS.frontButtonRightLong != C::QUICK_ACTIONS)
      fail("Front Quick Actions exclusivity failed");
    SETTINGS.pageTurnGesture = SETTINGS.previousPageGesture = C::TAP_AND_SWIPE;
    SETTINGS.disablePageTurnGestures = 0;
    const int w = renderer.getScreenWidth(), h = renderer.getScreenHeight();
    for (const bool paused : {false, true}) {
      if (paused && !dispatchShortcutAction(C::TOGGLE_PAGE_TURN_GESTURES)) fail("Cannot pause page gestures");
      for (const bool locked : {false, true}) {
        SETTINGS.disableReaderTouchscreen = locked;
        mappedInputManager.simulatorInjectTouchDown(w / 2, h * 3 / 4);
        mappedInputManager.simulatorInjectTouchRelease(w / 2, h / 4);
        if (ReaderUtils::isTouchMenuGesture(mappedInputManager) != !locked) fail("Reader menu gate regression");
        mappedInputManager.simulatorClearInputFrame();
        mappedInputManager.simulatorInjectTouchDown(w / 2, 1);
        mappedInputManager.simulatorInjectTouchRelease(w / 2, h / 2);
        if (mappedInputManager.wasReaderLightPanelGesture() != !locked) fail("Frontlight gate regression");
        mappedInputManager.simulatorClearInputFrame();
        mappedInputManager.simulatorInjectTouchDown(w * 3 / 4, h / 2);
        mappedInputManager.simulatorInjectTouchRelease(w * 3 / 4, h / 2);
        const auto tap = ReaderUtils::detectTouchPageTurn(renderer, mappedInputManager);
        if (tap.tapped != !locked || tap.next != (!locked && !paused)) fail("Page pause blocked other taps");
        mappedInputManager.simulatorClearInputFrame();
        mappedInputManager.simulatorInjectTouchDown(w * 3 / 4, h / 2);
        mappedInputManager.simulatorInjectTouchRelease(w / 4, h / 2);
        const auto swipe = ReaderUtils::detectTouchPageTurn(renderer, mappedInputManager);
        if (swipe.next != (!locked && !paused)) fail("Page swipe pause regression");
        mappedInputManager.simulatorClearInputFrame();
      }
    }
    if (!dispatchShortcutAction(C::TOGGLE_PAGE_TURN_GESTURES) || SETTINGS.disablePageTurnGestures ||
        SETTINGS.pageTurnGesture != C::TAP_AND_SWIPE)
      fail("Cannot restore page gestures");
    mappedInputManager.setReaderMode(false);
    smokeFromJson(original.as<JsonVariantConst>());
    LOG_INF("SMOKE", "Gesture shortcut migration, catalogs, gates, front releases and lock checks passed");
  }

  static void verifyMixedPageGestures() {
    if (!gpio.hasTouch()) return;
    const uint8_t savedNext = SETTINGS.pageTurnGesture;
    const uint8_t savedPrevious = SETTINGS.previousPageGesture;
    const int width = renderer.getScreenWidth();
    const int height = renderer.getScreenHeight();
    const int y = height / 2;
    mappedInputManager.setReaderMode(true);
    for (uint8_t next = 0; next < CrossPointSettings::PAGE_TURN_GESTURE_COUNT; ++next) {
      for (uint8_t previous = 0; previous < CrossPointSettings::PAGE_TURN_GESTURE_COUNT; ++previous) {
        SETTINGS.pageTurnGesture = next;
        SETTINGS.previousPageGesture = previous;
        const bool inverted = next == CrossPointSettings::INVERTED_TAP || previous == CrossPointSettings::INVERTED_TAP;
        const bool nextTap = next == CrossPointSettings::TAP_AND_SWIPE || next == CrossPointSettings::TAP_ONLY ||
                             next == CrossPointSettings::INVERTED_TAP;
        const bool previousTap = previous == CrossPointSettings::TAP_AND_SWIPE ||
                                 previous == CrossPointSettings::TAP_ONLY ||
                                 previous == CrossPointSettings::INVERTED_TAP;
        for (const int tapY : {0, height / 10, y, height * 9 / 10, height - 1}) {
          for (const int x : {0, width / 3 - 1, width / 3, width * 2 / 3 - 1, width * 2 / 3, width - 1}) {
            mappedInputManager.simulatorInjectTouchDown(x, tapY);
            mappedInputManager.simulatorInjectTouchRelease(x, tapY);
            const auto result = ReaderUtils::detectTouchPageTurn(renderer, mappedInputManager);
            const bool nextZone = inverted ? x < width * 2 / 3 : x >= width / 3;
            const bool expectedNext = nextTap && (!previousTap || nextZone);
            const bool expectedPrevious = previousTap && (!nextTap || !nextZone);
            if (!result.tapped || result.next != expectedNext || result.prev != expectedPrevious) {
              fail("Mixed page tap mismatch: next=%u previous=%u x=%d", next, previous, x);
            }
            mappedInputManager.simulatorClearInputFrame();
          }
        }
        for (const bool right : {false, true}) {
          const int startX = right ? 1 : width - 2;
          const int endX = right ? width - 2 : 1;
          mappedInputManager.simulatorInjectTouchDown(startX, y);
          mappedInputManager.simulatorInjectTouchMove(endX, y);
          mappedInputManager.simulatorInjectTouchRelease(endX, y);
          const auto result = ReaderUtils::detectTouchPageTurn(renderer, mappedInputManager);
          const uint8_t mode = right ? previous : next;
          const bool expected = (mode == CrossPointSettings::TAP_AND_SWIPE || mode == CrossPointSettings::SWIPE_ONLY);
          if (result.next != (!right && expected) || result.prev != (right && expected) ||
              (right && !expected && mappedInputManager.wasReleased(MappedInputManager::Button::Back))) {
            fail("Mixed page swipe mismatch: next=%u previous=%u right=%d", next, previous, right);
          }
          mappedInputManager.simulatorClearInputFrame();
        }
      }
    }
    // Real vertical swipes must never also produce a page tap.
    for (const bool fromTop : {false, true}) {
      const int startY = fromTop ? 1 : height - 2;
      const int endY = fromTop ? height / 2 : height / 4;
      mappedInputManager.simulatorInjectTouchDown(width / 2, startY);
      mappedInputManager.simulatorInjectTouchRelease(width / 2, endY);
      const auto swipe = ReaderUtils::detectTouchPageTurn(renderer, mappedInputManager);
      if (swipe.tapped || swipe.prev || swipe.next ||
          !(fromTop ? (mappedInputManager.wasLightPanelGesture() || mappedInputManager.wasMenuGesture())
                    : mappedInputManager.wasBottomEdgeUpSwipe()))
        fail("Vertical edge swipe leaked into a page turn or lost its gesture");
      mappedInputManager.simulatorClearInputFrame();
    }
    JsonDocument original;
    SETTINGS.toJson(original);
    const auto orientation = renderer.getOrientation();
    if (!StatusBarFeatureSmokeTest::tapRouting()) fail("Reader status-bar tap routing failed");
    smokeFromJson(original.as<JsonVariantConst>());
    renderer.setOrientation(orientation);
    SETTINGS.pageTurnGesture = savedNext;
    SETTINGS.previousPageGesture = savedPrevious;
    mappedInputManager.setReaderMode(false);
    LOG_INF("SMOKE", "All 25 mixed page gesture combinations passed, including edge taps and vertical swipes");
  }

  static void verifyStatusBarSettings() {
    JsonDocument original;
    SETTINGS.toJson(original);
    const HalClock originalClock = halClock;
    halClock = HalClock{};  // Simulate a failed RTC probe during settings loading.
    for (const int clock : {0, 1}) {
      JsonDocument legacy;
      legacy.set(original);
      legacy.remove("displayStatusBar");
      legacy["showClockOutsideReader"] = clock;
      smokeFromJson(legacy.as<JsonVariantConst>());
      if (SETTINGS.displayStatusBar.slots[0] != (clock ? ReaderStatusBarItem::Clock : ReaderStatusBarItem::Empty) ||
          SETTINGS.displayStatusBar.slots[2] != ReaderStatusBarItem::Battery)
        fail("Display clock migration failed");
    }
    // Hide Battery % (Never / In Reader / Always) migrates into per-bar battery styles once.
    using Style = ReaderStatusBarBatteryStyle;
    constexpr Style expectedReader[] = {Style::IconAndPercent, Style::IconOnly, Style::IconOnly};
    constexpr Style expectedDisplay[] = {Style::IconAndPercent, Style::IconAndPercent, Style::IconOnly};
    for (const uint8_t hide : {0, 1, 2}) {
      JsonDocument legacy;
      legacy.set(original);
      legacy.remove("displayBatteryStyle");
      legacy["readerStatusBars"]["top"].remove("battery");
      legacy["readerStatusBars"]["bottom"].remove("battery");
      legacy["hideBatteryPercentage"] = hide;
      smokeFromJson(legacy.as<JsonVariantConst>());
      if (SETTINGS.topReaderStatusBar.batteryStyle != expectedReader[hide] ||
          SETTINGS.bottomReaderStatusBar.batteryStyle != expectedReader[hide] ||
          SETTINGS.displayStatusBar.batteryStyle != expectedDisplay[hide])
        fail("Battery style migration failed for hideBatteryPercentage=%u", hide);
      JsonDocument migrated;
      SETTINGS.toJson(migrated);
      migrated["hideBatteryPercentage"] = 0;  // A stale legacy key must not override saved styles.
      smokeFromJson(migrated.as<JsonVariantConst>());
      if (SETTINGS.bottomReaderStatusBar.batteryStyle != expectedReader[hide] ||
          SETTINGS.displayStatusBar.batteryStyle != expectedDisplay[hide])
        fail("Battery style did not survive a save round trip for hideBatteryPercentage=%u", hide);
    }
    smokeFromJson(original.as<JsonVariantConst>());
    SETTINGS.displayStatusBar.slots = {ReaderStatusBarItem::Date, ReaderStatusBarItem::Clock,
                                       ReaderStatusBarItem::Empty};
    SETTINGS.topReaderStatusBar.slots[ReaderStatusBarConfig::CENTER] = ReaderStatusBarItem::Clock;
    SETTINGS.bottomReaderStatusBar.slots[ReaderStatusBarConfig::CENTER] = ReaderStatusBarItem::Date;
    JsonDocument saved;
    SETTINGS.toJson(saved);
    if (!saved["showClockOutsideReader"].isNull()) fail("Obsolete clock setting was saved");
    SETTINGS.displayStatusBar = DisplayStatusBarConfig{};
    smokeFromJson(saved.as<JsonVariantConst>());
    if (SETTINGS.displayStatusBar.slots[0] != ReaderStatusBarItem::Date ||
        SETTINGS.displayStatusBar.slots[1] != ReaderStatusBarItem::Clock ||
        SETTINGS.displayStatusBar.slots[2] != ReaderStatusBarItem::Empty)
      fail("Display slots did not survive reload");
    if (SETTINGS.topReaderStatusBar.slots[ReaderStatusBarConfig::CENTER] != ReaderStatusBarItem::Clock ||
        SETTINGS.bottomReaderStatusBar.slots[ReaderStatusBarConfig::CENTER] != ReaderStatusBarItem::Date)
      fail("Reader clock/date slots did not survive an unavailable RTC");
    halClock = originalClock;
    const auto display = buildGroupedDisplaySettingsList(getSettingsList());
    if (std::none_of(display.begin(), display.end(),
                     [](const auto& item) { return item.action == SettingAction::DisplayStatusBar; }))
      fail("Display status bar setting is missing");
    {
      auto plain = display;
      hideDisplayStatusBarUnderOrbitInkChrome(plain, false);
      if (plain.size() != display.size()) fail("Display status bar hidden outside the OrbitInk chrome");
      auto chrome = display;
      hideDisplayStatusBarUnderOrbitInkChrome(chrome, true);
      if (std::any_of(chrome.begin(), chrome.end(),
                      [](const auto& item) { return item.action == SettingAction::DisplayStatusBar; }) ||
          chrome.size() + 1 != display.size())
        fail("Display status bar row still offered under the OrbitInk chrome");
    }
    smokeFromJson(original.as<JsonVariantConst>());
    LOG_INF("SMOKE", "Display status bar migration and persistence passed");
  }

  static void captureStatusBarScreen(const char* name) {
    const char* output = std::getenv("ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_CAPTURES");
    if (!output) return;
    std::filesystem::create_directories(output);
    const auto path = std::filesystem::path(output) / (std::string(name) + ".pgm");
    FILE* image = std::fopen(path.c_str(), "wb");
    if (!image) fail("Cannot create status bar capture");
    const int width = renderer.getScreenWidth();
    const int height = renderer.getScreenHeight();
    std::fprintf(image, "P5\n%d %d\n255\n", width, height);
    for (int y = 0; y < height; ++y) {
      for (int x = 0; x < width; ++x) std::fputc(renderer.isPixelBlack(x, y) ? 0 : 255, image);
    }
    std::fclose(image);
  }

  static void verifyIntervalLayout() {
    RenderLock lock;
    applyRequestedTheme();
    const auto savedInsets = renderer.getCalibrationInsets();
    const auto savedOrientation = renderer.getOrientation();
    const auto savedScale = SETTINGS.uiScale;
    MappedInputManager input(gpio, renderer);
    input.setMenuMode(true);
    ButtonNavigator::setMappedInputManager(input);
    // Calibration moves the header. Absolute content coordinates must not
    // creep back in when device geometry or UI scale changes.
    for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise,
                                   GfxRenderer::PortraitInverted, GfxRenderer::LandscapeCounterClockwise}) {
      renderer.setOrientation(orientation);
      for (const uint8_t scale : {CrossPointSettings::UI_SCALE_SMALL, CrossPointSettings::UI_SCALE_LARGE}) {
        SETTINGS.uiScale = scale;
        for (const bool calibrated : {false, true}) {
          renderer.setViewableInsets(calibrated ? ScreenInsets{{{32, 16, 24, 12}}} : ScreenInsets{});
          IntervalSelectionActivity autoTurn(renderer, input, "AutoTurnLayout", StrId::STR_AUTO_TURN_INTERVAL_SECONDS,
                                             30, 5, 120, 1, 5, StrId::STR_NONE_OPT, true);
          autoTurn.onEnter();
          if (!SliderOrientationSmokeTest::clearsHeader(autoTurn))
            fail("Auto page turn overlaps header (orientation=%d scale=%d calibrated=%d)", orientation, scale,
                 calibrated);
          if (input.hasTouchHardware() && !SliderOrientationSmokeTest::routesTouches(autoTurn))
            fail("Auto page turn touch targets do not follow the controls (orientation=%d)", orientation);
          autoTurn.render(std::move(lock));
          captureStatusBarScreen(("auto-turn-" + std::to_string(orientation) + "-scale-" + std::to_string(scale) +
                                  (calibrated ? "-calibrated" : ""))
                                     .c_str());
          autoTurn.onExit();
        }
      }
    }
    renderer.setViewableInsets(savedInsets);
    renderer.setOrientation(savedOrientation);
    SETTINGS.uiScale = savedScale;
    ButtonNavigator::setMappedInputManager(mappedInputManager);
  }

  static void verifyMenuOrientation() {
    RenderLock lock;
    applyRequestedTheme();
    using B = MappedInputManager::Button;
    using C = CrossPointSettings;
    JsonDocument original;
    SETTINGS.toJson(original);
    const auto savedOrientation = renderer.getOrientation();
    MappedInputManager input(gpio, renderer);
    ButtonNavigator::setMappedInputManager(input);
    const auto edge = [&](const uint8_t physical, const bool pressed) {
      constexpr SDL_Scancode keys[] = {SDL_SCANCODE_ESCAPE, SDL_SCANCODE_RETURN, SDL_SCANCODE_LEFT,
                                       SDL_SCANCODE_RIGHT,  SDL_SCANCODE_UP,     SDL_SCANCODE_DOWN};
      gpio.beginFrame();
      SDL_Event event{};
      event.type = pressed ? SDL_KEYDOWN : SDL_KEYUP;
      event.key.keysym.scancode = keys[physical];
      if (SDL_PushEvent(&event) != 1) fail("Cannot inject physical menu button");
      input.update();
    };
    size_t checks = 0;
    // Include custom front slots and reader-specific assignments, not just the defaults.
    for (const bool custom : {false, true}) {
      SETTINGS.frontButtonBack = custom ? HalGPIO::BTN_CONFIRM : HalGPIO::BTN_BACK;
      SETTINGS.frontButtonConfirm = custom ? HalGPIO::BTN_BACK : HalGPIO::BTN_CONFIRM;
      SETTINGS.frontButtonLeft = HalGPIO::BTN_LEFT;
      SETTINGS.frontButtonRight = HalGPIO::BTN_RIGHT;
      SETTINGS.readerFrontButtonBack = HalGPIO::BTN_LEFT;
      SETTINGS.readerFrontButtonConfirm = HalGPIO::BTN_RIGHT;
      SETTINGS.readerFrontButtonLeft = HalGPIO::BTN_BACK;
      SETTINGS.readerFrontButtonRight = HalGPIO::BTN_CONFIRM;
      for (const bool reader : {false, true}) {
        input.setReaderMode(reader);
        for (const bool readerMapping : {false, true}) {
          SETTINGS.readerFrontButtonsEnabled = readerMapping;
          for (const uint8_t aware : {C::FRONT_ORIENTATION_AWARE_OFF, C::FRONT_ORIENTATION_AWARE_NAV_BUTTONS,
                                      C::FRONT_ORIENTATION_AWARE_ALL_BUTTONS}) {
            SETTINGS.frontButtonOrientationAware = aware;
            for (const bool sideAware : {false, true}) {
              SETTINGS.sideButtonOrientationAware = sideAware;
              for (int rotation = 0; rotation < 4; ++rotation) {
                SETTINGS.orientation = (rotation + 1) % 4;  // A menu may rotate independently of the book.
                renderer.setOrientation(static_cast<GfxRenderer::Orientation>(rotation));
                input.setMenuMode(true);
                // Reproduce a theme's temporary portrait hint pass while input is dispatched.
                renderer.setOrientation(GfxRenderer::Portrait);
                const bool swap =
                    rotation == GfxRenderer::LandscapeCounterClockwise || rotation == GfxRenderer::PortraitInverted;
                const bool useReader = reader && readerMapping;
                const uint8_t back = useReader ? SETTINGS.readerFrontButtonBack : SETTINGS.frontButtonBack;
                const uint8_t confirm = useReader ? SETTINGS.readerFrontButtonConfirm : SETTINGS.frontButtonConfirm;
                const uint8_t left = useReader ? SETTINGS.readerFrontButtonLeft : SETTINGS.frontButtonLeft;
                const uint8_t right = useReader ? SETTINGS.readerFrontButtonRight : SETTINGS.frontButtonRight;
                const uint8_t expected[] = {back, confirm, swap ? right : left, swap ? left : right};
                const auto labels = input.mapLabels("Back", "Confirm", "Up", "Down");
                const char* physicalLabels[] = {labels.btn1, labels.btn2, labels.btn3, labels.btn4};
                constexpr const char* names[] = {"Back", "Confirm", "Up", "Down"};
                constexpr B logical[] = {B::Back, B::Confirm, B::Left, B::Right};
                for (size_t i = 0; i < 4; ++i) {
                  if (std::strcmp(physicalLabels[expected[i]], names[i]) != 0) fail("Menu label rotation mismatch");
                  for (const bool pressed : {true, false}) {
                    edge(expected[i], pressed);
                    for (size_t j = 0; j < 4; ++j) {
                      const bool actual = pressed ? input.wasPressed(logical[j]) : input.wasReleased(logical[j]);
                      if (actual != (i == j)) fail("Menu action disagrees with its physical hint");
                      ++checks;
                    }
                  }
                }
                const bool landscape =
                    rotation == GfxRenderer::LandscapeClockwise || rotation == GfxRenderer::LandscapeCounterClockwise;
                const bool horizontalSide = deviceUsesHorizontalSideButtonsForMenus(gpio);
                if ((input.menuButton(B::Up) == B::Left) != (horizontalSide || landscape))
                  fail("Front menu Up/Down roles changed on rotation");
                const bool sideSwap = rotation == GfxRenderer::PortraitInverted ||
                                      rotation == (horizontalSide ? GfxRenderer::LandscapeCounterClockwise
                                                                  : GfxRenderer::LandscapeClockwise);
                for (const B direction : {B::Up, B::Down}) {
                  const bool physicalUp = (direction == B::Up) != sideSwap;
                  edge(physicalUp ? HalGPIO::BTN_UP : HalGPIO::BTN_DOWN, true);
                  if (!input.wasPressed(direction)) fail("Side menu press did not rotate");
                  edge(physicalUp ? HalGPIO::BTN_UP : HalGPIO::BTN_DOWN, false);
                  if (!input.wasReleased(direction)) fail("Side menu release did not rotate");
                  edge(physicalUp ? HalGPIO::BTN_UP : HalGPIO::BTN_DOWN, true);
                  input.suppressNextSideRelease(direction);
                  edge(physicalUp ? HalGPIO::BTN_UP : HalGPIO::BTN_DOWN, false);
                  if (input.wasReleased(direction)) fail("Rotated side-button release escaped suppression");
                  checks += 2;
                }
                // Returning from a menu must restore the existing reader preference.
                renderer.setOrientation(static_cast<GfxRenderer::Orientation>(rotation));
                input.setMenuMode(false);
                SETTINGS.orientation = rotation;
                const bool readerSideSwap = reader && sideAware && rotation != GfxRenderer::Portrait;
                edge(readerSideSwap ? HalGPIO::BTN_DOWN : HalGPIO::BTN_UP, true);
                if (!input.wasPressed(B::Up)) fail("Reader side-button preference changed");
                edge(readerSideSwap ? HalGPIO::BTN_DOWN : HalGPIO::BTN_UP, false);
                if (!input.wasReleased(B::Up)) fail("Reader side-button release changed");
                checks += 2;
                const auto pageLabels = input.mapLabels("Back", "Confirm", "Previous", "Next");
                const char* pagePhysical[] = {pageLabels.btn1, pageLabels.btn2, pageLabels.btn3, pageLabels.btn4};
                uint8_t pageLeft = left;
                if (reader && aware == C::FRONT_ORIENTATION_AWARE_ALL_BUTTONS &&
                    rotation == GfxRenderer::PortraitInverted) {
                  constexpr uint8_t inverted[] = {3, 2, 1, 0};
                  pageLeft = inverted[left];
                } else if (reader && aware != C::FRONT_ORIENTATION_AWARE_OFF &&
                           (landscape || rotation == GfxRenderer::PortraitInverted)) {
                  pageLeft = right;
                }
                if (std::strcmp(pagePhysical[pageLeft], "Previous") != 0) fail("Reader page-turn preference changed");
                ++checks;
              }
            }
          }
        }
      }
    }
    // Quick Actions is embedded in all three readers rather than pushed as an activity.
    SETTINGS.frontButtonOrientationAware = C::FRONT_ORIENTATION_AWARE_OFF;
    SETTINGS.readerFrontButtonsEnabled = false;
    SETTINGS.sideButtonOrientationAware = false;
    SETTINGS.frontButtonBack = HalGPIO::BTN_BACK;
    SETTINGS.frontButtonConfirm = HalGPIO::BTN_CONFIRM;
    SETTINGS.frontButtonLeft = HalGPIO::BTN_LEFT;
    SETTINGS.frontButtonRight = HalGPIO::BTN_RIGHT;
    SETTINGS.orientation = C::LANDSCAPE_CCW;
    renderer.setOrientation(GfxRenderer::LandscapeCounterClockwise);
    SETTINGS.quickActionSlots[0] = C::FORCE_REFRESH;
    SETTINGS.quickActionSlots[1] = C::LIBRARY;
    input.setReaderMode(true);
    const auto popupCheck = [&](auto& reader) {
      auto& popup = ReaderMenuOrientationSmokeTest::popup(reader);
      input.setMenuMode(reader.usesMenuButtonOrientation());
      if (input.isMenuMode()) fail("Reader unexpectedly uses menu mapping before popup");
      if (!reader.handleShortcutAction(C::QUICK_ACTIONS)) fail("Cannot open reader Quick Actions");
      input.setMenuMode(reader.usesMenuButtonOrientation());
      if (!input.isMenuMode()) fail("Embedded reader popup did not request menu mapping");
      popup.processRender(renderer, input);
      const int initial = popup.simulatorSelectedIndex();
      edge(HalGPIO::BTN_LEFT, true);
      popup.handleInput(input, [] {});
      edge(HalGPIO::BTN_LEFT, false);
      const bool nextReleased = input.wasReleased(B::Right);
      popup.handleInput(input, [] {});
      if (popup.simulatorSelectedIndex() != initial + 1)
        fail("Popup lower button did not move down (%d -> %d, mapped release=%d)", initial,
             popup.simulatorSelectedIndex(), nextReleased);
      edge(HalGPIO::BTN_RIGHT, true);
      popup.handleInput(input, [] {});
      edge(HalGPIO::BTN_RIGHT, false);
      popup.handleInput(input, [] {});
      if (popup.simulatorSelectedIndex() != initial) fail("Popup upper button did not move up");
      const bool oppositeEdges = deviceUsesHorizontalSideButtonsForMenus(gpio);
      const uint8_t bottom = oppositeEdges ? HalGPIO::BTN_UP : HalGPIO::BTN_DOWN;
      const uint8_t top = oppositeEdges ? HalGPIO::BTN_DOWN : HalGPIO::BTN_UP;
      for (const bool pressed : {true, false}) {
        edge(bottom, pressed);
        popup.handleInput(input, [] {});
      }
      if (popup.simulatorSelectedIndex() != initial + 1) fail("Popup bottom side button did not move down");
      for (const bool pressed : {true, false}) {
        edge(top, pressed);
        popup.handleInput(input, [] {});
      }
      if (popup.simulatorSelectedIndex() != initial) fail("Popup top side button did not move up");
      edge(HalGPIO::BTN_BACK, true);
      popup.handleInput(input, [] {});
      edge(HalGPIO::BTN_BACK, false);
      popup.handleInput(input, [] {});
      input.setMenuMode(reader.usesMenuButtonOrientation());
      if (input.isMenuMode()) fail("Closing reader popup did not restore page mapping");
      input.update();
      checks += 6;
    };
    {
      EpubReaderActivity reader(renderer, input, nullptr, {}, 0);
      popupCheck(reader);
    }
    {
      TxtReaderActivity reader(renderer, input, nullptr, 0);
      popupCheck(reader);
    }
    // Suggestions must ignore page-turn assignments, including swapped or disabled reader keys.
    std::filesystem::create_directories("fs_/menu-end");
    for (const char* name : {"a.epub", "b.epub", "c.epub"}) {
      const auto path = std::filesystem::path("fs_/menu-end") / name;
      FILE* file = std::fopen(path.c_str(), "wb");
      if (!file) fail("Cannot create end-menu fixture");
      std::fclose(file);
    }
    for (const auto orientation : {GfxRenderer::LandscapeClockwise, GfxRenderer::LandscapeCounterClockwise}) {
      renderer.setOrientation(orientation);
      SETTINGS.orientation = orientation;
      input.setMenuMode(true);
      const bool ccw = orientation == GfxRenderer::LandscapeCounterClockwise;
      const bool oppositeEdges = deviceUsesHorizontalSideButtonsForMenus(gpio);
      const bool swap = oppositeEdges ? ccw : !ccw;
      const uint8_t bottom = swap ? HalGPIO::BTN_UP : HalGPIO::BTN_DOWN;
      const uint8_t top = swap ? HalGPIO::BTN_DOWN : HalGPIO::BTN_UP;
      for (const bool aware : {false, true}) {
        SETTINGS.sideButtonOrientationAware = aware;
        for (const auto actions : {std::pair{C::PREVIOUS_PAGE, C::PAGE_TURN}, std::pair{C::PAGE_TURN, C::PREVIOUS_PAGE},
                                   std::pair{C::IGNORE, C::IGNORE}, std::pair{C::LIBRARY, C::FORCE_REFRESH}}) {
          SETTINGS.sideButtonUpShort = actions.first;
          SETTINGS.sideButtonDownShort = actions.second;
          EndOfBookOptions suggestions(renderer);
          suggestions.loadOnce("/menu-end/a.epub");
          if (!suggestions.menuActive()) fail("End-menu fixture has no suggestions");
          suggestions.render(renderer, input);
          const auto tap = [&](const uint8_t button, std::string* path = nullptr) {
            edge(button, true);
            suggestions.handleMenuInput(input, path);
            edge(button, false);
            return suggestions.handleMenuInput(input, path);
          };
          if (tap(bottom) != EndOfBookOptions::Action::Redraw) fail("Bottom side key did not move suggestions");
          std::string selected;
          if (tap(SETTINGS.frontButtonConfirm, &selected) != EndOfBookOptions::Action::OpenBook ||
              selected != "/menu-end/c.epub")
            fail("Bottom side key did not select the next suggestion");
          if (tap(top) != EndOfBookOptions::Action::Redraw) fail("Top side key did not move suggestions");
          if (tap(SETTINGS.frontButtonConfirm, &selected) != EndOfBookOptions::Action::OpenBook ||
              selected != "/menu-end/b.epub")
            fail("Top side key did not select the previous suggestion");
          checks += 4;
        }
      }
    }
    smokeFromJson(original.as<JsonVariantConst>());
    input.setReaderMode(false);
    input.setMenuMode(true);
    SETTINGS.frontButtonOrientationAware = C::FRONT_ORIENTATION_AWARE_OFF;
    for (const auto mode : {C::MENU_NAV_CLASSIC, C::MENU_NAV_DIRECTIONAL}) {
      SETTINGS.menuNavigation = mode;
      for (const auto orientation : {GfxRenderer::LandscapeClockwise, GfxRenderer::LandscapeCounterClockwise}) {
        renderer.setOrientation(orientation);
        SETTINGS.orientation = orientation;
        input.setMenuMode(true);
        SettingsActivity menu(renderer, input);
        menu.onEnter();
        menu.render(std::move(lock));
        const auto tapPhysical = [&](const uint8_t physical) {
          edge(physical, true);
          menu.loop();
          edge(physical, false);
          menu.loop();
        };
        const bool oppositeEdges = deviceUsesHorizontalSideButtonsForMenus(gpio);
        const bool ccw = orientation == GfxRenderer::LandscapeCounterClockwise;
        const uint8_t frontNext = ccw ? SETTINGS.frontButtonLeft : SETTINGS.frontButtonRight;
        const uint8_t frontPrevious = ccw ? SETTINGS.frontButtonRight : SETTINGS.frontButtonLeft;
        const int category = menu.simulatorCategoryIndex();
        tapPhysical(frontNext);
        tapPhysical(frontNext);
        if (menu.simulatorSelectedIndex() != 2 || menu.simulatorCategoryIndex() != category)
          fail("Front Down changed tabs instead of moving rows");
        tapPhysical(frontPrevious);
        if (menu.simulatorSelectedIndex() != 1 || menu.simulatorCategoryIndex() != category)
          fail("Front Up changed tabs instead of moving rows");
        if (oppositeEdges) {
          if (input.menuButton(B::Up) != B::Left) fail("Front hints must remain Up/Down in landscape");
          const uint8_t bottom = ccw ? HalGPIO::BTN_UP : HalGPIO::BTN_DOWN;
          const uint8_t top = ccw ? HalGPIO::BTN_DOWN : HalGPIO::BTN_UP;
          tapPhysical(bottom);
          if (mode == C::MENU_NAV_DIRECTIONAL) {
            if (menu.simulatorCategoryIndex() == category) fail("Bottom side button did not advance Settings tabs");
          } else if (menu.simulatorSelectedIndex() != 2 || menu.simulatorCategoryIndex() != category) {
            fail("Classic side tap did not move down a row");
          }
          tapPhysical(top);
          if (menu.simulatorSelectedIndex() != 1 || menu.simulatorCategoryIndex() != category)
            fail("Top side button did not restore Settings selection");
          gpio.beginFrame();
          input.update();
          input.simulatorInjectPress(B::Down);
          menu.loop();
          input.simulatorClearInputFrame();
          delay(510);
          menu.loop();
          const int heldCategory = menu.simulatorCategoryIndex();
          if (heldCategory == category) fail("Held side button did not advance Settings tabs");
          input.simulatorInjectRelease(B::Down);
          menu.loop();
          input.simulatorClearInputFrame();
          if (menu.simulatorCategoryIndex() != heldCategory) fail("Side hold release changed an extra tab");
          tapPhysical(top);
          if (mode == C::MENU_NAV_DIRECTIONAL && menu.simulatorCategoryIndex() != category)
            fail("Previous side key did not restore Settings tab after hold");
          checks += 5;
        }
        checks += 2;
        menu.render(std::move(lock));
        captureStatusBarScreen((std::string("menu-") + (mode == C::MENU_NAV_CLASSIC ? "classic-" : "directional-") +
                                (orientation == GfxRenderer::LandscapeClockwise ? "cw" : "ccw"))
                                   .c_str());
        menu.onExit();
        renderer.setOrientation(orientation);
        input.setMenuMode(true);
        EpubReaderDrawerActivity drawer(renderer, input, {}, nullptr, 0.0f, 0, 0, false, false, false, false, false,
                                        false, false, false, true, true, 0, 0, 5, false);
        drawer.onEnter();
        drawer.render(std::move(lock));
        const auto tapDrawer = [&](const uint8_t physical) {
          edge(physical, true);
          drawer.loop();
          edge(physical, false);
          drawer.loop();
        };
        const auto initialTab = drawer.simulatorState().tab;
        if (input.hasTouchHardware()) {
          tapDrawer(SETTINGS.frontButtonConfirm);
          if (drawer.simulatorState().tab != initialTab || drawer.simulatorState().pane != ReaderDrawerPane::ReaderFont)
            fail("Confirm did not activate the selected touch drawer row");
          const auto nextTab = adjacentReaderDrawerTab(initialTab, true);
          const int tabX = (static_cast<int>(nextTab) * 2 + 1) * renderer.getScreenWidth() /
                           (2 * static_cast<int>(READER_DRAWER_TAB_COUNT));
          const int tabY = renderer.getScreenHeight() - 28;
          input.simulatorInjectTouchDown(tabX, tabY);
          drawer.loop();
          input.simulatorClearInputFrame();
          input.simulatorInjectTouchRelease(tabX, tabY);
          drawer.loop();
          input.simulatorClearInputFrame();
          if (drawer.simulatorState().tab != nextTab) fail("Touch could not navigate reader tabs");
        } else {
          tapDrawer(SETTINGS.frontButtonConfirm);
          if (drawer.simulatorState().tab == initialTab) fail("Confirm can no longer navigate reader tabs");
        }
        const auto tab = drawer.simulatorState().tab;
        if (input.hasTouchHardware()) {
          tapDrawer(frontNext);
        } else {
          tapDrawer(frontNext);  // Focus the first row from the tab band.
          tapDrawer(frontNext);
        }
        if (drawer.simulatorState().selectedIndex != 1 || drawer.simulatorState().tab != tab)
          fail("Reader front Down changed tabs instead of moving rows");
        tapDrawer(frontPrevious);
        if (drawer.simulatorState().selectedIndex != 0 || drawer.simulatorState().tab != tab)
          fail("Reader front Up changed tabs instead of moving rows");
        if (oppositeEdges) {
          tapDrawer(ccw ? HalGPIO::BTN_UP : HalGPIO::BTN_DOWN);
          if (mode == C::MENU_NAV_DIRECTIONAL) {
            if (drawer.simulatorState().tab != adjacentReaderDrawerTab(tab, true))
              fail("Reader bottom side button did not advance tabs");
          } else if (drawer.simulatorState().selectedIndex != 1 || drawer.simulatorState().tab != tab) {
            fail("Classic reader side tap did not move down a row");
          }
          tapDrawer(ccw ? HalGPIO::BTN_DOWN : HalGPIO::BTN_UP);
          if (drawer.simulatorState().selectedIndex != 0 || drawer.simulatorState().tab != tab)
            fail("Reader top side button did not restore selection");
          if (mode == C::MENU_NAV_DIRECTIONAL) {
            gpio.beginFrame();
            input.update();
            input.simulatorInjectPress(B::Down);
            drawer.loop();
            input.simulatorClearInputFrame();
            delay(510);
            drawer.loop();
            const auto heldTab = drawer.simulatorState().tab;
            if (heldTab != adjacentReaderDrawerTab(tab, true)) fail("Held reader side button did not advance tabs");
            input.simulatorInjectRelease(B::Down);
            drawer.loop();
            input.simulatorClearInputFrame();
            if (drawer.simulatorState().tab != heldTab) fail("Reader side hold release changed an extra tab");
            tapDrawer(ccw ? HalGPIO::BTN_DOWN : HalGPIO::BTN_UP);
            if (drawer.simulatorState().tab != tab) fail("Reader previous side key did not restore tab after hold");
            checks += 3;
          }
          checks += 2;
        }
        checks += 3;
        drawer.render(std::move(lock));
        captureStatusBarScreen((std::string("reader-menu-") +
                                (mode == C::MENU_NAV_CLASSIC ? "classic-" : "directional-") + (ccw ? "ccw" : "cw"))
                                   .c_str());
        drawer.onExit();
      }
    }
    // Slider value direction is independent of menu row direction and reader preferences.
    smokeFromJson(original.as<JsonVariantConst>());
    SETTINGS.frontButtonBack = HalGPIO::BTN_BACK;
    SETTINGS.frontButtonConfirm = HalGPIO::BTN_CONFIRM;
    SETTINGS.frontButtonLeft = HalGPIO::BTN_LEFT;
    SETTINGS.frontButtonRight = HalGPIO::BTN_RIGHT;
    SETTINGS.readerFrontButtonsEnabled = false;
    for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise,
                                   GfxRenderer::PortraitInverted, GfxRenderer::LandscapeCounterClockwise}) {
      renderer.setOrientation(orientation);
      const bool oppositeEdges = deviceUsesHorizontalSideButtonsForMenus(gpio);
      const bool upIncreases =
          oppositeEdges
              ? (orientation == GfxRenderer::LandscapeClockwise || orientation == GfxRenderer::PortraitInverted)
              : (orientation == GfxRenderer::Portrait || orientation == GfxRenderer::LandscapeClockwise);
      const uint8_t increase = upIncreases ? HalGPIO::BTN_UP : HalGPIO::BTN_DOWN;
      const uint8_t decrease = upIncreases ? HalGPIO::BTN_DOWN : HalGPIO::BTN_UP;
      for (const bool aware : {false, true}) {
        SETTINGS.sideButtonOrientationAware = aware;
        SETTINGS.frontButtonOrientationAware =
            aware ? C::FRONT_ORIENTATION_AWARE_ALL_BUTTONS : C::FRONT_ORIENTATION_AWARE_OFF;
        SETTINGS.orientation = (orientation + 1) % 4;  // The menu's actual orientation owns slider input.
        input.setMenuMode(true);
        const auto tap = [&](auto& slider, const uint8_t physical) {
          edge(physical, true);
          slider.loop();
          edge(physical, false);
          slider.loop();
        };
        const auto checkDirections = [&](auto& slider, const bool checkHold = false) {
          const int before = SliderOrientationSmokeTest::value(slider);
          tap(slider, increase);
          const int raised = SliderOrientationSmokeTest::value(slider);
          if (raised <= before) fail("Upper/right slider button did not increase (orientation=%d)", orientation);
          tap(slider, decrease);
          if (SliderOrientationSmokeTest::value(slider) >= raised)
            fail("Lower/left slider button did not decrease (orientation=%d)", orientation);
          checks += 2;
          if (checkHold) {
            // SDL-pushed edges do not update SDL's held-key state; use the simulator hold API.
            gpio.beginFrame();
            input.update();
            const auto button = input.sliderIncreaseButton();
            input.simulatorInjectPress(button);
            slider.loop();
            input.simulatorClearInputFrame();
            const int pressedValue = SliderOrientationSmokeTest::value(slider);
            delay(510);
            slider.loop();
            const int heldValue = SliderOrientationSmokeTest::value(slider);
            if (heldValue <= pressedValue) fail("Held upper slider button did not repeat upward");
            input.simulatorInjectRelease(button);
            slider.loop();
            input.simulatorClearInputFrame();
            if (SliderOrientationSmokeTest::value(slider) != heldValue) fail("Slider hold release added a step");
            checks += 2;
          }
        };
        input.setReaderMode(false);
        IntervalSelectionActivity interval(renderer, input, "SliderOrientation", StrId::STR_LINE_SPACING, 100, 50, 200,
                                           1, 5);
        interval.onEnter();
        // Theme hint drawing temporarily switches the renderer to portrait.
        renderer.setOrientation(GfxRenderer::Portrait);
        checkDirections(interval, true);
        renderer.setOrientation(orientation);
        interval.render(std::move(lock));
        if (!aware) captureStatusBarScreen(("slider-settings-" + std::to_string(orientation)).c_str());
        interval.onExit();
        // Touch percent selection uses a keypad, and touch reader sliders route their own UI events.
        if (input.hasTouchHardware()) continue;
        input.setReaderMode(true);
        EpubReaderPercentSelectionActivity percentSlider(renderer, input, 50.0f);
        percentSlider.onEnter();
        checkDirections(percentSlider);
        if (!aware) {
          percentSlider.render(std::move(lock));
          captureStatusBarScreen(("slider-percent-" + std::to_string(orientation)).c_str());
          SliderOrientationSmokeTest::enterKeypad(percentSlider);
          percentSlider.render(std::move(lock));
          captureStatusBarScreen(("keypad-percent-" + std::to_string(orientation)).c_str());
        }
        percentSlider.onExit();
        EpubReaderPercentSelectionActivity stableSlider(renderer, input, uint32_t{50}, uint32_t{100});
        stableSlider.onEnter();
        checkDirections(stableSlider);
        if (!aware) {
          const bool swapFront =
              orientation == GfxRenderer::PortraitInverted || orientation == GfxRenderer::LandscapeCounterClockwise;
          const uint8_t frontDecrease = swapFront ? SETTINGS.frontButtonRight : SETTINGS.frontButtonLeft;
          const uint8_t frontIncrease = swapFront ? SETTINGS.frontButtonLeft : SETTINGS.frontButtonRight;
          const int stableBefore = SliderOrientationSmokeTest::value(stableSlider);
          tap(stableSlider, frontDecrease);
          if (SliderOrientationSmokeTest::value(stableSlider) != stableBefore - 1)
            fail("Stable page front Left did not decrease by one page");
          tap(stableSlider, frontIncrease);
          if (SliderOrientationSmokeTest::value(stableSlider) != stableBefore)
            fail("Stable page front Right did not increase by one page");
          checks += 2;
          stableSlider.render(std::move(lock));
          captureStatusBarScreen(("slider-stable-page-" + std::to_string(orientation)).c_str());
          SliderOrientationSmokeTest::enterKeypad(stableSlider);
          stableSlider.render(std::move(lock));
          captureStatusBarScreen(("keypad-stable-page-" + std::to_string(orientation)).c_str());
        }
        stableSlider.onExit();
        EpubReaderDrawerActivity drawer(renderer, input, {}, nullptr, 50.0f, 0, 0, false, false, false, false, false,
                                        false, false, false, true, true, 0, 0, 30, false);
        drawer.onEnter();
        for (const auto pane :
             {ReaderDrawerPane::Spacing, ReaderDrawerPane::Margins, ReaderDrawerPane::CharacterSpacing,
              ReaderDrawerPane::AutoPageTurn, ReaderDrawerPane::Percent}) {
          for (const uint8_t focus : {0, 1}) {
            if (focus && pane != ReaderDrawerPane::Spacing && pane != ReaderDrawerPane::Margins) continue;
            SliderOrientationSmokeTest::open(drawer, pane, focus);
            if (focus == 0 && (pane == ReaderDrawerPane::Spacing || pane == ReaderDrawerPane::Margins)) {
              const bool swap = orientation == GfxRenderer::PortraitInverted ||
                                orientation == (oppositeEdges ? GfxRenderer::LandscapeCounterClockwise
                                                              : GfxRenderer::LandscapeClockwise);
              tap(drawer, swap ? HalGPIO::BTN_UP : HalGPIO::BTN_DOWN);
              if (SliderOrientationSmokeTest::focus(drawer) != 1) fail("Slider row selection lost its Down control");
              tap(drawer, swap ? HalGPIO::BTN_DOWN : HalGPIO::BTN_UP);
              if (SliderOrientationSmokeTest::focus(drawer) != 0) fail("Slider row selection lost its Up control");
              checks += 2;
            }
            if (pane != ReaderDrawerPane::Percent && pane != ReaderDrawerPane::AutoPageTurn)
              tap(drawer, SETTINGS.frontButtonConfirm);  // Enter value editing through the real loop.
            checkDirections(drawer, pane == ReaderDrawerPane::Spacing && focus == 0);
            if (!aware && pane == ReaderDrawerPane::Spacing && focus == 0) {
              drawer.render(std::move(lock));
              captureStatusBarScreen(("slider-reader-line-height-" + std::to_string(orientation)).c_str());
            }
          }
        }
        drawer.onExit();
      }
    }
    smokeFromJson(original.as<JsonVariantConst>());
    renderer.setOrientation(savedOrientation);
    ButtonNavigator::setMappedInputManager(mappedInputManager);
    gpio.beginFrame();
    LOG_INF("SMOKE", "Verified %s side-button layout in menus and embedded reader popups",
            deviceUsesHorizontalSideButtonsForMenus(gpio) ? "opposite-edge" : "stacked");
    LOG_INF("SMOKE", "Menu orientation labels/actions and reader preferences passed (%u checks)",
            static_cast<unsigned>(checks));
  }

  static void verifyRotateShortcutPickers() {
    JsonDocument original;
    SETTINGS.toJson(original);
    SETTINGS.menuNavigation = CrossPointSettings::MENU_NAV_DIRECTIONAL;
    {
      std::fill(std::begin(SETTINGS.quickActionSlots), std::end(SETTINGS.quickActionSlots), CrossPointSettings::IGNORE);
      RenderLock lock;
      QuickActionsActivity editor(renderer, mappedInputManager);
      editor.onEnter();
      const auto press = [&](MappedInputManager::Button button) {
        mappedInputManager.simulatorInjectPress(button);
        editor.loop();
        mappedInputManager.simulatorClearInputFrame();
        mappedInputManager.simulatorInjectRelease(button);
        editor.loop();
        mappedInputManager.simulatorClearInputFrame();
        mappedInputManager.update();
      };
      const auto down = mappedInputManager.menuButton(MappedInputManager::Button::Down);
      press(down);
      press(MappedInputManager::Button::Confirm);
      bool found = false;
      for (const auto action : QuickActions::shortcutActionOrder) {
        if (!QuickActions::isQuickActionSlotActionAvailable(action)) continue;
        if (action == CrossPointSettings::ROTATE_FLIP) {
          found = true;
          break;
        }
        press(down);
      }
      if (!found) fail("Rotate Page 180 missing from Quick Action slots");
      editor.render(std::move(lock));
      captureStatusBarScreen("rotate-quick-action-picker");
      press(MappedInputManager::Button::Confirm);
      editor.render(std::move(lock));
      captureStatusBarScreen("rotate-quick-action-assigned");
      // The overview starts on Shortcut; move past all five slots to Save.
      for (int i = 0; i < 6; ++i) press(down);
      press(MappedInputManager::Button::Confirm);
      editor.onExit();
      if (SETTINGS.quickActionSlots[0] != CrossPointSettings::ROTATE_FLIP)
        fail("Quick Action picker did not save Rotate Page 180");
      JsonDocument saved;
      SETTINGS.toJson(saved);
      SETTINGS.quickActionSlots[0] = CrossPointSettings::IGNORE;
      smokeFromJson(saved.as<JsonVariantConst>());
      if (SETTINGS.quickActionSlots[0] != CrossPointSettings::ROTATE_FLIP)
        fail("Rotate Page 180 Quick Action did not survive reload");
    }
    const auto all = getSettingsList();
    const auto controls = buildControlsSettingsParentList(all);
    const auto verify = [&](const SettingInfo& setting, const uint8_t raw) {
      const auto choice = std::find(setting.enumRawValues.begin(), setting.enumRawValues.end(), raw);
      if (choice == setting.enumRawValues.end() ||
          std::count(setting.enumRawValues.begin(), setting.enumRawValues.end(), raw) != 1 ||
          sideButtonOptionLabel(setting, static_cast<uint8_t>(choice - setting.enumRawValues.begin())) !=
              tr(STR_ROTATE_FLIP))
        fail("Rotate Page 180 missing, duplicated, or mislabeled: %s", setting.key);
      SETTINGS.*setting.valuePtr = raw;
      JsonDocument saved;
      SETTINGS.toJson(saved);
      SETTINGS.*setting.valuePtr = 255;
      smokeFromJson(saved.as<JsonVariantConst>());
      if (SETTINGS.*setting.valuePtr != raw) fail("Rotate Page 180 did not reload: %s", setting.key);
    };
    // Home uses the same shared catalog on hardware with a Home key.
    const auto home = buildHomeButtonActionSetting(StrId::STR_HOME_BUTTON_TAP, &CrossPointSettings::homeButtonTapAction,
                                                   "homeButtonTapAction");
    const auto homeChoice =
        std::find(home.enumRawValues.begin(), home.enumRawValues.end(), CrossPointSettings::ROTATE_FLIP);
    if (homeChoice == home.enumRawValues.end() ||
        sideButtonOptionLabel(home, homeChoice - home.enumRawValues.begin()) != tr(STR_ROTATE_FLIP))
      fail("Home catalog is missing Rotate Page 180");
    for (const auto submenu : {SettingAction::ControlsPowerButton, SettingAction::ControlsFrontButtons,
                               SettingAction::ControlsSideButtons, SettingAction::ControlsHomeButton}) {
      const auto parent = std::find_if(controls.begin(), controls.end(),
                                       [submenu](const SettingInfo& s) { return s.action == submenu; });
      if (parent == controls.end()) continue;
      const auto rows = submenu == SettingAction::ControlsPowerButton    ? buildControlsPowerSettingsList(all)
                        : submenu == SettingAction::ControlsFrontButtons ? buildControlsFrontButtonSettingsList(all)
                        : submenu == SettingAction::ControlsHomeButton   ? buildControlsHomeButtonSettingsList(all)
                                                                         : buildControlsSideButtonSettingsList(all);
      for (size_t row = 0; row < rows.size(); ++row) {
        const auto& setting = rows[row];
        const auto trigger = QuickActions::triggerForSetting(setting.valuePtr);
        if (trigger == QuickActions::Trigger::None) continue;
        const bool chord = trigger == QuickActions::Trigger::PowerUp || trigger == QuickActions::Trigger::UpDown;
        const bool longPress = trigger == QuickActions::Trigger::LongBack || trigger == QuickActions::Trigger::LongMenu;
        const bool side =
            trigger == QuickActions::Trigger::SideUpShort || trigger == QuickActions::Trigger::SideUpLong ||
            trigger == QuickActions::Trigger::SideDownShort || trigger == QuickActions::Trigger::SideDownLong ||
            trigger == QuickActions::Trigger::FrontLeftLong || trigger == QuickActions::Trigger::FrontRightLong;
        const uint8_t raw = chord       ? CrossPointSettings::CHORD_ROTATE_FLIP
                            : longPress ? CrossPointSettings::LONG_MENU_ROTATE_FLIP
                            : side      ? CrossPointSettings::SIDE_ROTATE_FLIP
                                        : CrossPointSettings::ROTATE_FLIP;
        verify(setting, raw);
        const auto index =
            std::find(setting.enumRawValues.begin(), setting.enumRawValues.end(), raw) - setting.enumRawValues.begin();
        // Start on the preceding option, then select Rotate through the actual popup.
        SETTINGS.*setting.valuePtr = setting.enumRawValues[index - 1];
        RenderLock lock;
        SettingsActivity editor(renderer, mappedInputManager);
        editor.onEnter();
        const auto press = [&](MappedInputManager::Button button) {
          mappedInputManager.simulatorInjectRelease(button);
          editor.loop();
          mappedInputManager.simulatorClearInputFrame();
        };
        press(MappedInputManager::Button::Confirm);
        press(MappedInputManager::Button::Confirm);
        if (editor.simulatorCategoryIndex() != 2) fail("Cannot reach Controls");
        for (size_t i = 0; i <= static_cast<size_t>(parent - controls.begin()); ++i)
          press(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        press(MappedInputManager::Button::Confirm);
        if (editor.simulatorActiveSubmenu() != submenu) fail("Cannot enter shortcut submenu");
        for (size_t i = 0; editor.simulatorSelectedIndex() != static_cast<int>(row + 1) && i <= rows.size(); ++i)
          press(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        if (editor.simulatorSelectedIndex() != static_cast<int>(row + 1)) fail("Cannot reach shortcut row");
        editor.render(std::move(lock));
        press(MappedInputManager::Button::Confirm);
        press(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        editor.render(std::move(lock));
        captureStatusBarScreen((std::string("rotate-") + setting.key).c_str());
        mappedInputManager.simulatorInjectPress(MappedInputManager::Button::Confirm);
        editor.loop();
        mappedInputManager.simulatorClearInputFrame();
        press(MappedInputManager::Button::Confirm);
        if (SETTINGS.*setting.valuePtr != raw) fail("Picker did not select Rotate Page 180: %s", setting.key);
        editor.onExit();
        LOG_INF("SMOKE", "Rotate picker selected and captured: %s", setting.key);
      }
    }
    for (const bool textReader : {false, true}) {
      std::unique_ptr<Activity> reader;
      if (textReader)
        reader = std::make_unique<TxtReaderActivity>(renderer, mappedInputManager, nullptr, 0);
      else
        reader = std::make_unique<EpubReaderActivity>(renderer, mappedInputManager, nullptr,
                                                      EpubReaderActivity::BookReaderSettingsData{}, 0);
      if (!reader->handleShortcutAction(CrossPointSettings::QUICK_ACTIONS) || !reader->blocksGlobalInput())
        fail("Reader filtered out the configured Rotate Page 180 Quick Action");
      mappedInputManager.simulatorInjectRelease(MappedInputManager::Button::Back);
      reader->loop();
      mappedInputManager.simulatorClearInputFrame();
      if (reader->blocksGlobalInput()) fail("Could not dismiss Rotate Page 180 Quick Action popup");
      for (uint8_t orientation = 0; orientation < CrossPointSettings::ORIENTATION_COUNT; ++orientation) {
        SETTINGS.orientation = orientation;
        ReaderUtils::applyOrientation(renderer, orientation);
        // Chords use the typed overload; Home uses the raw-value overload.
        if (!reader->handleShortcutAction(CrossPointSettings::ROTATE_FLIP) ||
            SETTINGS.orientation != ReaderUtils::flippedOrientation(orientation) ||
            renderer.getOrientation() != ReaderUtils::toRendererOrientation(SETTINGS.orientation))
          fail("Typed Rotate shortcut failed");
        if (!reader->handleShortcutAction(static_cast<uint8_t>(CrossPointSettings::ROTATE_FLIP)) ||
            SETTINGS.orientation != orientation ||
            renderer.getOrientation() != ReaderUtils::toRendererOrientation(orientation))
          fail("Raw Rotate shortcut failed");
      }
    }
    smokeFromJson(original.as<JsonVariantConst>());
    ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);
    LOG_INF("SMOKE", "Simulator smoke test passed: Rotate Page 180 shortcut pickers and EPUB/TXT handlers");
  }

  static void verifyWifiTransmitPowerSettings() {
    JsonDocument original;
    SETTINGS.toJson(original);
    JsonDocument saved;
    SETTINGS.toJson(saved);
    const auto all = getSettingsList();
    const auto advanced = buildSystemAdvancedSettingsList(all);
    if (advanced.size() != 1 || advanced[0].valuePtr != &CrossPointSettings::wifiTransmitPower ||
        advanced[0].enumRawValues != std::vector<uint8_t>({0, 60, 34, 20, 8}))
      fail("Wi-Fi power menu does not expose the supported driver limits");

    for (const uint8_t power : WifiTransmitPower::TRANSMIT_POWER_LEVELS) {
      saved["wifiTransmitPower"] = power;
      if (!smokeFromJson(saved.as<JsonVariantConst>()) || SETTINGS.wifiTransmitPower != power ||
          WifiTransmitPower::getLimit() != power)
        fail("Wi-Fi transmit power did not survive JSON import");
      if (!SETTINGS.saveToFile()) fail("Cannot save Wi-Fi transmit power");
      SETTINGS.wifiTransmitPower = 255;
      WifiTransmitPower::setLimit(0);
      if (!smokeLoadSettings() || SETTINGS.wifiTransmitPower != power || WifiTransmitPower::getLimit() != power)
        fail("Wi-Fi transmit power did not survive a settings reload");
    }
    saved.remove("wifiTransmitPower");
    SETTINGS.wifiTransmitPower = 34;
    smokeFromJson(saved.as<JsonVariantConst>());
    if (SETTINGS.wifiTransmitPower != 0 || WifiTransmitPower::getLimit() != 0)
      fail("Old settings must leave Wi-Fi transmit power at Default");
    saved["wifiTransmitPower"] = 255;
    smokeFromJson(saved.as<JsonVariantConst>());
    if (SETTINGS.wifiTransmitPower != 0 || WifiTransmitPower::getLimit() != 0)
      fail("Invalid Wi-Fi transmit power did not fall back to Default");

    SETTINGS.menuNavigation = CrossPointSettings::MENU_NAV_DIRECTIONAL;
    RenderLock lock;
    applyRequestedTheme();
    SettingsActivity editor(renderer, mappedInputManager);
    editor.onEnter();
    const auto press = [&](MappedInputManager::Button button) {
      mappedInputManager.simulatorInjectRelease(button);
      editor.loop();
      mappedInputManager.simulatorClearInputFrame();
    };
    for (int i = 0; i < 3; ++i) press(MappedInputManager::Button::Confirm);
    if (editor.simulatorCategoryIndex() != 3) fail("Cannot reach System settings");
    const auto system = buildSystemSettingsParentList(all);
    const auto row = std::find_if(system.begin(), system.end(), [](const SettingInfo& setting) {
      return setting.action == SettingAction::SystemAdvanced;
    });
    if (row == system.end()) fail("Advanced settings submenu is missing");
    for (size_t i = 0; i <= static_cast<size_t>(row - system.begin()); ++i)
      press(mappedInputManager.menuButton(MappedInputManager::Button::Down));
    press(MappedInputManager::Button::Confirm);
    if (editor.simulatorActiveSubmenu() != SettingAction::SystemAdvanced) fail("Cannot open Advanced settings");
    editor.render(std::move(lock));
    captureStatusBarScreen("wifi-power-advanced");
    press(MappedInputManager::Button::Confirm);
    if (!editor.simulatorOptionPopupActive()) fail("Wi-Fi power picker did not open");
    editor.render(std::move(lock));
    captureStatusBarScreen("wifi-power-options");
    for (int i = 0; i < 2; ++i) press(mappedInputManager.menuButton(MappedInputManager::Button::Down));
    mappedInputManager.simulatorInjectPress(MappedInputManager::Button::Confirm);
    editor.loop();
    mappedInputManager.simulatorClearInputFrame();
    if (editor.simulatorOptionPopupActive() || SETTINGS.wifiTransmitPower != 34 || WifiTransmitPower::getLimit() != 34)
      fail("Wi-Fi power picker did not select 8.5 dBm");
    SETTINGS.wifiTransmitPower = 0;
    if (!smokeLoadSettings() || SETTINGS.wifiTransmitPower != 34)
      fail("Wi-Fi power picker did not persist its selection");
    editor.render(std::move(lock));
    captureStatusBarScreen("wifi-power-selected");
    editor.onExit();
    smokeFromJson(original.as<JsonVariantConst>());
    if (!SETTINGS.saveToFile()) fail("Cannot restore Wi-Fi power test settings");
    LOG_INF("SMOKE", "Simulator smoke test passed: Wi-Fi transmit power defaults, validation, persistence and picker");
  }

  static void verifyTiltPageTurnSettings() {
    // Device/web lists own their descriptors. Persistence visits the identical
    // catalog without retaining a global copy or depending on UI lifetimes.
    {
      auto first = getBaseSettingsList();
      const auto second = getBaseSettingsList();
      if (first.size() > getBaseSettingsCapacity()) fail("Settings capacity is too small");
      size_t index = 0;
      forEachBaseSetting([&](const SettingInfo& setting) {
        if (index >= second.size()) fail("Streamed catalog has extra descriptors");
        const auto& expected = second[index++];
        if (setting.nameId != expected.nameId || setting.type != expected.type ||
            setting.valuePtr != expected.valuePtr || setting.value16Ptr != expected.value16Ptr ||
            setting.stringOffset != expected.stringOffset || setting.stringMaxLen != expected.stringMaxLen ||
            setting.obfuscated != expected.obfuscated || setting.key != expected.key ||
            setting.enumValues != expected.enumValues || setting.enumRawValues != expected.enumRawValues ||
            setting.enumStringValues != expected.enumStringValues)
          fail("Streamed settings descriptor differs from owned catalog");
      });
      if (index != second.size()) fail("Streamed catalog is missing descriptors");
      first.front().enumRawValues.clear();
      if (second.front().enumRawValues.empty()) fail("Settings lists share mutable storage");
      JsonDocument saved;
      SETTINGS.toJson(saved);
      for (const auto& setting : second) {
        if (!setting.key || (!setting.valuePtr && !setting.value16Ptr && !setting.stringOffset)) continue;
        const std::string key = std::string(setting.key) + (setting.obfuscated ? "_obf" : "");
        if (saved[key].isNull()) fail("Persisted descriptor missing from settings JSON: %s", key.c_str());
      }
      const uint8_t originalTracking = SETTINGS.trackReadingStats;
      const uint8_t originalShortcut = SETTINGS.shortPwrBtn;
      SETTINGS.trackReadingStats = 0;
      SETTINGS.shortPwrBtn = CrossPointSettings::READING_STATS;
      JsonDocument disabled;
      SETTINGS.toJson(disabled);
      smokeFromJson(disabled.as<JsonVariantConst>());
      if (SETTINGS.shortPwrBtn != CrossPointSettings::READING_STATS)
        fail("Disabled stats tracking discarded a persisted shortcut");
      const auto hidden = getSettingsList();
      const auto power = std::find_if(hidden.begin(), hidden.end(),
                                      [](const SettingInfo& setting) { return settingKeyIs(setting, "shortPwrBtn"); });
      if (power == hidden.end() || std::find(power->enumRawValues.begin(), power->enumRawValues.end(),
                                             CrossPointSettings::READING_STATS) != power->enumRawValues.end())
        fail("Stats shortcut still offered while tracking is disabled");
      SETTINGS.trackReadingStats = originalTracking;
      SETTINGS.shortPwrBtn = originalShortcut;
      LOG_INF("SMOKE", "Settings catalog ownership and streamed persistence checks passed (%zu entries)", index);
    }
    JsonDocument original;
    SETTINGS.toJson(original);
    const auto all = getSettingsList();
    const auto controls = buildControlsSettingsParentList(all);
    const auto verifyRows = [](const std::vector<SettingInfo>& rows) {
      const auto direction = std::find_if(rows.begin(), rows.end(), [](const SettingInfo& setting) {
        return settingKeyIs(setting, "tiltPageTurnDirection");
      });
      const auto sensitivity = std::find_if(rows.begin(), rows.end(), [](const SettingInfo& setting) {
        return settingKeyIs(setting, "tiltSensitivity");
      });
      const auto nextOnly = std::find_if(rows.begin(), rows.end(), [](const SettingInfo& setting) {
        return settingKeyIs(setting, "tiltNextPageOnly");
      });
      if (!QuickActions::supportsTiltPageTurn()) {
        if (direction != rows.end() || sensitivity != rows.end() || nextOnly != rows.end())
          fail("Tilt settings exposed without a gyroscope");
        return;
      }
      if (direction == rows.end() || sensitivity == rows.end() || sensitivity != direction + 1 ||
          sensitivity->type != SettingType::ENUM || sensitivity->nameId != StrId::STR_TILT_SENSITIVITY ||
          sensitivity->valuePtr != &CrossPointSettings::tiltSensitivity ||
          sensitivity->enumValues != std::vector<StrId>({StrId::STR_SENSITIVITY_LOW, StrId::STR_SENSITIVITY_NORMAL,
                                                         StrId::STR_SENSITIVITY_HIGH}) ||
          std::count_if(rows.begin(), rows.end(),
                        [](const SettingInfo& setting) { return settingKeyIs(setting, "tiltSensitivity"); }) != 1 ||
          nextOnly == rows.end() || nextOnly != sensitivity + 1 || nextOnly->type != SettingType::TOGGLE ||
          nextOnly->nameId != StrId::STR_TILT_NEXT_PAGE_ONLY ||
          nextOnly->valuePtr != &CrossPointSettings::tiltNextPageOnly ||
          std::count_if(rows.begin(), rows.end(),
                        [](const SettingInfo& setting) { return settingKeyIs(setting, "tiltNextPageOnly"); }) != 1)
        fail("Tilt Next Page Only row order, binding, or availability mismatch");
    };
    verifyRows(all);
    verifyRows(controls);
    if (SETTINGS.tiltSensitivity != TiltSensitivity::NORMAL) fail("Tilt sensitivity must default to Normal");
    JsonDocument sensitivitySettings;
    SETTINGS.toJson(sensitivitySettings);
    for (const uint8_t sensitivity :
         {TiltSensitivity::LOW_SENSITIVITY, TiltSensitivity::NORMAL, TiltSensitivity::HIGH_SENSITIVITY}) {
      sensitivitySettings["tiltSensitivity"] = sensitivity;
      smokeFromJson(sensitivitySettings.as<JsonVariantConst>());
      if (SETTINGS.tiltSensitivity != sensitivity) fail("Tilt sensitivity JSON import changed a valid value");
      if (!SETTINGS.saveToFile()) fail("Cannot save tilt sensitivity");
      SETTINGS.tiltSensitivity = 255;
      if (!smokeLoadSettings() || SETTINGS.tiltSensitivity != sensitivity)
        fail("Tilt sensitivity did not survive disk reload");
    }
    sensitivitySettings.remove("tiltSensitivity");
    smokeFromJson(sensitivitySettings.as<JsonVariantConst>());
    if (SETTINGS.tiltSensitivity != TiltSensitivity::NORMAL) fail("Old settings must restore Normal tilt sensitivity");
    sensitivitySettings["tiltSensitivity"] = 255;
    SETTINGS.tiltSensitivity = TiltSensitivity::HIGH_SENSITIVITY;
    smokeFromJson(sensitivitySettings.as<JsonVariantConst>());
    if (SETTINGS.tiltSensitivity != TiltSensitivity::NORMAL) fail("Invalid tilt sensitivity must fall back to Normal");
    if (!QuickActions::supportsTiltPageTurn()) {
      SETTINGS.tiltPageTurn = 1;
      SETTINGS.tiltPageTurnDirection = 2;
      SETTINGS.tiltNextPageOnly = 1;
      if (!SETTINGS.saveToFile()) fail("Cannot save tilt settings without a gyroscope");
      SETTINGS.tiltPageTurn = 0;
      SETTINGS.tiltPageTurnDirection = 0;
      SETTINGS.tiltNextPageOnly = 0;
      if (!smokeLoadSettings() || SETTINGS.tiltPageTurn != 1 || SETTINGS.tiltPageTurnDirection != 2 ||
          SETTINGS.tiltNextPageOnly != 1)
        fail("Failed IMU probe lost saved tilt settings");
      smokeFromJson(original.as<JsonVariantConst>());
      if (!SETTINGS.saveToFile()) fail("Cannot restore tilt settings after persistence check");
      LOG_INF("SMOKE", "Simulator smoke test passed: tilt settings persist and remain hidden without a gyroscope");
      return;
    }
    if (SETTINGS.tiltNextPageOnly != 0) fail("Tilt Next Page Only must default to Off");

    SETTINGS.tiltNextPageOnly = 1;
    if (!SETTINGS.saveToFile()) fail("Cannot save tilt preference");
    SETTINGS.tiltNextPageOnly = 0;
    if (!smokeLoadSettings() || SETTINGS.tiltNextPageOnly != 1) fail("Tilt preference did not reload from disk");
    JsonDocument saved;
    SETTINGS.toJson(saved);
    SETTINGS.tiltNextPageOnly = 0;
    smokeFromJson(saved.as<JsonVariantConst>());
    if (SETTINGS.tiltNextPageOnly != 1) fail("Tilt preference did not survive JSON export/import");
    saved.remove("tiltNextPageOnly");
    smokeFromJson(saved.as<JsonVariantConst>());
    if (SETTINGS.tiltNextPageOnly != 0) fail("Old settings export must restore bidirectional tilt");
    saved["tiltNextPageOnly"] = 255;
    smokeFromJson(saved.as<JsonVariantConst>());
    if (SETTINGS.tiltNextPageOnly != 0) fail("Invalid tilt preference did not fall back to Off");

    // Activate the actual Controls row, then reload its saved value.
    SETTINGS.menuNavigation = CrossPointSettings::MENU_NAV_DIRECTIONAL;
    SETTINGS.tiltPageTurn = 1;
    RenderLock lock;
    SettingsActivity editor(renderer, mappedInputManager);
    editor.onEnter();
    const auto press = [&](MappedInputManager::Button button) {
      mappedInputManager.simulatorInjectRelease(button);
      editor.loop();
      mappedInputManager.simulatorClearInputFrame();
    };
    press(MappedInputManager::Button::Confirm);
    press(MappedInputManager::Button::Confirm);
    if (editor.simulatorCategoryIndex() != 2) fail("Cannot reach Controls for tilt preference");
    const auto row = std::find_if(controls.begin(), controls.end(),
                                  [](const SettingInfo& setting) { return settingKeyIs(setting, "tiltNextPageOnly"); });
    for (size_t i = 0; i <= static_cast<size_t>(row - controls.begin()); ++i)
      press(mappedInputManager.menuButton(MappedInputManager::Button::Down));
    editor.render(std::move(lock));
    captureStatusBarScreen("tilt-next-page-only-off");
    press(MappedInputManager::Button::Confirm);
    if (SETTINGS.tiltNextPageOnly != 1) fail("Controls row did not enable Next Page Only");
    editor.render(std::move(lock));
    captureStatusBarScreen("tilt-next-page-only-on");
    SETTINGS.tiltNextPageOnly = 0;
    if (!smokeLoadSettings() || SETTINGS.tiltNextPageOnly != 1) fail("Controls row did not persist tilt preference");
    // Exercise the real sensitivity picker and its persisted selection.
    press(mappedInputManager.menuButton(MappedInputManager::Button::Up));
    press(MappedInputManager::Button::Confirm);
    if (!editor.simulatorOptionPopupActive()) fail("Tilt sensitivity picker did not open");
    editor.render(std::move(lock));
    captureStatusBarScreen("tilt-sensitivity-options");
    press(mappedInputManager.menuButton(MappedInputManager::Button::Down));
    mappedInputManager.simulatorInjectPress(MappedInputManager::Button::Confirm);
    editor.loop();
    mappedInputManager.simulatorClearInputFrame();
    if (editor.simulatorOptionPopupActive() || SETTINGS.tiltSensitivity != TiltSensitivity::HIGH_SENSITIVITY)
      fail("Tilt sensitivity picker did not select High");
    editor.render(std::move(lock));
    captureStatusBarScreen("tilt-sensitivity-high");
    SETTINGS.tiltSensitivity = TiltSensitivity::NORMAL;
    if (!smokeLoadSettings() || SETTINGS.tiltSensitivity != TiltSensitivity::HIGH_SENSITIVITY)
      fail("Tilt sensitivity picker did not persist High");
    editor.onExit();
    smokeFromJson(original.as<JsonVariantConst>());
    if (!SETTINGS.saveToFile()) fail("Cannot restore tilt test settings");
    LOG_INF("SMOKE", "Simulator smoke test passed: tilt settings order, device toggle, disk and JSON persistence");
  }

  static void verifyReaderControlsSettings() {
    const auto all = getSettingsList();
    const auto controls = buildControlsSettingsParentList(all);
    if (hasSettingByName(all, StrId::STR_MENU_NAVIGATION) || hasSettingByName(controls, StrId::STR_MENU_NAVIGATION))
      fail("Menu navigation must be hidden on devices without front buttons");
    JsonDocument navigationOriginal;
    SETTINGS.toJson(navigationOriginal);
    SETTINGS.menuNavigation = CrossPointSettings::MENU_NAV_DIRECTIONAL;
    JsonDocument legacyNavigation;
    smokeFromJson(legacyNavigation.as<JsonVariantConst>());
    if (SETTINGS.menuNavigation != CrossPointSettings::MENU_NAV_DIRECTIONAL)
      fail("Missing menu navigation must preserve the Directional default");
    for (const uint8_t mode : {CrossPointSettings::MENU_NAV_DIRECTIONAL, CrossPointSettings::MENU_NAV_CLASSIC}) {
      SETTINGS.menuNavigation = mode;
      JsonDocument saved;
      SETTINGS.toJson(saved);
      if (saved["menuNavigation"].as<uint8_t>() != mode) fail("Menu navigation missing from settings JSON");
      SETTINGS.menuNavigation = 255;
      smokeFromJson(saved.as<JsonVariantConst>());
      if (SETTINGS.menuNavigation != mode) fail("Menu navigation JSON round trip failed");
    }
    SETTINGS.menuNavigation = CrossPointSettings::MENU_NAV_DIRECTIONAL;
    legacyNavigation["menuNavigation"] = 255;
    smokeFromJson(legacyNavigation.as<JsonVariantConst>());
    if (SETTINGS.menuNavigation != CrossPointSettings::MENU_NAV_DIRECTIONAL)
      fail("Invalid menu navigation must preserve the default");
    smokeFromJson(navigationOriginal.as<JsonVariantConst>());
    const auto gestures = buildControlsTapsGesturesSettingsList(all);
    if (gpio.hasTouch()) {
      if (hasSettingByName(all, StrId::STR_TOUCH_READER_CONTROLS)) fail("Retired touch setting still visible");
      if (gestures.size() < 3 || gestures[0].nameId != StrId::STR_NEXT_PAGE ||
          gestures[1].nameId != StrId::STR_PREV_PAGE)
        fail("Page gesture settings missing");
      JsonDocument beforeEditor;
      SETTINGS.toJson(beforeEditor);
      SETTINGS.disablePageTurnGestures = 1;
      RenderLock editorLock;
      SettingsActivity editor(renderer, mappedInputManager);
      editor.onEnter();
      const auto press = [&](MappedInputManager::Button button) {
        mappedInputManager.simulatorInjectRelease(button);
        editor.loop();
        mappedInputManager.simulatorClearInputFrame();
      };
      press(MappedInputManager::Button::Confirm);
      press(MappedInputManager::Button::Confirm);
      if (editor.simulatorCategoryIndex() != 2) fail("Cannot reach Controls settings");
      const auto gestureMenu = std::find_if(controls.begin(), controls.end(), [](const SettingInfo& setting) {
        return setting.action == SettingAction::ControlsTapsGestures;
      });
      if (gestureMenu == controls.end()) fail("Taps & Gestures submenu missing");
      for (size_t i = 0; i <= static_cast<size_t>(gestureMenu - controls.begin()); ++i) {
        press(mappedInputManager.menuButton(MappedInputManager::Button::Down));
      }
      press(MappedInputManager::Button::Confirm);
      if (editor.simulatorActiveSubmenu() != SettingAction::ControlsTapsGestures)
        fail("Cannot open Taps & Gestures settings");
      editor.render(std::move(editorLock));
      captureStatusBarScreen("page-gestures-disabled");
      press(MappedInputManager::Button::Confirm);
      if (editor.simulatorOptionPopupActive()) fail("Disabled page gesture opened picker");
      SETTINGS.disablePageTurnGestures = 0;
      editor.render(std::move(editorLock));
      captureStatusBarScreen("taps-and-gestures");
      press(MappedInputManager::Button::Confirm);
      if (!editor.simulatorOptionPopupActive()) fail("Enabled page gesture picker unavailable");
      press(MappedInputManager::Button::Back);
      const auto hold = std::find_if(gestures.begin(), gestures.end(), [](const SettingInfo& setting) {
        return setting.nameId == StrId::STR_WORD_HOLD_ACTION;
      });
      if (hold == gestures.end() || hold->enumValues.size() <= CrossPointSettings::WORD_HOLD_ASK ||
          hold->enumValues[CrossPointSettings::WORD_HOLD_ASK] != StrId::STR_ASK)
        fail("Missing Ask option for long-press text");
      for (int i = 0; i < std::distance(gestures.begin(), hold); ++i)
        press(mappedInputManager.menuButton(MappedInputManager::Button::Down));
      press(MappedInputManager::Button::Confirm);
      if (!editor.simulatorOptionPopupActive()) fail("Long-press text picker unavailable");
      editor.render(std::move(editorLock));
      captureStatusBarScreen("long-press-text-options");
      press(MappedInputManager::Button::Back);
      editor.simulatorOpenFrontButtons();
      editor.render(std::move(editorLock));
      captureStatusBarScreen("front-button-shortcuts");
      editor.onExit();
      smokeFromJson(beforeEditor.as<JsonVariantConst>());
    } else if (!gestures.empty()) {
      fail("Touch gestures exposed on a button-only device");
    }
    LOG_INF("SMOKE", "Reader touch device settings visibility and activation passed");
    const auto& base = getBaseSettingsList();
    const size_t expectedBaseSettingsCapacity = getBaseSettingsCapacity();
    if (base.size() != expectedBaseSettingsCapacity || base.capacity() < expectedBaseSettingsCapacity) {
      fail("Base settings allocation mismatch: size=%zu expected=%zu capacity=%zu", base.size(),
           expectedBaseSettingsCapacity, base.capacity());
    }
    const auto device = buildSystemDeviceSettingsList(all);
    if (device.size() < 3 || device[1].nameId != StrId::STR_TIME_TO_SLEEP ||
        device[2].nameId != StrId::STR_CUSTOM_BOOTSCREEN) {
      fail("Custom bootscreen setting order mismatch");
    }
    JsonDocument original;
    SETTINGS.toJson(original);
    for (const bool importingCrossPoint : {false, true}) {
      for (uint8_t spacing = 0; spacing <= CrossPointSettings::MAX_WORD_SPACING; ++spacing) {
        JsonDocument savedSpacing;
        savedSpacing["wordSpacing"] = spacing;
        smokeFromJson(savedSpacing.as<JsonVariantConst>(), importingCrossPoint);
        if (SETTINGS.wordSpacing != spacing) fail("OrbitInk word spacing changed during settings load");
      }
    }
    JsonDocument crossPointSpacing;
    crossPointSpacing["wordSpacing"] = 100;
    smokeFromJson(crossPointSpacing.as<JsonVariantConst>(), true);
    if (SETTINGS.wordSpacing != 0) fail("CrossPoint normal word spacing did not migrate to level 0");
    JsonDocument migratedSpacing;
    SETTINGS.toJson(migratedSpacing);
    SETTINGS.wordSpacing = 4;
    smokeFromJson(migratedSpacing.as<JsonVariantConst>());
    if (SETTINGS.wordSpacing != 0) fail("Migrated word spacing did not survive reload");
    smokeFromJson(original.as<JsonVariantConst>());
    for (uint8_t mode = 0; mode <= CrossPointSettings::PAGE_TURN_GESTURE_DISABLED; ++mode) {
      JsonDocument legacy;
      legacy["pageTurnGesture"] = mode;
      smokeFromJson(legacy.as<JsonVariantConst>());
      if (SETTINGS.pageTurnGesture != mode || SETTINGS.previousPageGesture != mode) {
        fail("Legacy page gesture migration mismatch");
      }
    }
    constexpr uint8_t importedGestures[] = {CrossPointSettings::TAP_AND_SWIPE, CrossPointSettings::TAP_ONLY,
                                            CrossPointSettings::SWIPE_ONLY, CrossPointSettings::INVERTED_TAP};
    for (uint8_t mode = 0; mode < 4; ++mode) {
      JsonDocument crosspoint;
      crosspoint["touchReaderControls"] = mode;
      crosspoint["disableReaderTouchscreen"] = 1;
      smokeFromJson(crosspoint.as<JsonVariantConst>(), true);
      if (SETTINGS.disableReaderTouchscreen || SETTINGS.disablePageTurnGestures ||
          SETTINGS.pageTurnGesture != importedGestures[mode] ||
          SETTINGS.previousPageGesture != importedGestures[mode]) {
        fail("CrossPoint touch settings migration mismatch");
      }
      JsonDocument migrated;
      SETTINGS.toJson(migrated);
      SETTINGS.disableReaderTouchscreen = 1;
      SETTINGS.pageTurnGesture = CrossPointSettings::PAGE_TURN_GESTURE_DISABLED;
      SETTINGS.previousPageGesture = CrossPointSettings::PAGE_TURN_GESTURE_DISABLED;
      smokeFromJson(migrated.as<JsonVariantConst>());
      if (SETTINGS.disableReaderTouchscreen || SETTINGS.disablePageTurnGestures ||
          SETTINGS.pageTurnGesture != importedGestures[mode] ||
          SETTINGS.previousPageGesture != importedGestures[mode]) {
        fail("Migrated CrossPoint touch settings did not survive reload");
      }
    }
    // The namespaced file must preserve intentional locks, including older files without gesture keys.
    JsonDocument locked;
    locked["touchReaderControls"] = 1;
    locked["disableReaderTouchscreen"] = 1;
    smokeFromJson(locked.as<JsonVariantConst>());
    if (!SETTINGS.disableReaderTouchscreen) fail("OrbitInk touch lock was lost");
    locked["pageTurnGesture"] = CrossPointSettings::TAP_ONLY;
    locked["previousPageGesture"] = CrossPointSettings::PAGE_TURN_GESTURE_DISABLED;
    smokeFromJson(locked.as<JsonVariantConst>(), true);
    if (!SETTINGS.disableReaderTouchscreen || SETTINGS.pageTurnGesture != CrossPointSettings::TAP_ONLY ||
        SETTINGS.previousPageGesture != CrossPointSettings::PAGE_TURN_GESTURE_DISABLED) {
      fail("Legacy OrbitInk gesture settings were treated as CrossPoint");
    }
    SETTINGS.previousPageGesture = CrossPointSettings::SWIPE_ONLY;
    SETTINGS.pageTurnGesture = CrossPointSettings::TAP_ONLY;
    SETTINGS.customBootscreenEnabled = 0;
    SETTINGS.tapToHideStatusBar = 0;
    JsonDocument saved;
    SETTINGS.toJson(saved);
    SETTINGS.previousPageGesture = CrossPointSettings::TAP_AND_SWIPE;
    SETTINGS.customBootscreenEnabled = 1;
    SETTINGS.tapToHideStatusBar = 1;
    smokeFromJson(saved.as<JsonVariantConst>());
    if (SETTINGS.previousPageGesture != CrossPointSettings::SWIPE_ONLY ||
        SETTINGS.pageTurnGesture != CrossPointSettings::TAP_ONLY || SETTINGS.customBootscreenEnabled ||
        SETTINGS.tapToHideStatusBar) {
      fail("Reader controls settings round-trip mismatch");
    }
    constexpr char ORBITINK_SETTINGS_FILE_BAK[] = ORBITINK_DATA_DIR "/crossink-settings.json.bak";
    constexpr char LEGACY_SETTINGS_FILE_JSON[] = ORBITINK_DATA_DIR "/settings.json";
    const char* const orbitInkSettingsPath = CrossPointSettings::getFilePath();
    const bool hadOrbitInkSettings = Storage.exists(orbitInkSettingsPath);
    const String savedOrbitInkSettings = hadOrbitInkSettings ? Storage.readFile(orbitInkSettingsPath) : String();
    const bool hadOrbitInkSettingsBackup = Storage.exists(ORBITINK_SETTINGS_FILE_BAK);
    const String savedOrbitInkSettingsBackup =
        hadOrbitInkSettingsBackup ? Storage.readFile(ORBITINK_SETTINGS_FILE_BAK) : String();
    const bool hadLegacySettings = Storage.exists(LEGACY_SETTINGS_FILE_JSON);
    const String savedLegacySettings = hadLegacySettings ? Storage.readFile(LEGACY_SETTINGS_FILE_JSON) : String();

    JsonDocument orbitInkSettings;
    orbitInkSettings["touchReaderControls"] = 1;
    orbitInkSettings["pageTurnGesture"] = CrossPointSettings::TAP_ONLY;
    orbitInkSettings["previousPageGesture"] = CrossPointSettings::SWIPE_ONLY;
    orbitInkSettings["disableReaderTouchscreen"] = 0;
    orbitInkSettings["wordSpacing"] = 4;
    String orbitInkJson;
    serializeJson(orbitInkSettings, orbitInkJson);

    JsonDocument crossPointSettings;
    crossPointSettings["touchReaderControls"] = 2;
    crossPointSettings["disableReaderTouchscreen"] = 1;
    crossPointSettings["wordSpacing"] = 100;
    String crossPointJson;
    serializeJson(crossPointSettings, crossPointJson);

    if (!Storage.writeFile(orbitInkSettingsPath, orbitInkJson) ||
        !Storage.writeFile(LEGACY_SETTINGS_FILE_JSON, crossPointJson)) {
      fail("Could not write settings migration test fixture");
    }
    SETTINGS.disableReaderTouchscreen = 1;
    SETTINGS.pageTurnGesture = CrossPointSettings::PAGE_TURN_GESTURE_DISABLED;
    SETTINGS.previousPageGesture = CrossPointSettings::PAGE_TURN_GESTURE_DISABLED;
    if (!smokeLoadSettings() || SETTINGS.disableReaderTouchscreen ||
        SETTINGS.pageTurnGesture != CrossPointSettings::TAP_ONLY ||
        SETTINGS.previousPageGesture != CrossPointSettings::SWIPE_ONLY || SETTINGS.wordSpacing != 4) {
      fail("OrbitInk settings file did not take precedence over CrossPoint settings");
    }

    // A corrupt OrbitInk file still blocks the foreign fallback. It is safer
    // to leave settings unchanged than to silently import CrossPoint values.
    if (!Storage.writeFile(orbitInkSettingsPath, "{")) fail("Could not corrupt OrbitInk settings test fixture");
    if (smokeLoadSettings() || SETTINGS.disableReaderTouchscreen ||
        SETTINGS.pageTurnGesture != CrossPointSettings::TAP_ONLY ||
        SETTINGS.previousPageGesture != CrossPointSettings::SWIPE_ONLY) {
      fail("Corrupt OrbitInk settings fell through to CrossPoint settings");
    }

    // An interrupted atomic replacement leaves the OrbitInk backup as the
    // sole namespaced file. Recover it before considering CrossPoint's file.
    if (!Storage.writeFile(ORBITINK_SETTINGS_FILE_BAK, orbitInkJson) || !Storage.remove(orbitInkSettingsPath)) {
      fail("Could not create interrupted OrbitInk settings fixture");
    }
    SETTINGS.disableReaderTouchscreen = 1;
    SETTINGS.pageTurnGesture = CrossPointSettings::PAGE_TURN_GESTURE_DISABLED;
    SETTINGS.previousPageGesture = CrossPointSettings::PAGE_TURN_GESTURE_DISABLED;
    if (!smokeLoadSettings() || SETTINGS.disableReaderTouchscreen ||
        SETTINGS.pageTurnGesture != CrossPointSettings::TAP_ONLY ||
        SETTINGS.previousPageGesture != CrossPointSettings::SWIPE_ONLY || !Storage.exists(orbitInkSettingsPath) ||
        Storage.exists(ORBITINK_SETTINGS_FILE_BAK) || SETTINGS.wordSpacing != 4) {
      fail("Interrupted OrbitInk settings save did not recover before CrossPoint import");
    }

    if (!Storage.remove(orbitInkSettingsPath)) fail("Could not remove OrbitInk settings migration fixture");
    if (!smokeLoadSettings() || SETTINGS.wordSpacing != 0 || !Storage.exists(orbitInkSettingsPath)) {
      fail("CrossPoint word spacing file migration failed");
    }
    SETTINGS.wordSpacing = 4;
    if (!smokeLoadSettings() || SETTINGS.wordSpacing != 0) {
      fail("Migrated word spacing was not saved to OrbitInk settings");
    }
    LOG_INF("SMOKE", "CrossPoint word spacing migration and OrbitInk spacing preservation passed");

    if (hadOrbitInkSettings) {
      if (!Storage.writeFile(orbitInkSettingsPath, savedOrbitInkSettings)) fail("Could not restore OrbitInk settings");
    } else if (Storage.exists(orbitInkSettingsPath) && !Storage.remove(orbitInkSettingsPath)) {
      fail("Could not remove OrbitInk settings test fixture");
    }
    if (hadOrbitInkSettingsBackup) {
      if (!Storage.writeFile(ORBITINK_SETTINGS_FILE_BAK, savedOrbitInkSettingsBackup)) {
        fail("Could not restore OrbitInk settings backup");
      }
    } else if (Storage.exists(ORBITINK_SETTINGS_FILE_BAK) && !Storage.remove(ORBITINK_SETTINGS_FILE_BAK)) {
      fail("Could not remove OrbitInk settings backup fixture");
    }
    if (hadLegacySettings) {
      if (!Storage.writeFile(LEGACY_SETTINGS_FILE_JSON, savedLegacySettings)) fail("Could not restore legacy settings");
    } else if (Storage.exists(LEGACY_SETTINGS_FILE_JSON) && !Storage.remove(LEGACY_SETTINGS_FILE_JSON)) {
      fail("Could not remove legacy settings test fixture");
    }

    SETTINGS.librarySortMethod = 3;
    SETTINGS.librarySortDescending = 0;
    SETTINGS.libraryListExpanded = 1;
    SETTINGS.recentBooksView = CrossPointSettings::RECENT_BOOKS_GRID;
    SETTINGS.libraryShowMarkdown = 0;
    SETTINGS.libraryStatusFilter = 1;
    JsonDocument librarySaved;
    SETTINGS.toJson(librarySaved);
    SETTINGS.librarySortMethod = 0;
    SETTINGS.librarySortDescending = 1;
    SETTINGS.libraryListExpanded = 0;
    SETTINGS.recentBooksView = CrossPointSettings::RECENT_BOOKS_LIST;
    SETTINGS.libraryShowMarkdown = 1;
    SETTINGS.libraryStatusFilter = 0;
    smokeFromJson(librarySaved.as<JsonVariantConst>());
    if (SETTINGS.librarySortMethod != 3 || SETTINGS.librarySortDescending || !SETTINGS.libraryListExpanded ||
        SETTINGS.recentBooksView != CrossPointSettings::RECENT_BOOKS_GRID || SETTINGS.libraryShowMarkdown ||
        !SETTINGS.libraryStatusFilter) {
      fail("Library settings round-trip mismatch");
    }
    librarySaved["librarySortMethod"] = 99;
    librarySaved["libraryShowTxt"] = 2;
    librarySaved["libraryStatusFilter"] = CrossPointSettings::LIBRARY_STATUS_COUNT;
    librarySaved["recentBooksView"] = 2;
    smokeFromJson(librarySaved.as<JsonVariantConst>());
    if (SETTINGS.librarySortMethod != 3 || SETTINGS.libraryShowTxt != 1 || !SETTINGS.libraryStatusFilter ||
        SETTINGS.recentBooksView != CrossPointSettings::RECENT_BOOKS_LIST) {
      fail("Invalid Library settings were not rejected");
    }
    librarySaved.remove("recentBooksView");
    SETTINGS.recentBooksView = CrossPointSettings::RECENT_BOOKS_GRID;
    smokeFromJson(librarySaved.as<JsonVariantConst>());
    if (SETTINGS.recentBooksView != CrossPointSettings::RECENT_BOOKS_LIST)
      fail("Missing Recently Opened view did not default to List");
    // Before beta.4 the status filter was "libraryHideFinishedBooks" (1 unfinished, 2 finished).
    librarySaved.remove("libraryStatusFilter");
    librarySaved["libraryHideFinishedBooks"] = 1;
    smokeFromJson(librarySaved.as<JsonVariantConst>());
    if (SETTINGS.libraryStatusFilter != CrossPointSettings::LIBRARY_STATUS_IN_PROGRESS)
      fail("Legacy unfinished Library filter did not become In progress");
    librarySaved["libraryHideFinishedBooks"] = 2;
    smokeFromJson(librarySaved.as<JsonVariantConst>());
    if (SETTINGS.libraryStatusFilter != CrossPointSettings::LIBRARY_STATUS_FINISHED)
      fail("Legacy finished Library filter was not kept");
    librarySaved.remove("libraryHideFinishedBooks");
    smokeFromJson(original.as<JsonVariantConst>());
  }

  static void verifyUpDownShortcutAvailability() {
    const auto allSettings = getSettingsList();
    const auto sideButtonSettings = buildControlsSideButtonSettingsList(allSettings);
    const bool hasSideButtonChord =
        std::any_of(sideButtonSettings.begin(), sideButtonSettings.end(),
                    [](const SettingInfo& setting) { return setting.nameId == StrId::STR_SIDE_BUTTON_CHORD; });
    if (hasSideButtonChord != deviceSupportsSideButtonChord(gpio)) {
      fail("Side-button chord availability does not match device controls");
    }

    if (QuickActionsActivityTest::isTriggerAvailable(QuickActions::Trigger::UpDown) !=
        deviceSupportsSideButtonChord(gpio)) {
      fail("Quick Actions Up + Down availability does not match device controls");
    }

    const auto chordSetting = std::find_if(allSettings.begin(), allSettings.end(), [](const SettingInfo& setting) {
      return settingKeyIs(setting, "powerChordAction");
    });
    if (chordSetting == allSettings.end()) fail("Power chord setting is missing");
    if (std::find(chordSetting->enumRawValues.begin(), chordSetting->enumRawValues.end(),
                  CrossPointSettings::CHORD_QUICK_ACTIONS) == chordSetting->enumRawValues.end()) {
      fail("Quick Actions is missing from the Power + Up chord setting");
    }
    // The counts are one past upstream's: this fork's BookOrbit Sync sits after its last action.
    if (CrossPointSettings::HOME_READER != 36 || CrossPointSettings::SELECT_CHAPTER != 38 ||
        CrossPointSettings::SHORT_PWRBTN_COUNT != 42 || CrossPointSettings::CHORD_HOME_READER != 32 ||
        CrossPointSettings::CHORD_SELECT_CHAPTER != 34 || CrossPointSettings::POWER_CHORD_ACTION_COUNT != 38) {
      fail("Home/Reader changed persisted shortcut IDs or counts");
    }
    if (CrossPointSettings::BOOKORBIT_SYNC != 41 || CrossPointSettings::CHORD_BOOKORBIT_SYNC != 37 ||
        CrossPointSettings::LONG_MENU_BOOKORBIT_SYNC != 30) {
      fail("BookOrbit Sync changed persisted shortcut IDs without a migration");
    }
    if (QuickActions::actionLabel(CrossPointSettings::HOME_READER) != StrId::STR_HOME_READER) {
      fail("Home/Reader shortcut label mismatch");
    }
    if (!QuickActions::isActionAvailable(CrossPointSettings::HOME_READER)) {
      fail("Home/Reader is unavailable on this device");
    }
    const auto containsShortcut = [](const std::vector<SettingInfo>& settings, const char* key,
                                     const ShortcutOptionCatalog catalog,
                                     const CrossPointSettings::SHORT_PWRBTN action = CrossPointSettings::HOME_READER) {
      const auto setting = std::find_if(settings.begin(), settings.end(),
                                        [key](const SettingInfo& candidate) { return settingKeyIs(candidate, key); });
      if (setting == settings.end()) return false;
      const uint8_t raw = shortcutRawValue(catalog, action);
      const auto choice = std::find(setting->enumRawValues.begin(), setting->enumRawValues.end(), raw);
      return choice != setting->enumRawValues.end() &&
             setting->enumValues[static_cast<size_t>(choice - setting->enumRawValues.begin())] ==
                 QuickActions::actionLabel(action) &&
             std::count(setting->enumRawValues.begin(), setting->enumRawValues.end(), raw) == 1;
    };
    if (!containsShortcut(allSettings, "shortPwrBtn", ShortcutOptionCatalog::PowerButton) ||
        !containsShortcut(sideButtonSettings, "sideButtonUpShort", ShortcutOptionCatalog::SideButton) ||
        !containsShortcut(allSettings, "powerChordAction", ShortcutOptionCatalog::ButtonChord)) {
      fail("Home/Reader shortcut availability or settings mapping mismatch");
    }
    for (const auto action : {CrossPointSettings::BACK_HOME, CrossPointSettings::HOME_READER}) {
      if (!QuickActions::isQuickActionSlotActionAvailable(action)) fail("Navigation missing from Quick Actions");
      for (const char* key : {"shortPwrBtn", "longPwrBtn"}) {
        if (!containsShortcut(allSettings, key, ShortcutOptionCatalog::PowerButton, action))
          fail("Navigation missing from power shortcut %s", key);
      }
      for (const char* key : {"longPressMenuAction", "longPressBackAction"}) {
        if (!containsShortcut(allSettings, key, ShortcutOptionCatalog::LongPress, action))
          fail("Navigation missing from long-press shortcut %s", key);
      }
      if (!containsShortcut(allSettings, "powerChordAction", ShortcutOptionCatalog::ButtonChord, action))
        fail("Navigation missing from power chord");
      if (deviceSupportsSideButtonChord(gpio) &&
          !containsShortcut(allSettings, "sideButtonChordAction", ShortcutOptionCatalog::ButtonChord, action))
        fail("Navigation missing from side chord");
      for (const char* key : {"sideButtonUpShort", "sideButtonUpLong", "sideButtonDownShort", "sideButtonDownLong"}) {
        if (!containsShortcut(sideButtonSettings, key, ShortcutOptionCatalog::SideButton, action))
          fail("Navigation missing from side shortcut %s", key);
      }
      if (gpio.hasHomeKey()) {
        for (const char* key : {"homeButtonTapAction", "homeButtonDoubleTapAction", "homeButtonLongPressAction"}) {
          if (!containsShortcut(allSettings, key, ShortcutOptionCatalog::HomeButton, action))
            fail("Navigation missing or duplicated in Home shortcut %s", key);
        }
      }
    }
    if (CrossPointSettings::BACK_HOME != 37 || CrossPointSettings::CHORD_BACK_HOME != 33 ||
        CrossPointSettings::HOME_BUTTON_BACK_HOME != 23 || CrossPointSettings::LONG_MENU_HOME_READER != 25 ||
        CrossPointSettings::LONG_MENU_BACK_HOME != 26)
      fail("Navigation changed persisted IDs");
    JsonDocument savedNavigationSettings;
    SETTINGS.toJson(savedNavigationSettings);
    for (const auto action : {CrossPointSettings::BACK_HOME, CrossPointSettings::HOME_READER}) {
      const auto chord = shortcutRawValue(ShortcutOptionCatalog::ButtonChord, action);
      const auto longPress = shortcutRawValue(ShortcutOptionCatalog::LongPress, action);
      SETTINGS.shortPwrBtn = action;
      SETTINGS.longPwrBtn = action;
      SETTINGS.powerChordAction = chord;
      SETTINGS.sideButtonUpLong = action;
      SETTINGS.longPressMenuAction = longPress;
      SETTINGS.longPressBackAction = longPress;
      SETTINGS.quickActionSlots[0] = action;
      JsonDocument roundTrip;
      SETTINGS.toJson(roundTrip);
      smokeFromJson(savedNavigationSettings.as<JsonVariantConst>());
      smokeFromJson(roundTrip.as<JsonVariantConst>());
      if (SETTINGS.shortPwrBtn != action || SETTINGS.longPwrBtn != action || SETTINGS.powerChordAction != chord ||
          SETTINGS.sideButtonUpLong != action || SETTINGS.longPressMenuAction != longPress ||
          SETTINGS.longPressBackAction != longPress || SETTINGS.quickActionSlots[0] != action)
        fail("Navigation assignments did not survive settings reload");
    }
    smokeFromJson(savedNavigationSettings.as<JsonVariantConst>());
    for (const auto action :
         {CrossPointSettings::TWO_FINGER_SWIPE_BACK_HOME, CrossPointSettings::TWO_FINGER_SWIPE_HOME_READER}) {
      if (!CrossPointSettings::isTwoFingerSwipeActionAvailable(action, false, false))
        fail("Navigation swipe unexpectedly requires a frontlight");
      if (gpio.hasTouch()) {
        SETTINGS.leftEdgeUp = action;
        if (gpio.supportsMultiTouch()) SETTINGS.twoFingerSwipeUp = action;
        JsonDocument swipeRoundTrip;
        SETTINGS.toJson(swipeRoundTrip);
        smokeFromJson(savedNavigationSettings.as<JsonVariantConst>());
        smokeFromJson(swipeRoundTrip.as<JsonVariantConst>());
        if (SETTINGS.leftEdgeUp != action || (gpio.supportsMultiTouch() && SETTINGS.twoFingerSwipeUp != action))
          fail("Navigation swipe did not survive settings reload");
      }
    }
    smokeFromJson(savedNavigationSettings.as<JsonVariantConst>());
    if (gpio.hasHomeKey()) {
      const auto homeSettings = buildControlsHomeButtonSettingsList(allSettings);
      for (const char* key : {"homeButtonTapAction", "homeButtonDoubleTapAction", "homeButtonLongPressAction"}) {
        if (!containsShortcut(homeSettings, key, ShortcutOptionCatalog::HomeButton)) {
          fail("Home/Reader is missing from a Home-button shortcut picker");
        }
      }
      for (auto field : {&CrossPointSettings::homeButtonTapAction, &CrossPointSettings::homeButtonDoubleTapAction,
                         &CrossPointSettings::homeButtonLongPressAction}) {
        const uint8_t saved = SETTINGS.*field;
        SETTINGS.*field = CrossPointSettings::HOME_READER;
        JsonDocument homeRoundTrip;
        SETTINGS.toJson(homeRoundTrip);
        SETTINGS.*field = CrossPointSettings::IGNORE;
        smokeFromJson(homeRoundTrip.as<JsonVariantConst>());
        if (SETTINGS.*field != CrossPointSettings::HOME_READER) {
          fail("Home/Reader Home-button assignment did not survive settings reload");
        }
        SETTINGS.*field = saved;
      }
    }
    const uint8_t savedPowerAction = SETTINGS.shortPwrBtn;
    const uint8_t savedChordAction = SETTINGS.powerChordAction;
    const uint8_t savedQuickActionSlot = SETTINGS.quickActionSlots[0];
    SETTINGS.shortPwrBtn = CrossPointSettings::HOME_READER;
    SETTINGS.powerChordAction = CrossPointSettings::CHORD_HOME_READER;
    SETTINGS.quickActionSlots[0] = CrossPointSettings::HOME_READER;
    JsonDocument shortcutRoundTrip;
    SETTINGS.toJson(shortcutRoundTrip);
    SETTINGS.shortPwrBtn = CrossPointSettings::IGNORE;
    SETTINGS.powerChordAction = CrossPointSettings::CHORD_DISABLED;
    SETTINGS.quickActionSlots[0] = CrossPointSettings::IGNORE;
    smokeFromJson(shortcutRoundTrip.as<JsonVariantConst>());
    if (SETTINGS.shortPwrBtn != CrossPointSettings::HOME_READER ||
        SETTINGS.powerChordAction != CrossPointSettings::CHORD_HOME_READER ||
        SETTINGS.quickActionSlots[0] != CrossPointSettings::HOME_READER) {
      fail("Home/Reader settings round-trip did not match device availability");
    }
    SETTINGS.shortPwrBtn = savedPowerAction;
    SETTINGS.powerChordAction = savedChordAction;
    SETTINGS.quickActionSlots[0] = savedQuickActionSlot;
    if (!gpio.hasHomeKey() &&
        std::find(chordSetting->enumRawValues.begin(), chordSetting->enumRawValues.end(),
                  CrossPointSettings::CHORD_TOGGLE_HOME_BUTTON) != chordSetting->enumRawValues.end()) {
      fail("Toggle Home Button is still offered without a Home key");
    }
    if (std::find(chordSetting->enumRawValues.begin(), chordSetting->enumRawValues.end(),
                  CrossPointSettings::CHORD_PREVIOUS_PAGE) == chordSetting->enumRawValues.end()) {
      fail("Previous Page was removed by an unrelated power-button action ID");
    }
    if (std::find(chordSetting->enumRawValues.begin(), chordSetting->enumRawValues.end(),
                  CrossPointSettings::CHORD_BOOKORBIT_SYNC) == chordSetting->enumRawValues.end()) {
      fail("BookOrbit Sync is missing from the Power + Up chord setting");
    }
    {
      // Up to v1.6.0+bookorbit.2, BookOrbit Sync was saved under the numbers CrossInk v1.6.1
      // gives Library. A file from before v1.6.1 carries them over; one saved by upstream,
      // which has the side-button keys but no bookOrbitShortcutIds, keeps its own shortcuts.
      JsonDocument current;
      SETTINGS.toJson(current);
      JsonDocument legacyFork;
      legacyFork.set(current);
      legacyFork.remove("bookOrbitShortcutIds");
      legacyFork.remove("sideButtonUpShort");
      legacyFork["longPwrBtn"] = 33;
      legacyFork["powerChordAction"] = 31;
      legacyFork["longPressMenuAction"] = 24;
      smokeFromJson(legacyFork.as<JsonVariantConst>());
      if (SETTINGS.longPwrBtn != CrossPointSettings::BOOKORBIT_SYNC ||
          SETTINGS.powerChordAction != CrossPointSettings::CHORD_BOOKORBIT_SYNC ||
          SETTINGS.longPressMenuAction != CrossPointSettings::LONG_MENU_BOOKORBIT_SYNC) {
        fail("BookOrbit Sync shortcuts saved before v1.6.1 were not carried over");
      }
      // From v1.6.1+bookorbit.1 to .5 (bookOrbitShortcutIds 2) it was saved as 37, 33 and 25,
      // which CrossInk v2.0.0 gives Back Home and Home/Reader. The carry runs before each
      // value is checked against the current options, which are not the same on every key.
      JsonDocument v2Fork;
      v2Fork.set(current);
      v2Fork["bookOrbitShortcutIds"] = 2;
      v2Fork["longPwrBtn"] = 37;
      v2Fork["sideButtonUpShort"] = 37;
      v2Fork["powerChordAction"] = 33;
      v2Fork["longPressMenuAction"] = 25;
      v2Fork["quickActionSlots"][0] = 37;
      smokeFromJson(v2Fork.as<JsonVariantConst>());
      if (SETTINGS.longPwrBtn != CrossPointSettings::BOOKORBIT_SYNC ||
          SETTINGS.sideButtonUpShort != CrossPointSettings::BOOKORBIT_SYNC ||
          SETTINGS.powerChordAction != CrossPointSettings::CHORD_BOOKORBIT_SYNC ||
          SETTINGS.longPressMenuAction != CrossPointSettings::LONG_MENU_BOOKORBIT_SYNC ||
          SETTINGS.quickActionSlots[0] != CrossPointSettings::BOOKORBIT_SYNC) {
        fail("BookOrbit Sync shortcuts saved by v1.6.1+bookorbit were not carried over");
      }
      JsonDocument upstream;
      upstream.set(current);
      upstream.remove("bookOrbitShortcutIds");
      upstream["longPwrBtn"] = 33;
      upstream["shortPwrBtn"] = 37;
      upstream["powerChordAction"] = 31;
      upstream["longPressMenuAction"] = 24;
      smokeFromJson(upstream.as<JsonVariantConst>());
      if (SETTINGS.longPwrBtn != CrossPointSettings::LIBRARY || SETTINGS.shortPwrBtn != CrossPointSettings::BACK_HOME ||
          SETTINGS.powerChordAction != CrossPointSettings::CHORD_LIBRARY ||
          SETTINGS.longPressMenuAction != CrossPointSettings::LONG_MENU_LIBRARY) {
        fail("Library and Back Home shortcuts saved by upstream were mistaken for BookOrbit Sync");
      }
      smokeFromJson(current.as<JsonVariantConst>());
    }
    if (!gpio.hasTouch() &&
        std::find(chordSetting->enumRawValues.begin(), chordSetting->enumRawValues.end(),
                  CrossPointSettings::CHORD_TOGGLE_TOUCHSCREEN) != chordSetting->enumRawValues.end()) {
      fail("Toggle Touchscreen is still offered without touch hardware");
    }
    if (!Frontlight.present() &&
        std::find(chordSetting->enumRawValues.begin(), chordSetting->enumRawValues.end(),
                  CrossPointSettings::CHORD_TOGGLE_FRONTLIGHT) != chordSetting->enumRawValues.end()) {
      fail("Toggle Frontlight is still offered without a frontlight");
    }

    const auto hasLibrary = [](const SettingInfo& setting, const ShortcutOptionCatalog catalog) {
      const auto raw = shortcutRawValue(catalog, CrossPointSettings::LIBRARY);
      const auto choice = std::find(setting.enumRawValues.begin(), setting.enumRawValues.end(), raw);
      return choice != setting.enumRawValues.end() &&
             setting.enumValues[static_cast<size_t>(choice - setting.enumRawValues.begin())] == StrId::STR_LIBRARY;
    };
    const auto verifyLibraryChoice = [&](const char* key, const ShortcutOptionCatalog catalog) {
      const auto setting = std::find_if(allSettings.begin(), allSettings.end(),
                                        [key](const SettingInfo& candidate) { return settingKeyIs(candidate, key); });
      if (setting == allSettings.end() || !hasLibrary(*setting, catalog)) {
        fail("Library shortcut is missing or mislabeled in %s", key);
      }
    };
    verifyLibraryChoice("shortPwrBtn", ShortcutOptionCatalog::PowerButton);
    verifyLibraryChoice("longPwrBtn", ShortcutOptionCatalog::PowerButton);
    for (const char* key : {"sideButtonUpShort", "sideButtonUpLong", "sideButtonDownShort", "sideButtonDownLong"}) {
      verifyLibraryChoice(key, ShortcutOptionCatalog::SideButton);
      const auto setting = std::find_if(allSettings.begin(), allSettings.end(),
                                        [key](const SettingInfo& candidate) { return settingKeyIs(candidate, key); });
      for (const auto [action, suffix] :
           {std::pair{CrossPointSettings::SIDE_ROTATE_COUNTERCLOCKWISE, StrId::STR_ROTATE_CCW},
            std::pair{CrossPointSettings::SIDE_ROTATE_CLOCKWISE, StrId::STR_ROTATE_CW},
            std::pair{CrossPointSettings::SIDE_ROTATE_FLIP, StrId::STR_ROTATE_FLIP}}) {
        const auto choice = std::find(setting->enumRawValues.begin(), setting->enumRawValues.end(), action);
        const std::string expected = I18N.get(suffix);
        if (choice == setting->enumRawValues.end() ||
            sideButtonOptionLabel(*setting, static_cast<uint8_t>(choice - setting->enumRawValues.begin())) !=
                expected) {
          fail("Orientation shortcut is missing or mislabeled in %s", key);
        }
      }
    }
    for (uint8_t orientation = 0; orientation < CrossPointSettings::ORIENTATION_COUNT; ++orientation) {
      if (ReaderUtils::flippedOrientation(ReaderUtils::flippedOrientation(orientation)) != orientation ||
          ReaderUtils::flippedOrientation(orientation) !=
              ReaderUtils::rotatedOrientation(ReaderUtils::rotatedOrientation(orientation, true), true)) {
        fail("Flip must turn the screen 180 degrees from every orientation");
      }
    }
    verifyLibraryChoice("powerChordAction", ShortcutOptionCatalog::ButtonChord);
    verifyLibraryChoice("longPressMenuAction", ShortcutOptionCatalog::LongPress);
    verifyLibraryChoice("longPressBackAction", ShortcutOptionCatalog::LongPress);
    const auto verifySleepChoice = [&](const char* key, const ShortcutOptionCatalog catalog) {
      const auto setting = std::find_if(allSettings.begin(), allSettings.end(),
                                        [key](const SettingInfo& candidate) { return settingKeyIs(candidate, key); });
      const auto raw = shortcutRawValue(catalog, CrossPointSettings::SLEEP);
      if (setting == allSettings.end() || raw == SHORTCUT_OPTION_UNAVAILABLE) {
        fail("Sleep shortcut is missing from %s", key);
      }
      const auto choice = std::find(setting->enumRawValues.begin(), setting->enumRawValues.end(), raw);
      const std::string expected = catalog == ShortcutOptionCatalog::PowerButton
                                       ? std::string(tr(STR_SLEEP)) + "/" + tr(STR_WAKE)
                                       : tr(STR_SLEEP);
      if (choice == setting->enumRawValues.end() ||
          sideButtonOptionLabel(*setting, static_cast<uint8_t>(choice - setting->enumRawValues.begin())) != expected) {
        fail("Sleep shortcut has the wrong label in %s", key);
      }
    };
    verifySleepChoice("shortPwrBtn", ShortcutOptionCatalog::PowerButton);
    verifySleepChoice("longPwrBtn", ShortcutOptionCatalog::PowerButton);
    for (const char* key : {"shortPwrBtn", "longPwrBtn"}) {
      const auto setting = std::find_if(allSettings.begin(), allSettings.end(),
                                        [key](const SettingInfo& candidate) { return settingKeyIs(candidate, key); });
      if (setting == allSettings.end()) fail("Power shortcut setting is missing: %s", key);
      for (const auto [action, label] : {std::pair{CrossPointSettings::SLEEP_ONLY, StrId::STR_SLEEP},
                                         std::pair{CrossPointSettings::WAKE_ONLY, StrId::STR_WAKE}}) {
        const auto choice = std::find(setting->enumRawValues.begin(), setting->enumRawValues.end(), action);
        if (choice == setting->enumRawValues.end() ||
            sideButtonOptionLabel(*setting, static_cast<uint8_t>(choice - setting->enumRawValues.begin())) !=
                I18N.get(label)) {
          fail("Power-only shortcut is missing or mislabeled in %s", key);
        }
      }
    }
    const uint8_t savedShortPowerAction = SETTINGS.shortPwrBtn;
    for (const auto [action, wakes] :
         {std::pair{CrossPointSettings::IGNORE, false}, std::pair{CrossPointSettings::SLEEP_ONLY, false},
          std::pair{CrossPointSettings::WAKE_ONLY, true}, std::pair{CrossPointSettings::SLEEP, true}}) {
      SETTINGS.shortPwrBtn = action;
      if (SETTINGS.shortPowerPressWakes() != wakes) fail("Short Power wake policy does not match its shortcut");
    }
    SETTINGS.shortPwrBtn = savedShortPowerAction;
    verifySleepChoice("powerChordAction", ShortcutOptionCatalog::ButtonChord);
    verifySleepChoice("longPressMenuAction", ShortcutOptionCatalog::LongPress);
    verifySleepChoice("longPressBackAction", ShortcutOptionCatalog::LongPress);
    for (const char* key : {"sideButtonUpShort", "sideButtonUpLong", "sideButtonDownShort", "sideButtonDownLong"}) {
      const auto side = std::find_if(sideButtonSettings.begin(), sideButtonSettings.end(),
                                     [key](const SettingInfo& candidate) { return settingKeyIs(candidate, key); });
      if (side != sideButtonSettings.end()) {
        const auto sleep = std::find(side->enumRawValues.begin(), side->enumRawValues.end(), CrossPointSettings::SLEEP);
        if (sleep == side->enumRawValues.end() ||
            sideButtonOptionLabel(*side, static_cast<uint8_t>(sleep - side->enumRawValues.begin())) != tr(STR_SLEEP)) {
          fail("Sleep shortcut has the wrong label in %s", key);
        }
      }
    }
    if (gpio.hasHomeKey()) {
      verifyLibraryChoice("homeButtonTapAction", ShortcutOptionCatalog::HomeButton);
      verifyLibraryChoice("homeButtonDoubleTapAction", ShortcutOptionCatalog::HomeButton);
      verifyLibraryChoice("homeButtonLongPressAction", ShortcutOptionCatalog::HomeButton);
      verifySleepChoice("homeButtonTapAction", ShortcutOptionCatalog::HomeButton);
      verifySleepChoice("homeButtonDoubleTapAction", ShortcutOptionCatalog::HomeButton);
      verifySleepChoice("homeButtonLongPressAction", ShortcutOptionCatalog::HomeButton);
    }
    if (hasSideButtonChord) {
      const auto side =
          std::find_if(sideButtonSettings.begin(), sideButtonSettings.end(),
                       [](const SettingInfo& setting) { return settingKeyIs(setting, "sideButtonChordAction"); });
      if (side == sideButtonSettings.end() || !hasLibrary(*side, ShortcutOptionCatalog::ButtonChord)) {
        fail("Library shortcut is missing from the filtered Up + Down choices");
      }
      const auto sleep =
          std::find(side->enumRawValues.begin(), side->enumRawValues.end(), CrossPointSettings::CHORD_SLEEP);
      if (sleep == side->enumRawValues.end() ||
          sideButtonOptionLabel(*side, static_cast<uint8_t>(sleep - side->enumRawValues.begin())) != tr(STR_SLEEP)) {
        fail("Sleep shortcut is missing or mislabeled in the filtered Up + Down choices");
      }
    }
    if (!QuickActions::isQuickActionSlotActionAvailable(CrossPointSettings::LIBRARY) ||
        QuickActions::actionLabel(CrossPointSettings::LIBRARY) != StrId::STR_LIBRARY) {
      fail("Library is missing from Quick Actions choices");
    }

    const auto verifyChapterChoice = [&](const char* key, const uint8_t raw) {
      const auto setting = std::find_if(allSettings.begin(), allSettings.end(),
                                        [key](const SettingInfo& candidate) { return settingKeyIs(candidate, key); });
      if (setting == allSettings.end()) fail("Missing shortcut setting: %s", key);
      const auto choice = std::find(setting->enumRawValues.begin(), setting->enumRawValues.end(), raw);
      if (choice == setting->enumRawValues.end() ||
          setting->enumValues[static_cast<size_t>(choice - setting->enumRawValues.begin())] !=
              StrId::STR_SELECT_CHAPTER) {
        fail("Select Chapter is missing or mislabeled in %s", key);
      }
    };
    for (const char* key : {"shortPwrBtn", "longPwrBtn", "sideButtonUpShort", "sideButtonUpLong", "sideButtonDownShort",
                            "sideButtonDownLong"}) {
      verifyChapterChoice(key, CrossPointSettings::SELECT_CHAPTER);
    }
    verifyChapterChoice("powerChordAction", CrossPointSettings::CHORD_SELECT_CHAPTER);
    verifyChapterChoice("longPressMenuAction", CrossPointSettings::LONG_MENU_SELECT_CHAPTER);
    verifyChapterChoice("longPressBackAction", CrossPointSettings::LONG_MENU_SELECT_CHAPTER);
    if (hasSideButtonChord) verifyChapterChoice("sideButtonChordAction", CrossPointSettings::CHORD_SELECT_CHAPTER);
    if (gpio.hasHomeKey()) {
      for (const char* key : {"homeButtonTapAction", "homeButtonLongPressAction", "homeButtonDoubleTapAction"})
        verifyChapterChoice(key, CrossPointSettings::SELECT_CHAPTER);
    }
    if (gpio.hasTouch()) {
      for (const char* key : {"twoFingerSwipeUp", "twoFingerSwipeDown", "twoFingerSwipeLeft", "twoFingerSwipeRight",
                              "leftEdgeUp", "leftEdgeDown", "rightEdgeUp", "rightEdgeDown"})
        verifyChapterChoice(key, CrossPointSettings::TWO_FINGER_SWIPE_SELECT_CHAPTER);
    }
    if (!QuickActions::isQuickActionSlotActionAvailable(CrossPointSettings::SELECT_CHAPTER) ||
        QuickActions::actionLabel(CrossPointSettings::SELECT_CHAPTER) != StrId::STR_SELECT_CHAPTER) {
      fail("Select Chapter is missing from Quick Actions");
    }
    JsonDocument originalChapterSettings;
    SETTINGS.toJson(originalChapterSettings);
    JsonDocument chapterSettings;
    SETTINGS.toJson(chapterSettings);
    chapterSettings["shortPwrBtn"] = CrossPointSettings::SELECT_CHAPTER;
    chapterSettings["longPwrBtn"] = CrossPointSettings::SELECT_CHAPTER;
    chapterSettings["powerChordAction"] = CrossPointSettings::CHORD_SELECT_CHAPTER;
    chapterSettings["longPressMenuAction"] = CrossPointSettings::LONG_MENU_SELECT_CHAPTER;
    chapterSettings["longPressBackAction"] = CrossPointSettings::LONG_MENU_SELECT_CHAPTER;
    chapterSettings["quickActionSlots"][0] = CrossPointSettings::SELECT_CHAPTER;
    smokeFromJson(chapterSettings.as<JsonVariantConst>());
    if (SETTINGS.shortPwrBtn != CrossPointSettings::SELECT_CHAPTER ||
        SETTINGS.longPwrBtn != CrossPointSettings::SELECT_CHAPTER ||
        SETTINGS.powerChordAction != CrossPointSettings::CHORD_SELECT_CHAPTER ||
        SETTINGS.longPressMenuAction != CrossPointSettings::LONG_MENU_SELECT_CHAPTER ||
        SETTINGS.longPressBackAction != CrossPointSettings::LONG_MENU_SELECT_CHAPTER ||
        SETTINGS.quickActionSlots[0] != CrossPointSettings::SELECT_CHAPTER) {
      fail("Select Chapter settings did not survive reload");
    }
    smokeFromJson(originalChapterSettings.as<JsonVariantConst>());

    const uint8_t savedTrackReadingStats = SETTINGS.trackReadingStats;
    SETTINGS.trackReadingStats = 0;
    const auto statsDisabledSettings = getSettingsList();
    SETTINGS.trackReadingStats = savedTrackReadingStats;
    for (const char* key : {"sideButtonUpShort", "sideButtonUpLong", "sideButtonDownShort", "sideButtonDownLong"}) {
      const auto setting = std::find_if(statsDisabledSettings.begin(), statsDisabledSettings.end(),
                                        [key](const SettingInfo& candidate) { return settingKeyIs(candidate, key); });
      if (setting == statsDisabledSettings.end() ||
          std::find(setting->enumRawValues.begin(), setting->enumRawValues.end(), CrossPointSettings::READING_STATS) !=
              setting->enumRawValues.end()) {
        fail("Reading Stats remains available in %s while tracking is disabled", key);
      }
    }
  }

  static void verifySideButtonMigrationAndInput() {
    JsonDocument original;
    SETTINGS.toJson(original);
    JsonDocument legacy;
    SETTINGS.toJson(legacy);
    for (const char* key : {"sideButtonUpShort", "sideButtonUpLong", "sideButtonDownShort", "sideButtonDownLong"}) {
      legacy[key] = nullptr;
    }
    legacy["sideButtonLayout"] = CrossPointSettings::NEXT_PREV;
    legacy["sideButtonLongPress"] = CrossPointSettings::SIDE_LONG_CHAPTER_SKIP;
    smokeFromJson(legacy.as<JsonVariantConst>());
    if (SETTINGS.sideButtonUpShort != CrossPointSettings::PAGE_TURN ||
        SETTINGS.sideButtonDownShort != CrossPointSettings::PREVIOUS_PAGE ||
        SETTINGS.sideButtonUpLong != CrossPointSettings::SIDE_NEXT_CHAPTER ||
        SETTINGS.sideButtonDownLong != CrossPointSettings::SIDE_PREVIOUS_CHAPTER)
      fail("Swapped side-button layout migration failed");

    legacy["sideButtonLayout"] = CrossPointSettings::SIDE_BUTTONS_DISABLED;
    legacy["sideButtonLongPress"] = CrossPointSettings::SIDE_LONG_FONT_SIZE;
    smokeFromJson(legacy.as<JsonVariantConst>());
    if (SETTINGS.sideButtonUpShort != CrossPointSettings::IGNORE ||
        SETTINGS.sideButtonDownShort != CrossPointSettings::IGNORE ||
        SETTINGS.sideButtonUpLong != CrossPointSettings::SIDE_INCREASE_FONT ||
        SETTINGS.sideButtonDownLong != CrossPointSettings::SIDE_DECREASE_FONT)
      fail("Disabled layout with font hold migration failed");

    legacy["sideButtonUpShort"] = CrossPointSettings::LIBRARY;
    smokeFromJson(legacy.as<JsonVariantConst>());
    if (SETTINGS.sideButtonUpShort != CrossPointSettings::LIBRARY ||
        SETTINGS.sideButtonDownShort != CrossPointSettings::IGNORE)
      fail("Partially migrated side-button choices were overwritten");

    smokeFromJson(original.as<JsonVariantConst>());
    const auto sideSettings = buildControlsSideButtonSettingsList(getSettingsList());
    const size_t expected = 7 + (deviceSupportsSideButtonChord(gpio) ? 1u : 0u);
    if (sideSettings.size() != expected) fail("Side-button menu row count mismatch");
    for (const char* key : {"sideButtonUpShort", "sideButtonUpLong", "sideButtonDownShort", "sideButtonDownLong"}) {
      if (std::find_if(sideSettings.begin(), sideSettings.end(),
                       [key](const SettingInfo& setting) { return settingKeyIs(setting, key); }) == sideSettings.end())
        fail("Side-button menu is missing an individual shortcut");
    }

    ReaderButtonShortcuts shortcuts;
    mappedInputManager.simulatorInjectPress(MappedInputManager::Button::Up);
    const auto heldUp = shortcuts.update(mappedInputManager, 1000);
    if (!heldUp.consumed) fail("Side-button press was not captured");
    mappedInputManager.injectRelease(MappedInputManager::Button::Right);
    if (ReaderButtonShortcuts::shouldConsume(heldUp, mappedInputManager))
      fail("Side-button hold swallowed a chord page turn");
    mappedInputManager.clearInjectedReleases();
    mappedInputManager.simulatorClearInputFrame();
    mappedInputManager.simulatorInjectRelease(MappedInputManager::Button::Up);
    const auto shortResult = shortcuts.update(mappedInputManager, 1200);
    if (!shortResult.triggered || shortResult.longPress || shortResult.action != SETTINGS.sideButtonUpShort)
      fail("Side-button short action did not dispatch once");
    mappedInputManager.simulatorClearInputFrame();
    if (shortcuts.update(mappedInputManager, 1300).triggered) fail("Side-button release dispatched twice");

    mappedInputManager.simulatorInjectPress(MappedInputManager::Button::Down);
    shortcuts.update(mappedInputManager, 2000);
    mappedInputManager.simulatorClearInputFrame();
    const auto longResult = shortcuts.update(mappedInputManager, 2800);
    if (!longResult.triggered || !longResult.longPress || longResult.action != SETTINGS.sideButtonDownLong)
      fail("Side-button long action did not dispatch");
    mappedInputManager.suppressNextSideRelease(MappedInputManager::Button::Down);
    mappedInputManager.simulatorInjectRelease(MappedInputManager::Button::Down);
    if (mappedInputManager.wasReleased(MappedInputManager::Button::Down) ||
        shortcuts.update(mappedInputManager, 2900).triggered)
      fail("Side-button long release leaked into the next activity");
    mappedInputManager.simulatorClearInputFrame();
    // The synthetic release above is not a physical GPIO release, so update
    // once after the frame ends to expire the physical release suppression.
    mappedInputManager.update();
    if (shortcuts.update(mappedInputManager, 3000).triggered) fail("Side-button long action dispatched twice");

    ButtonShortcutController lock;
    lock.toggleQuickLock(4000, QuickLockTrigger::SideUpShort);
    if (lock.tryUnlockSide(4100, true, true, false, true, false, false, false, true, ReaderUtils::SKIP_HOLD_MS) ||
        !lock.isQuickLocked())
      fail("Side-button Quick Lock unlocked on press instead of release");
    if (!lock.tryUnlockSide(4200, false, false, true, true, false, false, false, true, ReaderUtils::SKIP_HOLD_MS) ||
        lock.isQuickLocked())
      fail("Side-button short Quick Lock did not unlock on a fresh release");
    lock.toggleQuickLock(5000, QuickLockTrigger::SideDownLong);
    if (lock.tryUnlockSide(5100, false, false, false, true, true, false, false, true, ReaderUtils::SKIP_HOLD_MS))
      fail("An inherited side-button hold unlocked Quick Lock");
    lock.tryUnlockSide(5200, false, false, false, true, false, false, true, true, ReaderUtils::SKIP_HOLD_MS);
    lock.tryUnlockSide(5300, false, false, false, true, true, true, false, true, ReaderUtils::SKIP_HOLD_MS);
    if (!lock.tryUnlockSide(6000, false, false, false, true, true, false, false, true, ReaderUtils::SKIP_HOLD_MS) ||
        lock.isQuickLocked())
      fail("Side-button long Quick Lock did not unlock on a fresh hold");
    LOG_INF("SMOKE", "Side-button migration and press/release checks passed");
  }

  // Keeps remote-progress.json (first.epub at page 7 of 10) for `bookPath`,
  // as a pull that could not apply it would.
  static bool parkRemoteFixture(const char* bookPath, const float scale = 1.0f) {
    JsonDocument remote;
    if (deserializeJson(remote, Storage.readFile("/remote-progress.json").c_str())) return false;
    KOReaderProgressChange parked;
    parked.document = BookSyncFile::documentId(bookPath);
    parked.percentage = remote["percentage"].as<float>() * scale;
    parked.progress = remote["progress"].as<const char*>();
    parked.device = "Phone";
    parked.timestamp = 2;
    return !parked.document.empty() && SyncParked::park(parked);
  }

  static bool writeProgressSnapshot(const char* bookPath, const char* outputPath = "/progress-result.json") {
    const Epub epub(bookPath, ORBITINK_DATA_DIR);
    EpubReaderUtils::Progress progress;
    if (!EpubReaderUtils::loadProgress(epub, progress, "SMOKE")) return false;
    JsonDocument snapshot;
    snapshot["spine"] = progress.spineIndex;
    snapshot["page"] = progress.pageNumber;
    snapshot["pages"] = progress.pageCount;
    snapshot["offset"] = progress.visibleTextOffset;
    snapshot["hasOffset"] = progress.hasVisibleTextOffset;
    std::string serialized;
    serializeJson(snapshot, serialized);
    return Storage.writeFile(outputPath, serialized.c_str());
  }

  [[noreturn]] static void fail(const char* message) {
    LOG_ERR("SMOKE", "%s", message);
    std::_Exit(2);
  }

  template <typename... Args>
  [[noreturn]] static void fail(const char* format, Args... args) {
    logPrintf("ERR", "SMOKE", format, args...);
    logPrintf("ERR", "SMOKE", "\n");
    std::_Exit(2);
  }

  static void renderCurrentStep(const char* name) {
    LOG_INF("SMOKE", "Rendering %s", name);
    if (activityManager.requestUpdateAndWait() != RequestUpdateResult::Rendered) {
      fail("Render was rejected for %s", name);
    }
    captureGalleryScreen(name);
  }

  // ORBITINK_SIMULATOR_SMOKE_GALLERY=<dir>: every rendered step is also written as a
  // numbered PGM, so one smoke run gives a gallery of the screens it walks through (the
  // screen-coherence review). Off by default; it changes nothing the test checks.
  static void captureGalleryScreen(const char* name) {
    const char* output = std::getenv("ORBITINK_SIMULATOR_SMOKE_GALLERY");
    if (!output) return;
    static int counter = 0;
    std::filesystem::create_directories(output);
    std::string file;
    for (const char* c = name; *c && file.size() < 80; ++c) {
      file += std::isalnum(static_cast<unsigned char>(*c)) ? *c : '_';
    }
    char prefix[8];
    std::snprintf(prefix, sizeof(prefix), "%04d-", counter++);
    const auto path = std::filesystem::path(output) / (std::string(prefix) + file + ".pgm");
    RenderLock lock;
    FILE* image = std::fopen(path.c_str(), "wb");
    if (!image) return;
    const int width = renderer.getScreenWidth();
    const int height = renderer.getScreenHeight();
    std::fprintf(image, "P5\n%d %d\n255\n", width, height);
    for (int y = 0; y < height; ++y) {
      for (int x = 0; x < width; ++x) std::fputc(renderer.isPixelBlack(x, y) ? 0 : 255, image);
    }
    std::fclose(image);
  }

  void queueStep(const char* name, SmokeStep nextStep, int framesToSettle = 3) {
    activeStepName = name;
    settleFrames = framesToSettle;
    step = nextStep;
  }

  void verifyStatusBarFeature() {
    JsonDocument original;
    SETTINGS.toJson(original);
    const auto originalOrientation = renderer.getOrientation();
    SETTINGS.clockDateHasBeenSynced = true;
    SETTINGS.dateFormat = CrossPointSettings::DATE_FORMAT_DAY_MONTH_YEAR_LONG;
    SETTINGS.displayStatusBar.slots = {ReaderStatusBarItem::Clock, ReaderStatusBarItem::Date,
                                       ReaderStatusBarItem::Battery};
    ReaderStatusBarConfig crowded = migrateBottomStatusBar({true, true, true, 1, 2, true, 2, 0, 2});
    crowded.slots[2] = ReaderStatusBarItem::Clock;
    SETTINGS.topReaderStatusBar = crowded;
    SETTINGS.bottomReaderStatusBar = crowded;
    RenderLock lock;
    const auto capture = [&](const std::string& name) { captureStatusBarScreen(name.c_str()); };
    const char* longTitle = "Les paramètres globaux très longs avec descendantes gypsy jumping";
    {
      // A frame keeps its sample even if a new poll becomes due between its two bars.
      renderer.setOrientation(GfxRenderer::Portrait);
      ReaderStatusBarConfig batteryBar;
      batteryBar.slots.fill(ReaderStatusBarItem::Empty);
      batteryBar.slots[ReaderStatusBarConfig::CENTER] = ReaderStatusBarItem::Battery;
      batteryBar.progressBar = CrossPointSettings::HIDE_PROGRESS;
      ReaderStatusBarContent content;
      for (const auto style : {ReaderStatusBarBatteryStyle::IconAndPercent, ReaderStatusBarBatteryStyle::IconOnly,
                               ReaderStatusBarBatteryStyle::PercentOnly}) {
        batteryBar.batteryStyle = style;
        for (const auto position : {ReaderStatusBarPosition::Top, ReaderStatusBarPosition::Bottom}) {
          const auto drawSample = [&](const int percent) {
            content.batteryPercentage = percent;
            renderer.clearScreen();
            GUI.drawReaderStatusBar(renderer, position, content, &batteryBar);
            return hashBytes(renderer.getFrameBuffer(), renderer.getBufferSize());
          };
          const auto low = drawSample(10);
          const auto high = drawSample(90);
          // USB icons intentionally show a fixed lightning bolt, independent of percentage.
          const bool showsPercentage = style != ReaderStatusBarBatteryStyle::IconOnly || !gpio.isUsbConnected();
          if ((showsPercentage && low == high) || drawSample(10) != low) {
            fail("Reader bar ignored its frame's battery snapshot (style=%d, position=%d)", static_cast<int>(style),
                 static_cast<int>(position));
          }
        }
      }
      content.batteryPercentage = 13;
      batteryBar.batteryStyle = ReaderStatusBarBatteryStyle::IconAndPercent;
      renderer.clearScreen();
      GUI.drawReaderStatusBar(renderer, ReaderStatusBarPosition::Top, content, &batteryBar);
      GUI.drawReaderStatusBar(renderer, ReaderStatusBarPosition::Bottom, content, &batteryBar);
      capture("battery-shared-snapshot-13");
      LOG_INF("SMOKE", "Battery frame snapshots verified across both bars and all styles");
    }
    {
      // Centered bars: every separator, then a long title on a bookmarked page.
      renderer.setOrientation(GfxRenderer::Portrait);
      ReaderStatusBarContent content;
      content.bookProgress = 64;
      content.chapterPage = 4;
      content.chapterPageCount = 12;
      content.chapterTitle = "Chapter 3";
      content.timeLeftChapter = "12m";
      content.previewClock = "10:30";
      ReaderStatusBarConfig centeredBar;
      centeredBar.centered = true;
      centeredBar.slots = {ReaderStatusBarItem::Clock,
                           ReaderStatusBarItem::TimeLeftChapter,
                           ReaderStatusBarItem::Empty,
                           ReaderStatusBarItem::TitleChapter,
                           ReaderStatusBarItem::ChapterPageCount,
                           ReaderStatusBarItem::BookProgressPercentage,
                           ReaderStatusBarItem::Battery};
      std::array<uint64_t, static_cast<size_t>(ReaderStatusBarSeparator::Count)> hashes{};
      for (uint8_t sep = 0; sep < hashes.size(); ++sep) {
        centeredBar.separator = static_cast<ReaderStatusBarSeparator>(sep);
        renderer.clearScreen();
        GUI.drawReaderStatusBar(renderer, ReaderStatusBarPosition::Top, content, &centeredBar);
        GUI.drawReaderStatusBar(renderer, ReaderStatusBarPosition::Bottom, content, &centeredBar);
        hashes[sep] = hashBytes(renderer.getFrameBuffer(), renderer.getBufferSize());
        capture("centered-separator-" + std::to_string(sep));
      }
      if (hashes[0] == hashes[1] || hashes[1] == hashes[2] || hashes[0] == hashes[2])
        fail("Centered status bar separators did not change the rendered bar");
      content.chapterTitle = longTitle;
      content.bookmarked = true;
      centeredBar.separator = ReaderStatusBarSeparator::Bullet;
      renderer.clearScreen();
      GUI.drawReaderStatusBar(renderer, ReaderStatusBarPosition::Top, content, &centeredBar);
      GUI.drawReaderStatusBar(renderer, ReaderStatusBarPosition::Bottom, content, &centeredBar);
      capture("centered-long-title-bookmarked");
    }
    for (uint8_t theme = 0; theme < smoke_theme::COUNT; ++theme) {
      if (CrossPointSettings::isRetiredUiTheme(theme)) continue;
      setSmokeTheme(theme);
      UITheme::getInstance().reload();
      for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::PortraitInverted,
                                     GfxRenderer::LandscapeClockwise, GfxRenderer::LandscapeCounterClockwise}) {
        renderer.setOrientation(orientation);
        for (uint8_t uiScale = 0; uiScale < CrossPointSettings::UI_SCALE_COUNT; ++uiScale) {
          SETTINGS.uiScale = uiScale;
          const auto stem =
              "theme-" + std::to_string(theme) + "-o-" + std::to_string(orientation) + "-ui-" + std::to_string(uiScale);
          for (uint8_t size = 0; size < 3; ++size) {
            SETTINGS.displayStatusBarTextSize = size;
            const auto& metrics = UITheme::getInstance().getMetrics();
            const auto name = stem + "-global-" + std::to_string(size);
            // The base lane is the theme's status bar margin: 19 px on the A4, scaled with the
            // other metrics on the Metalio's denser screen.
            if (UITheme::getDisplayStatusBarTextHeight(renderer) >
                metrics.statusBarVerticalMargin + UITheme::getDisplayStatusBarHeightIncrease())
              fail("Global metric enlargement is smaller than the measured font lane");
            const int readerHeight = UITheme::getReaderStatusBarHeight(ReaderStatusBarPosition::Bottom, renderer);
            renderer.clearScreen();
            GUI.drawHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight},
                           longTitle);
            capture(name + "-full");
            renderer.clearScreen();
            if (mappedInputManager.hasTouchHardware())
              TouchHeaderBackButton::drawCompact(renderer, longTitle, false, true);
            else
              CompactHeader::drawTitle(renderer, longTitle, true);
            capture(name + "-compact");
            // The first content row is outlined to make overlap visible in the captures.
            renderer.clearScreen();
            if (mappedInputManager.hasTouchHardware())
              TouchHeaderBackButton::drawCompact(renderer, longTitle, false, true);
            else
              CompactHeader::drawTitle(renderer, longTitle, true);
            const int contentTop = CompactHeader::contentTop(metrics);
            renderer.drawRect(0, contentTop, renderer.getScreenWidth(), 38);
            capture(name + "-content");
            // The clock can change minutes during this large matrix. Keep
            // captures complete, but compare deterministic date/battery pixels.
            const auto clockSlot = SETTINGS.displayStatusBar.slots[0];
            SETTINGS.displayStatusBar.slots[0] = ReaderStatusBarItem::Empty;
            renderer.clearScreen();
            if (mappedInputManager.hasTouchHardware())
              TouchHeaderBackButton::drawCompact(renderer, longTitle, false, true);
            else
              CompactHeader::drawTitle(renderer, longTitle, true);
            const auto globalHash = hashBytes(renderer.getFrameBuffer(), renderer.getBufferSize());
            for (uint8_t readerSize = 0; readerSize < 3; ++readerSize) {
              SETTINGS.statusBarTextSize = readerSize;
              renderer.clearScreen();
              if (mappedInputManager.hasTouchHardware())
                TouchHeaderBackButton::drawCompact(renderer, longTitle, false, true);
              else
                CompactHeader::drawTitle(renderer, longTitle, true);
              if (globalHash != hashBytes(renderer.getFrameBuffer(), renderer.getBufferSize()))
                fail("Reader text size changed global header pixels");
            }
            SETTINGS.displayStatusBar.slots[0] = clockSlot;
            SETTINGS.statusBarTextSize = 0;
            if (readerHeight != UITheme::getReaderStatusBarHeight(ReaderStatusBarPosition::Bottom, renderer))
              fail("Global text size changed the reader's reserved space");
            if (mappedInputManager.hasTouchHardware()) {
              const auto header = TouchHeaderBackButton::compactHeaderRect(renderer);
              const auto target = TouchHeaderBackButton::layout(header);
              if (target.touchRect.height < 68 || target.iconRect.y + target.iconRect.height > header.y + header.height)
                fail("Enlarged global status strip broke the Back/search action target");
            }
            if (uiScale == CrossPointSettings::UI_SCALE_LARGE) {
              renderer.clearScreen();
              const GlobalReadingStats stats{};
              renderGlobalStatsPage(renderer, &mappedInputManager, tr(STR_READING_STATS), stats, true, false);
              capture(name + "-stats");
              const BookReadingStats bookStats{};
              renderPerBookStatsPage(renderer, &mappedInputManager, longTitle, bookStats, 75, false, 0, true, true,
                                     true);
              capture(name + "-book-stats");
              if (!halClock.isAvailable()) {
                renderNoRtcCombinedStatsPage(renderer, &mappedInputManager, longTitle, bookStats, 75, false, 0, stats,
                                             &stats, true);
                capture(name + "-combined-stats");
              }
              renderEditBookDatesPage(renderer, &mappedInputManager, longTitle, bookStats, 0, true);
              capture(name + "-edit-dates");
            }
          }
        }
      }
    }
    // Cached languages stay pinned until reboot. Run the same render matrix
    // for each language through the runner's --language-file boot fixture.
    const auto language = I18N.getLanguage();
    for (uint8_t theme = 0; theme < smoke_theme::COUNT; ++theme) {
      if (CrossPointSettings::isRetiredUiTheme(theme)) continue;
      setSmokeTheme(theme);
      UITheme::getInstance().reload();
      for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::PortraitInverted,
                                     GfxRenderer::LandscapeClockwise, GfxRenderer::LandscapeCounterClockwise}) {
        renderer.setOrientation(orientation);
        for (const uint8_t size : {0, 2}) {
          SETTINGS.displayStatusBarTextSize = size;
          if (UITheme::getDisplayStatusBarTextHeight(renderer) >
              UITheme::getInstance().getMetrics().statusBarVerticalMargin +
                  UITheme::getDisplayStatusBarHeightIncrease())
            fail("Localized status text exceeds the global font lane");
          renderer.clearScreen();
          if (mappedInputManager.hasTouchHardware())
            TouchHeaderBackButton::drawCompact(renderer, tr(STR_STATUS_BAR_TEXT_SIZE), false, true);
          else
            CompactHeader::drawTitle(renderer, tr(STR_STATUS_BAR_TEXT_SIZE), true);
          capture("localized-lang-" + std::to_string(static_cast<int>(language)) + "-theme-" + std::to_string(theme) +
                  "-o-" + std::to_string(orientation) + "-global-" + std::to_string(size));
        }
      }
    }

    setSmokeTheme(smoke_theme::LYRA);
    UITheme::getInstance().reload();
    SETTINGS.uiScale = CrossPointSettings::UI_SCALE_LARGE;
    for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::PortraitInverted,
                                   GfxRenderer::LandscapeClockwise, GfxRenderer::LandscapeCounterClockwise}) {
      renderer.setOrientation(orientation);
      for (uint8_t size = 0; size < 3; ++size) {
        SETTINGS.statusBarTextSize = size;
        for (unsigned mask = 0; mask < 4; ++mask) {
          SETTINGS.topReaderStatusBar.hidden = mask & 1;
          SETTINGS.bottomReaderStatusBar.hidden = mask & 2;
          const auto topSlots = SETTINGS.topReaderStatusBar.slots;
          const auto bottomSlots = SETTINGS.bottomReaderStatusBar.slots;
          JsonDocument persisted;
          SETTINGS.toJson(persisted);
          if (!SETTINGS.saveToFile()) fail("Cannot persist status bar feature settings");
          SETTINGS.topReaderStatusBar.hidden = false;
          SETTINGS.bottomReaderStatusBar.hidden = false;
          SETTINGS.displayStatusBarTextSize = 0;
          if (!smokeLoadSettings()) fail("Cannot reload status bar feature settings");
          if (SETTINGS.topReaderStatusBar.hidden != bool(mask & 1) ||
              SETTINGS.bottomReaderStatusBar.hidden != bool(mask & 2) ||
              SETTINGS.topReaderStatusBar.slots != topSlots || SETTINGS.bottomReaderStatusBar.slots != bottomSlots ||
              SETTINGS.statusBarTextSize != size || SETTINGS.displayStatusBarTextSize != 2)
            fail("Independent visibility/sizes/slots failed disk persistence");
          if ((mask & 1) && ReaderUtils::getTopStatusBarReservedHeight(renderer))
            fail("Hidden top still reserves reader space");
          if ((mask & 2) &&
              (UITheme::getStatusBarHeight(renderer) || UITheme::getProgressBarHeight() ||
               ReaderUtils::getReaderFooterReservedHeight(renderer, true) != SETTINGS.screenMarginVertical))
            fail("Hidden bottom still reserves status or auto-turn space");
          renderer.clearScreen();
          ReaderStatusBarContent content;
          content.previewClock = "12:34";
          content.chapterTitle = longTitle;
          content.timeLeftBook = "3h 40m";
          content.chapterPage = 888;
          content.chapterPageCount = 999;
          content.stablePage = 1234;
          content.stablePageCount = 9999;
          content.bookProgress = 75.12f;
          content.bookmarked = true;
          content.autoTurnLabel = "Auto 20s";
          GUI.drawReaderStatusBar(renderer, ReaderStatusBarPosition::Top, content);
          GUI.drawReaderStatusBar(renderer, ReaderStatusBarPosition::Bottom, content);
          capture("reader-o-" + std::to_string(orientation) + "-size-" + std::to_string(size) + "-hidden-" +
                  std::to_string(mask));
          if (mask == 3) {
            const auto* pixels = renderer.getFrameBuffer();
            if (!std::all_of(pixels, pixels + renderer.getBufferSize(), [](uint8_t b) { return b == 0xff; }))
              fail("Hidden bars drew progress, bookmark or auto-turn pixels");
          }
        }
      }
    }
    renderer.setOrientation(GfxRenderer::Portrait);
    if (!StatusBarFeatureSmokeTest::settings(lock, capture)) fail("Status bar popup controls failed");
    renderer.setOrientation(GfxRenderer::Portrait);
    if (!StatusBarFeatureSmokeTest::txt(lock, capture)) fail("TXT hide/show offset or reopen failed");
    JsonDocument invalid;
    SETTINGS.toJson(invalid);
    invalid["displayStatusBarTextSize"] = 99;
    smokeFromJson(invalid.as<JsonVariantConst>());
    if (SETTINGS.displayStatusBarTextSize != 0) fail("Invalid global status size accepted");
    invalid.remove("displayStatusBarTextSize");
    smokeFromJson(invalid.as<JsonVariantConst>());
    if (SETTINGS.displayStatusBarTextSize != 0) fail("Old settings did not default global size to Small");
    smokeFromJson(original.as<JsonVariantConst>());
    renderer.setOrientation(originalOrientation);
    UITheme::getInstance().reload();
    renderer.clearScreen();
    LOG_INF("SMOKE", "Status bar feature render matrix, independent sizes, hidden geometry and disk reload passed");
  }

  void verifyStatusBarTextSizes() {
    JsonDocument original;
    SETTINGS.toJson(original);
    const auto originalOrientation = renderer.getOrientation();
    const ReaderStatusBarConfig empty{};
    ReaderStatusBarConfig crowded;
    crowded.slots = {ReaderStatusBarItem::Battery,
                     ReaderStatusBarItem::TimeLeftBook,
                     ReaderStatusBarItem::Clock,
                     ReaderStatusBarItem::TitleChapter,
                     ReaderStatusBarItem::ChapterPageCount,
                     ReaderStatusBarItem::StablePageNumber,
                     ReaderStatusBarItem::BookProgressPercentage};
    ReaderStatusBarContent content;
    content.previewOriginY = 100;
    content.previewClock = "12:34";
    content.chapterTitle = "A long chapter title with descenders: gypsy jumping";
    content.timeLeftBook = "3h 40m";
    content.chapterPage = 888;
    content.chapterPageCount = 999;
    content.stablePage = 1234;
    content.stablePageCount = 9999;
    content.bookProgress = 75.12f;
    content.bookmarked = true;
    RenderLock lock;
    for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise}) {
      renderer.setOrientation(orientation);
      int previousHeight = 0;
      uint64_t displayBarHash = 0;
      for (uint8_t size = 0; size < 3; ++size) {
        SETTINGS.statusBarTextSize = size;
        JsonDocument saved;
        SETTINGS.toJson(saved);
        SETTINGS.statusBarTextSize = 0;
        smokeFromJson(saved.as<JsonVariantConst>());
        if (SETTINGS.statusBarTextSize != size) fail("Status bar text size did not survive settings round trip");
        const int height = UITheme::getReaderStatusBarTextHeight(renderer);
        if (height <= previousHeight) fail("Larger status bar text did not reserve more reading space");
        previousHeight = height;
        // Display headers share the drawing path but keep their existing text size.
        ReaderStatusBarContent displayContent;
        displayContent.outsideReader = true;
        displayContent.previewOriginY = 100;
        displayContent.previewClock = "12:34";
        ReaderStatusBarConfig displayConfig;
        displayConfig.slots[0] = ReaderStatusBarItem::Clock;
        displayConfig.slots[6] = ReaderStatusBarItem::Battery;
        renderer.clearScreen();
        GUI.drawReaderStatusBar(renderer, ReaderStatusBarPosition::Top, displayContent, &displayConfig);
        const uint64_t currentDisplayBarHash = hashBytes(renderer.getFrameBuffer(), renderer.getBufferSize());
        if (size == 0)
          displayBarHash = currentDisplayBarHash;
        else if (currentDisplayBarHash != displayBarHash)
          fail("Reader text size changed the Display status bar");
        SETTINGS.topReaderStatusBar = empty;
        SETTINGS.bottomReaderStatusBar = empty;
        if (UITheme::getStatusBarHeight(renderer) ||
            UITheme::getReaderStatusBarHeight(ReaderStatusBarPosition::Top, renderer))
          fail("Text size reserved space for an empty status bar");
        if (ReaderUtils::getReaderFooterReservedHeight(renderer, true) < height + ReaderUtils::STATUS_BAR_TEXT_PADDING)
          fail("Automatic page turn did not reserve its enlarged label");
        SETTINGS.topReaderStatusBar = crowded;
        SETTINGS.bottomReaderStatusBar = crowded;
        for (const auto position : {ReaderStatusBarPosition::Top, ReaderStatusBarPosition::Bottom}) {
          renderer.clearScreen();
          GUI.drawReaderStatusBar(renderer, position, content);
          // Verify the text stays above the reading area (including its existing padding).
          const int end = content.previewOriginY + UITheme::getReaderStatusBarHeight(position, renderer) +
                          ReaderUtils::STATUS_BAR_TEXT_PADDING;
          // Erase the allowed rectangle in logical coordinates, so partial framebuffer
          // bytes at a rotated boundary cannot look like text outside the bar.
          renderer.fillRect(0, 0, renderer.getScreenWidth(), end, false);
          const uint8_t* pixels = renderer.getFrameBuffer();
          if (!std::all_of(pixels, pixels + renderer.getBufferSize(), [](uint8_t byte) { return byte == 0xff; }))
            fail("Status bar text escaped its reserved reading space: size=%u orientation=%u position=%u end=%d", size,
                 static_cast<unsigned>(orientation), static_cast<unsigned>(position), end);
        }
      }
    }
    JsonDocument invalid;
    SETTINGS.toJson(invalid);
    invalid["statusBarTextSize"] = 99;
    SETTINGS.statusBarTextSize = 0;
    smokeFromJson(invalid.as<JsonVariantConst>());
    if (SETTINGS.statusBarTextSize != 0) fail("Invalid status bar text size was not rejected");
    invalid.remove("statusBarTextSize");
    smokeFromJson(invalid.as<JsonVariantConst>());
    if (SETTINGS.statusBarTextSize != 0) fail("Legacy settings did not retain Small status bar text");
    smokeFromJson(original.as<JsonVariantConst>());
    renderer.setOrientation(originalOrientation);
    renderer.clearScreen();
    LOG_INF("SMOKE", "Status bar text sizes, persistence, empty bars, auto-turn and crowded layout passed");
  }

  void verifyLoadingPopupBackdrop() {
    RenderLock lock;
    const auto originalOrientation = renderer.getOrientation();
    for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise,
                                   GfxRenderer::PortraitInverted, GfxRenderer::LandscapeCounterClockwise}) {
      renderer.setOrientation(orientation);
      const int width = renderer.getScreenWidth();
      const int height = renderer.getScreenHeight();
      renderer.clearScreen();
      for (int y = 0; y < height; y += 7) renderer.drawLine(0, y, width - 1, y);
      const size_t bytes = renderer.getRegionByteSize(0, 0, width, height);
      std::vector<uint8_t> before(bytes), after(bytes);
      if (!renderer.copyRegionToBuffer(0, 0, width, height, before.data(), bytes))
        fail("Could not snapshot loading popup backdrop");
      GUI.drawPopup(renderer, tr(STR_LOADING), true);
      if (!renderer.copyRegionToBuffer(0, 0, width, height, after.data(), bytes) || before != after)
        fail("Loading popup changed the underlying framebuffer");
    }
    renderer.setOrientation(originalOrientation);
    renderer.clearScreen();
    LOG_INF("SMOKE", "Loading popup preserves backdrop in all orientations");
  }

  static void verifyWakePowerReaderShortcut() {
    if (!activityManager.isCurrentActivityNamed("EpubReader")) return;
    auto* reader = activityManager.simulatorCurrentActivity();
    const uint8_t savedShort = SETTINGS.shortPwrBtn;
    const uint8_t savedLong = SETTINGS.longPwrBtn;
    const uint8_t savedSlot = SETTINGS.quickActionSlots[0];
    SETTINGS.shortPwrBtn = CrossPointSettings::SHORT_PWRBTN::QUICK_LOCK;
    SETTINGS.longPwrBtn = CrossPointSettings::SHORT_PWRBTN::QUICK_ACTIONS;
    SETTINGS.quickActionSlots[0] = CrossPointSettings::SHORT_PWRBTN::FORCE_REFRESH;

    // Apply the same mapped-input guards as a Power-button wake, then exercise
    // the reader's independent long-press route across the hold and release.
    mappedInputManager.suppressNextPowerRelease();
    mappedInputManager.suppressNextPowerConfirmRelease();
    mappedInputManager.simulatorInjectPress(MappedInputManager::Button::Power);
    mappedInputManager.update();
    delay(SETTINGS.getPowerButtonLongPressDuration() + 10);
    if (!mappedInputManager.isPhysicalPressed(MappedInputManager::Button::Power)) fail("Wake test lost Power hold");
    reader->loop();
    if (reader->blocksGlobalInput()) fail("Wake Power hold opened Quick Actions");

    mappedInputManager.simulatorInjectRelease(MappedInputManager::Button::Power);
    mappedInputManager.update();
    reader->loop();
    if (reader->blocksGlobalInput()) fail("Wake Power release opened Quick Actions");
    mappedInputManager.simulatorClearInputFrame();
    mappedInputManager.update();

    mappedInputManager.simulatorInjectPress(MappedInputManager::Button::Power);
    mappedInputManager.update();
    delay(SETTINGS.getPowerButtonLongPressDuration() + 10);
    reader->loop();
    if (!reader->blocksGlobalInput()) fail("Fresh long Power press did not open Quick Actions");
    mappedInputManager.simulatorInjectRelease(MappedInputManager::Button::Power);
    mappedInputManager.update();
    reader->loop();
    mappedInputManager.simulatorClearInputFrame();
    mappedInputManager.update();
    mappedInputManager.simulatorInjectRelease(MappedInputManager::Button::Back);
    reader->loop();
    mappedInputManager.simulatorClearInputFrame();
    if (reader->blocksGlobalInput()) fail("Wake test could not close Quick Actions");
    SETTINGS.shortPwrBtn = savedShort;
    SETTINGS.longPwrBtn = savedLong;
    SETTINGS.quickActionSlots[0] = savedSlot;
    LOG_INF("SMOKE", "Wake Power hold/release ignored; fresh long press opens Quick Actions");
  }

  // This fork's Cloudflare Access token: what the BookOrbit store keeps, forgets and sends.
  static void verifyBookOrbitCloudflareToken() {
    auto& store = BOOKORBIT_STORE;
    JsonDocument saved;
    store.toJson(saved);

    store.setServerUrl("books.example.com");
    store.setCfClientId("  0123abcd.access\n");
    store.setCfClientSecret(" s3cret\r\n");
    if (store.getCfClientId() != "0123abcd.access" || store.getCfClientSecret() != "s3cret") {
      fail("Cloudflare Access token was not trimmed");
    }
    if (!store.sendsCfAccessToken()) fail("Cloudflare Access token withheld from an https server");
    store.setServerUrl("http://192.168.1.10:3010");
    if (store.sendsCfAccessToken()) fail("Cloudflare Access token offered to a plain http server");

    JsonDocument written;
    store.toJson(written);
    const std::string obfuscated = written["cfClientSecret_obf"] | "";
    if (obfuscated.empty() || obfuscated == "s3cret" || !written["cfClientSecret"].isNull()) {
      fail("Cloudflare Access secret was not written obfuscated");
    }
    store.setCfClientSecret("");
    if (!store.fromJson(written.as<JsonVariantConst>()) || store.getCfClientId() != "0123abcd.access" ||
        store.getCfClientSecret() != "s3cret") {
      fail("Cloudflare Access token did not survive a save and reload");
    }

    // A secret typed into the file by hand is valid base64 without being this device's
    // encoding: it must be dropped, not decoded into random bytes and sent.
    written["cfClientSecret_obf"] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    if (!store.fromJson(written.as<JsonVariantConst>()) || !store.getCfClientSecret().empty()) {
      fail("Cloudflare Access secret was accepted without this device's encoding");
    }

    store.setCfClientSecret("s3cret");
    store.setCfClientId(" ");
    if (!store.getCfClientSecret().empty() || store.sendsCfAccessToken()) {
      fail("Emptying the Cloudflare Access Client ID kept its secret");
    }

    store.fromJson(saved.as<JsonVariantConst>());
    LOG_INF("SMOKE", "BookOrbit Cloudflare Access token contract holds");
  }

  static void verifyCachedHomeProgressMigration() {
    const RecentBook book{"/books/legacy-home-smoke.epub", "Legacy Home smoke", {}, {}};
    const std::string legacy = ORBITINK_DATA_DIR "/epub_" + std::to_string(std::hash<std::string>{}(book.path));
    const std::string current = Epub::cachePathForFilePath(book.path, ORBITINK_DATA_DIR);
    if (legacy == current || Storage.exists(book.path.c_str())) fail("Invalid legacy Home fixture");
    if (!Storage.mkdir(legacy.c_str())) fail("Cannot create legacy Home cache");
    RecentBookProgress::saveCachedEpubPercent(legacy, 42.5f);
    // There is deliberately no EPUB or book.bin. This must migrate and read the
    // tiny saved percentage without attempting to open, parse or index a book.
    if (RecentBookProgress::loadCachedEpubPercent(book) != 42.5f || Storage.exists(legacy.c_str()) ||
        !Storage.exists(current.c_str()) || BookMetadataCache::exists(current))
      fail("Home did not recover legacy cached progress without opening the EPUB");
    const std::string percentFile = current + "/progress_percent.bin";
    const std::string hostPercentFile = "fs_" + percentFile;
    // Force an old timestamp so this check does not depend on filesystem clock resolution.
    const auto oldTime = std::filesystem::file_time_type::clock::now() - std::chrono::hours(24);
    std::filesystem::last_write_time(hostPercentFile, oldTime);
    const auto savedTime = std::filesystem::last_write_time(hostPercentFile);
    RecentBookProgress::saveCachedEpubPercent(current, 42.5001f);
    if (std::filesystem::last_write_time(hostPercentFile) != savedTime)
      fail("Saving the same rounded Home percentage rewrote the cache");
    RecentBookProgress::saveCachedEpubPercent(current, 43.5f);
    if (RecentBookProgress::loadCachedEpubPercent(book) != 43.5f) fail("Changed Home percentage was not saved");
    std::filesystem::resize_file(hostPercentFile, 2);
    RecentBookProgress::saveCachedEpubPercent(current, 43.5f);
    if (RecentBookProgress::loadCachedEpubPercent(book) != 43.5f || std::filesystem::file_size(hostPercentFile) != 7)
      fail("Saving Home percentage did not repair a truncated cache");
    if (!Storage.remove(percentFile.c_str())) fail("Cannot remove Home percent fixture");
    RecentBookProgress::saveCachedEpubPercent(current, 42.5f);
    LOG_INF("SMOKE", "Home percentage skips unchanged writes and repairs missing/truncated caches");
    if (!Storage.mkdir(legacy.c_str())) fail("Cannot recreate stale legacy Home cache");
    RecentBookProgress::saveCachedEpubPercent(legacy, 90.0f);
    if (RecentBookProgress::loadCachedEpubPercent(book) != 42.5f || !Storage.exists(legacy.c_str()))
      fail("Stale legacy progress replaced the current Home cache");
    if (!Storage.removeDir(legacy.c_str()) || !Storage.removeDir(current.c_str())) fail("Cannot remove Home fixtures");
    LOG_INF("SMOKE", "Legacy Home progress migration without EPUB loading passed");
  }

  static uint64_t hashBytes(const uint8_t* bytes, size_t size, uint64_t hash = 14695981039346656037ull) {
    for (size_t i = 0; i < size; ++i) {
      hash ^= bytes[i];
      hash *= 1099511628211ull;
    }
    return hash;
  }

  void verifyBlockFontSizes(const int readerFontId, const char* captureName = "block-font-sizes") {
    RenderLock lock;
    const int baseFont = renderer.getFontIdForSize(readerFontId, 12);
    if (renderer.getFontPointSize(baseFont) != 12) fail("Missing body size");
    for (const uint8_t points : {8, 12, 24, 32, 44}) {
      if (!renderer.isSdCardFont(baseFont) &&
          renderer.getFontPointSize(renderer.getFontIdForSize(baseFont, points)) != points)
        fail("Missing scalable content size %u", unsigned(points));
      const int chosen = renderer.getFontIdForSize(baseFont, points);
      if (!renderer.getFontPointSize(chosen)) fail("Bitmap size missing");
    }
    const std::string path = "/block-font-smoke.xhtml";
    if (!Storage.writeFile(path.c_str(),
                           "<html><body><h1>Heading Heading Heading Heading Heading</h1>"
                           "<p style=\"font-size:150%\">Large Large Large</p><p>Body Body Body</p>"
                           "<p>Body <span style=\"font-size:150%\">Large</span> Body</p>"
                           "<p style=\"font-size:50%\">Small Small Small</p></body></html>"))
      fail("Cannot write block font fixture");
    Epub book("/block-font-smoke.epub", ORBITINK_DATA_DIR);
    CssParser css(ORBITINK_DATA_DIR "/block-font-smoke");
    unsigned checked = 0;
    const int height = std::min(600, renderer.getScreenHeight() - 40);
    ChapterHtmlSlimParser parser(
        book, path, renderer, baseFont, 1.0f, false, false, 1, 320, height, false, false, false, 0,
        [&](std::unique_ptr<Page> page, uint16_t, uint16_t, uint32_t, uint32_t) {
          FsFile file;
          if (!Storage.openFileForWrite("SMOKE", "/block-font-page", file) || !page->serialize(file))
            fail("Cannot save sized page");
          file.close();
          if (!Storage.openFileForRead("SMOKE", "/block-font-page", file)) fail("Cannot reload sized page");
          auto restored = Page::deserialize(file);
          file.close();
          if (!restored) fail("Sized page cache did not round trip");
          int bottom = 0;
          for (const auto& element : restored->elements) {
            if (element->getTag() != TAG_PageLine) continue;
            const auto& line = static_cast<const PageLine&>(*element);
            const auto& block = *line.getBlock();
            if (!block.wordCount()) continue;
            const char* word = block.wordText(0);
            const int requested = std::strcmp(word, "Heading") == 0 ? 24
                                  : std::strcmp(word, "Large") == 0 ? 18
                                  : std::strcmp(word, "Small") == 0 ? 8
                                                                    : 12;
            const int expected = renderer.getFontPointSize(renderer.getFontIdForSize(baseFont, requested));
            if (requested > 12 && expected <= 12) fail("Heading/CSS enlargement did not apply");
            const int actualFont = block.resolvedFontId(renderer, baseFont);
            if (block.getBlockStyle().fontSize != expected || renderer.getFontPointSize(actualFont) != expected ||
                block.getBlockStyle().lineHeight < renderer.getLineHeight(actualFont))
              fail("Sized page metrics mismatch: %s", word);
            for (uint16_t i = 0; i < block.wordCount(); ++i) {
              const char* text = block.wordText(i);
              const int wanted = std::strcmp(text, "Heading") == 0 ? 24
                                 : std::strcmp(text, "Large") == 0 ? 18
                                 : std::strcmp(text, "Small") == 0 ? 8
                                                                   : 12;
              const int chosen = block.wordFontId(renderer, baseFont, i);
              if (renderer.getFontPointSize(chosen) !=
                  renderer.getFontPointSize(renderer.getFontIdForSize(baseFont, wanted)))
                fail("Inline bitmap size was lost in page cache");
              if (block.getBlockStyle().lineHeight < renderer.getLineHeight(chosen)) fail("Inline size height clipped");
            }
            if (line.yPos < bottom || line.yPos + block.getBlockStyle().lineHeight > height)
              fail("Sized page lines overlap or overflow");
            bottom = line.yPos + block.getBlockStyle().lineHeight;
            ++checked;
          }
          renderer.clearScreen();
          restored->renderText(renderer, baseFont, 20, 20);
          captureStatusBarScreen(captureName);
        },
        true, "", "", 0, {}, nullptr, &css);
    if (!parser.parseAndBuildPages() || checked < 3) fail("Block font parser smoke failed");
    WordSelectNavigator navigator;
    WordSelectNavigator::WordInfo word;
    word.textLen = word.lookupLen = 7;
    word.screenX = 20;
    word.screenY = 20;
    word.width = 100;
    word.setLineHeight(60);
    word.fontId = renderer.getFontIdForSize(baseFont, 24);
    navigator.load({word}, {{20, 0, 1}}, "Heading", false);
    bool hit = false;
    navigator.selectWordAtPoint(50, 75, 20, &hit);
    if (!hit) fail("Heading word selection used body height");
    Storage.remove(path.c_str());
    Storage.remove("/block-font-page");
    LOG_INF("SMOKE", "Block font sizes: layout, cache, rendering and selection passed");
  }

  void verifyScalableDropCaps() {
    const std::string htmlPath = "/scalable-drop-cap.xhtml";
    if (!Storage.writeFile(htmlPath.c_str(),
                           "<html><body><p><span style=\"float:left;font-size:2em\">R</span>"
                           "eading should start with a sharp letter. This paragraph wraps alongside the opening "
                           "letter for two lines before returning to the left margin.</p></body></html>"))
      fail("Cannot write scalable drop-cap excerpt");

    Epub book("/scalable-drop-cap.epub", ORBITINK_DATA_DIR);
    CssParser css(book.getCachePath());
    ensureScalableBuiltinFamily(renderer, CrossPointSettings::BITTER);
    for (const uint8_t points : {14, 16, 22}) {
      const int body = scalableBuiltinReaderFontId(CrossPointSettings::BITTER, points);
      if (renderer.getFontPointSize(body) != points) fail("Bitter body font is unavailable at %u pt", unsigned(points));
      const unsigned expected = points == 14 ? 42 : ScalableContentMaxPointSize;
      unsigned caps = 0;
      ChapterHtmlSlimParser parser(
          book, htmlPath, renderer, body, 1.0f, false, false, CrossPointSettings::BOOK_STYLE,
          renderer.getScreenWidth() - 40, renderer.getScreenHeight() - 40, false, false, false, 0,
          [&](std::unique_ptr<Page> page, uint16_t, uint16_t, uint32_t, uint32_t) {
            for (const auto& element : page->elements) {
              if (element->getTag() != TAG_PageDropCap) continue;
              const auto& cap = static_cast<const PageDropCap&>(*element);
              if (std::strcmp(cap.getText(), "R") || cap.getFontSize() != expected)
                fail("Bitter %u pt drop cap used a %u pt glyph, expected %u pt", unsigned(points),
                     unsigned(cap.getFontSize()), expected);
              ++caps;
            }
            renderer.setRenderMode(GfxRenderer::BW);
            renderer.clearScreen();
            page->renderText(renderer, body, 20, 20);
            char name[32];
            std::snprintf(name, sizeof(name), "bitter-drop-cap-%u-pt", unsigned(points));
            captureStatusBarScreen(name);
          },
          true, "", "", 0, {}, nullptr, &css);
      if (!parser.parseAndBuildPages() || caps != 1) fail("Expected one Bitter %u pt drop cap", unsigned(points));
    }
    LOG_INF("SMOKE", "Bitter drop caps use 42/44/44 pt glyphs at 14/16/22 pt body sizes");
  }

  // Bitter ships as an SD pack (/fonts/Bitter/). The runner installs it; this
  // check removes, damages and restores it to prove the Lexend Deca fallback.
  // OrbitInk is the only theme (beta.3 n° 4): settings carry no theme, and a theme stored by
  // an older firmware (Classic, Lyra, Minimal, or one removed earlier) loads, is dropped from
  // the file, and only steers its migrations: Minimal's two-line file rows and the caches of
  // removed themes. The rest of this flow then runs on the button screens (smoke_theme).
  void verifyThemeDefaultsAndUseButtonScreens() {
    constexpr char settingsPath[] = ORBITINK_DATA_DIR "/crossink-settings.json";
    JsonDocument saved;
    SETTINGS.toJson(saved);
    if (!saved["uiTheme"].isNull()) fail("Settings still save a theme choice");
    for (uint8_t value = 0; value < smoke_theme::COUNT + 2; ++value) {
      JsonDocument doc;
      doc.set(saved);
      doc["uiTheme"] = value;
      if (!SETTINGS.fromJson(doc.as<JsonVariantConst>()))
        fail("Settings with stored theme %u did not load", static_cast<unsigned>(value));
    }
    {
      JsonDocument doc;
      doc.set(saved);
      doc["uiTheme"] = static_cast<uint8_t>(CrossPointSettings::STORED_MINIMAL_THEME);
      doc.remove("fileBrowserDisplay");
      doc.remove("fileBrowserPreview");
      SETTINGS.fromJson(doc.as<JsonVariantConst>());
      if (SETTINGS.fileBrowserDisplay != CrossPointSettings::FILE_BROWSER_DISPLAY_2_LINES)
        fail("A Minimal settings file lost its two-line file rows");
    }
    SETTINGS.fromJson(saved.as<JsonVariantConst>());
    // Full load path: a settings file left by a build with Lyra Carousel (4) is saved again
    // without the theme and the carousel snapshots are deleted; one left on Lyra (1) too.
    for (const uint8_t storedTheme : {static_cast<uint8_t>(4), static_cast<uint8_t>(smoke_theme::LYRA)}) {
      RenderLock lock;
      const char* caches[] = {ORBITINK_DATA_DIR "/home_carousel_cache_0.bin",
                              ORBITINK_DATA_DIR "/home_carousel_cache_2.bin",
                              ORBITINK_DATA_DIR "/home_carousel_cache.tmp"};
      const bool carousel = storedTheme == 4;  // Former Lyra Carousel value.
      if (carousel) {
        for (const char* path : caches)
          if (!Storage.writeFile(path, "frame")) fail("Cannot write carousel cache fixture %s", path);
      }
      JsonDocument doc;
      doc.set(saved);
      doc["uiTheme"] = storedTheme;
      std::string json;
      serializeJson(doc, json);
      if (!Storage.writeFile(settingsPath, json.c_str())) fail("Cannot write settings with theme %u", storedTheme);
      if (!SETTINGS.loadFromFile()) fail("Settings with theme %u did not load", storedTheme);
      if (carousel) {
        for (const char* path : caches)
          if (Storage.exists(path)) fail("Carousel cache %s survived the theme migration", path);
      }
      JsonDocument reloaded;
      if (deserializeJson(reloaded, Storage.readFile(settingsPath).c_str()) || !reloaded["uiTheme"].isNull())
        fail("Theme %u was not dropped from the settings file", storedTheme);
    }
    {
      RenderLock lock;
      setSmokeTheme(smoke_theme::LYRA);
      UITheme::getInstance().reload();
      if (!SETTINGS.saveToFile()) fail("Cannot save the smoke test theme");
    }
    activityManager.goHome();
    LOG_INF("SMOKE", "OrbitInk theme default and removed-theme migration passed");
  }

  void verifyBitterSdPack() {
    namespace fs = std::filesystem;
    RenderLock lock;
    const fs::path pack = "fs_/fonts/Bitter";
    const fs::path parked = "fs_/bitter-pack-smoke";
    if (!fs::exists(pack / "Bitter-Regular.ttf")) fail("Smoke fixture lacks the Bitter SD pack");
    const uint8_t savedFamily = SETTINGS.fontFamily;
    const uint8_t savedPoints = SETTINGS.readerFontPointSize;
    SETTINGS.fontFamily = CrossPointSettings::BITTER;
    SETTINGS.readerFontPointSize = 12;
    releaseScalableBuiltinSdFamily(renderer);
    ensureScalableBuiltinFamily(renderer, CrossPointSettings::BITTER);
    if (!scalableBuiltinFamilyReady(CrossPointSettings::BITTER)) fail("Bitter SD pack did not load");
    ensureScalableBuiltinFamily(renderer, CrossPointSettings::LEXENDDECA);
    // Lexend Deca ships deflated in flash: it must inflate and pass its hash.
    if (!scalableBuiltinFamilyReady(CrossPointSettings::LEXENDDECA)) fail("Built-in Lexend Deca did not inflate");
    const int bitter = scalableBuiltinReaderFontId(CrossPointSettings::BITTER, 12);
    const int lexend = scalableBuiltinReaderFontId(CrossPointSettings::LEXENDDECA, 12);
    if (bitter == lexend || renderer.getFontPointSize(bitter) != 12) fail("Bitter SD pack has no 12 pt identity");
    if (!scalableBuiltinSdPackPresent()) fail("Bitter pack presence probe failed");
    sdFontSystem.ensureRegistry();
    if (sdFontSystem.registry().findSummary("Bitter")) fail("Bitter pack was also listed as a custom family");

    const auto expectFallback = [&](const char* why) {
      releaseScalableBuiltinSdFamily(renderer);
      ensureScalableBuiltinFamily(renderer, CrossPointSettings::BITTER);
      if (scalableBuiltinFamilyReady(CrossPointSettings::BITTER)) fail("Bitter loaded with %s", why);
      if (scalableBuiltinReaderFontId(CrossPointSettings::BITTER, 12) != lexend ||
          renderer.getFontPointSize(lexend) != 12 || renderer.getFontMap().count(BITTER_12_FONT_ID) == 0)
        fail("Bitter with %s did not fall back to Lexend Deca (id %d vs %d, %d pt, alias %d)", why,
             scalableBuiltinReaderFontId(CrossPointSettings::BITTER, 12), lexend, renderer.getFontPointSize(lexend),
             int(renderer.getFontMap().count(BITTER_12_FONT_ID)));
      if (SETTINGS.getBuiltInReaderFontId() != lexend) fail("Reader font with %s is not Lexend Deca", why);
      if (SETTINGS.fontFamily != CrossPointSettings::BITTER) fail("Fallback with %s changed the saved font", why);
    };
    fs::rename(pack, parked);
    expectFallback("no pack");
    if (scalableBuiltinSdPackPresent()) fail("Bitter pack presence probe ignored a missing pack");
    fs::create_directories(pack);
    for (const char* face : {"Bitter-Regular.ttf", "Bitter-Bold.ttf", "Bitter-Italic.ttf"})
      fs::copy_file(parked / face, pack / face);
    expectFallback("an incomplete pack");
    fs::copy_file(parked / "Bitter-BoldItalic.ttf", pack / "Bitter-BoldItalic.ttf");
    fs::resize_file(pack / "Bitter-Bold.ttf", fs::file_size(pack / "Bitter-Bold.ttf") / 2);
    expectFallback("a truncated face");
    fs::copy_file(parked / "Bitter-Bold.ttf", pack / "Bitter-Bold.ttf", fs::copy_options::overwrite_existing);
    {
      std::fstream damaged(pack / "Bitter-Italic.ttf", std::ios::binary | std::ios::in | std::ios::out);
      damaged.seekp(2000);
      damaged.write("\xde\xad\xbe\xef\xde\xad\xbe\xef", 8);
    }
    expectFallback("a corrupted face");
    fs::remove_all(pack);
    fs::rename(parked, pack);

    // Restored pack: same content, same layout identity as before.
    sdFontSystem.markRegistryDirty();
    sdFontSystem.ensureLoaded(renderer);
    if (!scalableBuiltinFamilyReady(CrossPointSettings::BITTER) ||
        scalableBuiltinReaderFontId(CrossPointSettings::BITTER, 12) != bitter)
      fail("Restored Bitter pack did not regain its identity");

    // A Bitter family chosen as a custom SD font becomes the built-in choice.
    std::snprintf(SETTINGS.sdFontFamilyName, sizeof(SETTINGS.sdFontFamilyName), "%s", "Bitter");
    SETTINGS.fontFamily = CrossPointSettings::LEXENDDECA;
    int saves = 0;
    sdFontSystem.setSettingsPersistenceCallback([](void* ctx) { ++*static_cast<int*>(ctx); }, &saves);
    sdFontSystem.ensureLoaded(renderer);
    sdFontSystem.setSettingsPersistenceCallback(nullptr, nullptr);
    if (SETTINGS.sdFontFamilyName[0] || SETTINGS.fontFamily != CrossPointSettings::BITTER || saves != 1 ||
        SETTINGS.getReaderFontId() != bitter)
      fail("Custom Bitter selection did not map to the built-in Bitter choice");

    // Repeated family switches: only the family the reader shows stays
    // resident, its size never drifts, and released faces leave no font entry.
    size_t residentBytes[2] = {};
    int lexendFontId = 0;
    for (int round = 0; round < 8; ++round) {
      const bool wantBitter = round % 2 == 0;
      SETTINGS.fontFamily = wantBitter ? CrossPointSettings::BITTER : CrossPointSettings::LEXENDDECA;
      sdFontSystem.ensureLoaded(renderer);
      if (scalableBuiltinFamilyReady(CrossPointSettings::BITTER) != wantBitter ||
          scalableBuiltinFamilyReady(CrossPointSettings::LEXENDDECA) == wantBitter)
        fail("Font switch %d left the wrong built-in families resident", round);
      if (!wantBitter) lexendFontId = scalableBuiltinReaderFontId(CrossPointSettings::LEXENDDECA, 12);
      if (wantBitter && lexendFontId && renderer.getFontMap().count(lexendFontId))
        fail("Released Lexend Deca still has a renderer entry");
      size_t& expected = residentBytes[wantBitter ? 1 : 0];
      const size_t resident = scalableBuiltinResidentBytes();
      if (!expected) expected = resident;
      if (resident != expected) fail("Resident font bytes drifted: %zu then %zu", expected, resident);
    }
    if (residentBytes[0] != 238220 || residentBytes[1] == 0)
      fail("Unexpected resident font sizes: Lexend %zu, Bitter %zu", residentBytes[0], residentBytes[1]);
    LOG_INF("SMOKE", "8 font switches keep one built-in family resident (Lexend %zu B, Bitter %zu B)", residentBytes[0],
            residentBytes[1]);

    SETTINGS.fontFamily = savedFamily;
    SETTINGS.readerFontPointSize = savedPoints;
    sdFontSystem.ensureLoaded(renderer);
    LOG_INF("SMOKE", "Bitter SD pack: load, missing/incomplete/truncated/corrupt fallback, restore passed");
  }

  void verifyPublisherFonts() {
    RenderLock lock;
    verifyScalableDropCaps();
    const auto savedMode = SETTINGS.publisherFonts;
    if (savedMode != static_cast<uint8_t>(PublisherFonts::Accents))
      fail("Fresh settings did not default to Ignore Body Font");
    Epub book(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"), ORBITINK_DATA_DIR);
    if (!book.load()) fail("Cannot open publisher-font fixture");
    const auto settingsPath = book.getCachePath() + "/reader_settings.bin";
    uint8_t record[160]{};
    record[0] = 13;
    record[1] = 1;
    record[155] = 32;  // Publisher-font override bit 21.
    record[159] = 2;
    auto writeSettingsFixture = [&](size_t bytes) {
      auto file = Storage.open(settingsPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC);
      if (!file || file.write(record, bytes) != bytes || !file.sync()) fail("Publisher settings fixture write failed");
      file.close();
    };
    writeSettingsFixture(sizeof(record));
    if (EpubReaderActivity::readBookReaderSettings(book).readerSettings.publisherFonts != 2 ||
        !EpubReaderActivity::saveBookRenderMode(book.getPath(), 0) ||
        EpubReaderActivity::readBookReaderSettings(book).readerSettings.publisherFonts != 2)
      fail("Publisher book setting did not survive reload/save");
    record[0] = 12;
    record[155] = 16;  // Existing character-spacing override bit 20.
    record[158] = 3;
    SETTINGS.publisherFonts = 1;
    writeSettingsFixture(sizeof(record) - 1);
    const auto legacy = EpubReaderActivity::readBookReaderSettings(book);
    if (legacy.readerSettings.characterSpacing != 3 || legacy.readerSettings.publisherFonts != 1 ||
        (legacy.readerSettingsOverrideMask & (1U << 21)))
      fail("Publisher mode broke version 12 inheritance");
    Storage.remove(settingsPath.c_str());
    // Heading/root fonts and inline overrides must not be mistaken for body prose.
    auto* bodyCss = book.getCssParser();
    if (!bodyCss || !bodyCss->loadFromCache()) fail("Cannot load body-font probe CSS");
    const auto probePath = book.getCachePath() + "/body-font-probe.xhtml";
    for (const auto html :
         {"<html><body style=\"font-family:'Publisher Accent'\"><h1>Decorative title</h1>"
          "<p style=\"font-family:'Publisher Body'\">Ordinary paragraph body text.</p></body></html>",
          "<html><body><h1 style=\"font-family:'Publisher Accent'\">Decorative title</h1>"
          "<p><span style=\"font-family:'Publisher Body'\">Ordinary paragraph body text.</span></p></body></html>",
          "<html><body><div style=\"font-family:'Publisher Body'\">Ordinary body text without a p tag.</div>"
          "</body></html>"}) {
      if (!Storage.writeFile(probePath.c_str(), html) ||
          ChapterHtmlSlimParser::publisherBodyFontFamily(probePath, *bodyCss) !=
              CssParser::hashFontFamily("Publisher Body"))
        fail("Body probe selected a decorative font");
    }
    for (const auto html :
         {"<html><body><h1 style=\"font-family:'Publisher Accent'\">Decorative title</h1>"
          "<p style=\"font-family:serif\">Ordinary reader-font body text.</p></body></html>",
          "<html><body style=\"font-family:'Publisher Accent'\"><h1>Heading only</h1></body></html>"}) {
      if (!Storage.writeFile(probePath.c_str(), html) ||
          ChapterHtmlSlimParser::publisherBodyFontFamily(probePath, *bodyCss) != 0)
        fail("Body probe invented a publisher body font");
    }
    Storage.remove(probePath.c_str());
    bodyCss->clear();
    const int readerFont = sdFontSystem.ensureBuiltInReaderFont(renderer);
    for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise}) {
      renderer.setOrientation(orientation);
      for (uint8_t mode = 0; mode < 3; ++mode) {
        SETTINGS.publisherFonts = mode;
        bookFontSystem.close();
        for (unsigned i = 0; i < 32; ++i)
          Storage.remove((book.getCachePath() + "/publisher-font-" + std::to_string(i)).c_str());
        bookFontSystem.ensure(book, renderer, mode != 0);
        if (bookFontSystem.requestedFaces()) fail("Opening book eagerly requested fonts");
        auto spec = SETTINGS.readerRenderSpec(renderer.getScreenWidth() - 40, renderer.getScreenHeight() - 40);
        spec.publisherFontSignature = mode ? bookFontSystem.signature() : 0;
        Section section(book, 0, renderer, "-publisher-smoke");
        if (!section.createSectionFile(spec) || !section.loadSectionFile(spec)) fail("Publisher layout/cache failed");
        if (!ReaderDrawerLayoutSmokeTest::verifyPublisherBodyFont(
                lock, book, section, mode, [&](const std::string& name) { captureStatusBarScreen(name.c_str()); }))
          fail("Publisher body font name, disabled row or reader fallback failed");
        bool publisherWord = false, readerWord = false;
        for (uint16_t index = 0; index < section.pageCount; ++index) {
          section.currentPage = index;
          auto page = section.loadPageFromSectionFile();
          if (!page) fail("Publisher page cache failed");
          for (const auto& element : page->elements) {
            if (element->getTag() != TAG_PageLine) continue;
            const auto& text = *static_cast<const PageLine&>(*element).getBlock();
            for (uint16_t word = 0; word < text.wordCount(); ++word) {
              const int id = text.wordFontId(renderer, readerFont, word);
              const uint8_t points = renderer.getFontPointSize(id);
              const bool isReader = id == renderer.getFontIdForSize(readerFont, points);
              publisherWord |= !isReader;
              readerWord |= isReader;
            }
          }
          renderer.setRenderMode(GfxRenderer::BW);
          renderer.clearScreen();
          page->renderText(renderer, readerFont, 20, 20);
          char capture[72];
          std::snprintf(capture, sizeof(capture), "publisher-mode-%u-orientation-%u-page-%u", unsigned(mode),
                        unsigned(orientation), unsigned(index));
          captureStatusBarScreen(capture);
        }
        if (mode == 0 && (publisherWord || !readerWord)) fail("Off changed the reader font");
        if (mode == 1 && (!publisherWord || !readerWord)) fail("Ignore Body Font did not retain the reader body font");
        if (mode == 2 && (!publisherWord || readerWord)) fail("All Text did not use publisher fonts");
        if (mode == 1 && Storage.exists((book.getCachePath() + "/publisher-font-0").c_str()))
          fail("Ignore Body Font extracted the ignored body face");
        if (mode == 2) {
          Section incremental(book, 0, renderer, "-publisher-body-incremental");
          if (!incremental.startBuild(spec) || !incremental.buildSomeMore(1) ||
              incremental.publisherBodyFontFamily() != CssParser::hashFontFamily("Publisher Body"))
            fail("Incremental body font probe failed");
          while (incremental.isBuilding()) {
            if (!incremental.buildSomeMore(1)) fail("Body font probe prevented incremental build resume");
          }
          if (!incremental.loadSectionFile(spec) || incremental.pageCount != section.pageCount)
            fail("Body font probe changed incremental pages");
        }
        const uint32_t requested = bookFontSystem.requestedFaces();
        bookFontSystem.close();
        bookFontSystem.ensure(book, renderer, mode != 0);
        if (bookFontSystem.requestedFaces() || !section.loadSectionFile(spec) ||
            bookFontSystem.requestedFaces() != requested)
          fail("Publisher cache did not restore its demanded families");
        auto changed = spec;
        changed.publisherFontSignature ^= 1;
        if (section.loadSectionFile(changed)) fail("Publisher font identity did not invalidate section cache");
      }
    }
    bookFontSystem.close();
    SETTINGS.publisherFonts = 1;
    for (unsigned i = 0; i < 32; ++i)
      Storage.remove((book.getCachePath() + "/publisher-font-" + std::to_string(i)).c_str());
    {
      // The two reconstructions draw the reader status bar, clock included.
      const SimulatorWallClock::Freeze sameMinute;
      if (!EpubReaderActivity::drawCurrentPageToBuffer(book.getPath(), renderer))
        fail("Publisher sleep-page reconstruction failed");
      bool extracted = false;
      for (unsigned i = 1; i < 32; ++i)
        extracted |= Storage.exists((book.getCachePath() + "/publisher-font-" + std::to_string(i)).c_str());
      if (!extracted || bookFontSystem.signature() || bookFontSystem.requestedFaces())
        fail("Sleep reconstruction did not load and release publisher fonts");
      const auto sleepPageHash = hashBytes(renderer.getFrameBuffer(), renderer.getBufferSize());
      if (!EpubReaderActivity::drawCurrentPageToBuffer(book.getPath(), renderer) ||
          sleepPageHash != hashBytes(renderer.getFrameBuffer(), renderer.getBufferSize()))
        fail("Publisher sleep page changed when reopening its cache");
    }
    const auto globalRows = buildReaderSettingsParentList(getSettingsList());
    if (std::any_of(globalRows.begin(), globalRows.end(),
                    [](const auto& row) { return row.valuePtr == &CrossPointSettings::publisherFonts; }))
      fail("Publisher fonts remained in the global Reader parent menu");
    const auto fontRows = buildReaderFontSettingsList(getSettingsList());
    const auto publisherRow = std::find_if(fontRows.begin(), fontRows.end(), [](const auto& row) {
      return row.valuePtr == &CrossPointSettings::publisherFonts;
    });
    if (publisherRow == fontRows.end()) fail("Global Publisher fonts setting is missing from Font Options");
    const int publisherIndex = static_cast<int>(std::distance(fontRows.begin(), publisherRow)) + 1;
    const std::string savedFamily = SETTINGS.sdFontFamilyName;
    lock.unlock();  // Opening Font Options takes its own render lock.
    for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise}) {
      for (const bool useTtf : {false, true}) {
        const char* family = std::getenv("ORBITINK_SIMULATOR_SMOKE_FONT_FAMILY");
        if (useTtf && !family) continue;
        std::snprintf(SETTINGS.sdFontFamilyName, sizeof(SETTINGS.sdFontFamilyName), "%s", useTtf ? family : "");
        renderer.setOrientation(orientation);
        SETTINGS.publisherFonts = 1;
        SettingsActivity globalSettings(renderer, mappedInputManager);
        globalSettings.onEnter();
        const auto release = [&](MappedInputManager::Button button) {
          mappedInputManager.simulatorInjectRelease(button);
          globalSettings.loop();
          mappedInputManager.simulatorClearInputFrame();
        };
        release(MappedInputManager::Button::Confirm);  // Display tab to Reader tab.
        release(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        release(MappedInputManager::Button::Confirm);  // Reader > Font Options.
        RenderLock globalLock;
        globalSettings.render(std::move(globalLock));
        const int expectedIndex = publisherIndex + (useTtf ? 1 : 0);
        for (int i = 1; i < expectedIndex; ++i)
          release(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        if (globalSettings.simulatorCategoryIndex() != 1 || globalSettings.simulatorSelectedIndex() != expectedIndex)
          fail("Global Publisher fonts row was not reachable in Font Options");
        globalSettings.render(std::move(globalLock));
        char globalCapture[72];
        std::snprintf(globalCapture, sizeof(globalCapture), "publisher-global-ttf-%u-orientation-%u", unsigned(useTtf),
                      unsigned(orientation));
        captureStatusBarScreen(globalCapture);
        release(MappedInputManager::Button::Confirm);
        if (!globalSettings.simulatorOptionPopupActive()) fail("Global Publisher fonts picker did not open");
        globalSettings.render(std::move(globalLock));
        std::snprintf(globalCapture, sizeof(globalCapture), "publisher-global-options-ttf-%u-orientation-%u",
                      unsigned(useTtf), unsigned(orientation));
        captureStatusBarScreen(globalCapture);
        release(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        mappedInputManager.simulatorInjectPress(MappedInputManager::Button::Confirm);
        globalSettings.loop();
        mappedInputManager.simulatorClearInputFrame();
        release(MappedInputManager::Button::Confirm);
        if (SETTINGS.publisherFonts != 2) fail("Global Publisher fonts picker did not apply All Text");
        globalSettings.onExit();
      }
      std::snprintf(SETTINGS.sdFontFamilyName, sizeof(SETTINGS.sdFontFamilyName), "%s", savedFamily.c_str());
      RenderLock menuLock;
      renderer.setOrientation(orientation);
      for (uint8_t mode = 0; mode < 3; ++mode) {
        SETTINGS.publisherFonts = mode;
        ReaderDrawerState state;
        state.tab = ReaderDrawerTab::Font;
        const auto catalog = makeReaderDrawerCatalog({});
        const auto& rows = catalog[static_cast<size_t>(state.tab)];
        state.selectedIndex = 1;
        state.rootTopIndex[static_cast<size_t>(state.tab)] = 0;
        if (rows.items[state.selectedIndex] != ReaderDrawerCatalogItem::PublisherFonts)
          fail("Publisher menu row missing");
        EpubReaderDrawerActivity editor(renderer, mappedInputManager, {}, nullptr, 0.0f, 0, 0, false, false, false,
                                        false, false, false, false, false, true, true, 0, 0, 5, false, nullptr, nullptr,
                                        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, 0, false,
                                        nullptr, nullptr, state);
        editor.onEnter();
        renderer.clearScreen();
        editor.render(std::move(menuLock));
        char capture[64];
        std::snprintf(capture, sizeof(capture), "publisher-menu-%u-orientation-%u", unsigned(mode),
                      unsigned(orientation));
        captureStatusBarScreen(capture);
        mappedInputManager.simulatorInjectRelease(MappedInputManager::Button::Confirm);
        editor.loop();
        mappedInputManager.simulatorClearInputFrame();
        editor.render(std::move(menuLock));
        if (editor.simulatorState().pane != ReaderDrawerPane::EnumOptions ||
            editor.simulatorState().selectedIndex != mode)
          fail("Publisher menu did not open the current choice");
        std::snprintf(capture, sizeof(capture), "publisher-options-%u-orientation-%u", unsigned(mode),
                      unsigned(orientation));
        captureStatusBarScreen(capture);
        editor.onExit();
      }
    }
    bookFontSystem.close();
    if (renderer.resolveBookFont(readerFont, CssParser::hashFontFamily("Publisher Body")) != readerFont)
      fail("Publisher fonts survived close");
    SETTINGS.publisherFonts = savedMode;
    renderer.setOrientation(GfxRenderer::Portrait);
    LOG_INF("SMOKE", "Publisher fonts: modes, orientations, cache identity and cleanup passed");
  }

  void verifyBitmapBook(const int fontId, const char* label) {
    if (!std::getenv("ORBITINK_SIMULATOR_SMOKE_FONT_SIZE_BOOK")) return;
    const char* initial = std::getenv("ORBITINK_SIMULATOR_SMOKE_FONT_SIZE_INITIAL");
    if (!initial) initial = "R";
    RenderLock lock;
    Epub book(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"), ORBITINK_DATA_DIR);
    if (!book.load()) fail("Cannot load supplied font-size book");
    unsigned dropCaps = 0, pages = 0;
    for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise}) {
      renderer.setOrientation(orientation);
      auto spec = SETTINGS.readerRenderSpec(renderer.getScreenWidth() - 40, renderer.getScreenHeight() - 40);
      spec.fontId = fontId;
      spec.embeddedStyle = true;
      spec.paragraphAlignment = CrossPointSettings::BOOK_STYLE;
      for (int spine = 0; spine < book.getSpineItemsCount(); ++spine) {
        Section section(book, spine, renderer, "-font-size-smoke");
        if (!section.loadSectionFile(spec) && (!section.createSectionFile(spec) || !section.loadSectionFile(spec)))
          fail("Supplied book section failed: %d", spine);
        for (uint16_t index = 0; index < section.pageCount; ++index) {
          section.currentPage = index;
          auto page = section.loadPageFromSectionFile();
          if (!page) fail("Supplied book page cache failed: %d/%u", spine, unsigned(index));
          for (const auto& element : page->elements) {
            if (element->getTag() == TAG_PageDropCap) {
              const auto& cap = static_cast<const PageDropCap&>(*element);
              if (std::strcmp(cap.getText(), initial)) fail("Opening drop cap lost its letter");
              ++dropCaps;
            }
          }
          renderer.setRenderMode(GfxRenderer::BW);
          renderer.clearScreen();
          if (auto* cache = renderer.getFontCacheManager()) {
            FontCacheManager::PrewarmScope scope(*cache, FontCacheManager::PreparationPolicy::Normal);
            page->renderText(renderer, fontId, 20, 20);
            if (!scope.endScanAndPrewarm()) fail("Supplied book page prewarm failed");
            page->renderText(renderer, fontId, 20, 20);
          } else {
            page->renderText(renderer, fontId, 20, 20);
          }
          char name[96];
          std::snprintf(name, sizeof(name), "publisher-%s-o%u-s%d-p%u", label, unsigned(orientation), spine,
                        unsigned(index));
          captureStatusBarScreen(name);
          ++pages;
        }
      }
    }
    if (dropCaps != 2) fail("Supplied book opening drop cap missing after layout/cache");
    LOG_INF("SMOKE", "Supplied book %s: %u pages rendered, opening drop cap preserved in both orientations", label,
            pages);
  }

  // Pagination fingerprint (beta.5 O-09): for every page of the --book EPUB, with each
  // built-in reader family at two sizes and in two orientations, one line with a hash of the
  // laid-out page (Page::serialize: elements, positions, text, styles) and a hash of the
  // rendered framebuffer. Nothing is judged here: scripts/pagination_fingerprint.py compares the
  // files of two commits, so a change of layout or of pixels is found before it ships.
  class HashPrint final : public Print {
   public:
    uint64_t hash = 1469598103934665603ULL;
    size_t write(const uint8_t byte) override {
      hash = (hash ^ byte) * 1099511628211ULL;
      return 1;
    }
  };

  static uint64_t fnv1a(const uint8_t* data, const size_t size) {
    uint64_t hash = 1469598103934665603ULL;
    for (size_t i = 0; i < size; ++i) hash = (hash ^ data[i]) * 1099511628211ULL;
    return hash;
  }

  void tickPaginationFingerprint() {
    if (!activityManager.isCurrentActivityNamed("Home")) {
      if (++traceWaitTicks > 600) fail("Home did not open");
      return;
    }
    const char* outputPath = std::getenv("ORBITINK_SIMULATOR_SMOKE_PAGINATION_FINGERPRINT");
    FILE* output = std::fopen(outputPath, "w");
    if (!output) fail("Cannot write the pagination fingerprint to %s", outputPath);
    RenderLock lock;
    Epub book(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"), ORBITINK_DATA_DIR);
    if (!book.load()) fail("Cannot load the fingerprint book");
    std::fprintf(output, "family\tpoints\torientation\tspine\tpage\tpages\telements\tlayout\tpixels\n");
    const uint8_t savedFamily = SETTINGS.fontFamily;
    const uint8_t savedPoints = SETTINGS.readerFontPointSize;
    unsigned pages = 0;
    for (uint8_t family = 0; family < CrossPointSettings::BUILTIN_FONT_COUNT; ++family) {
      for (const uint8_t points : {uint8_t{12}, uint8_t{16}}) {
        SETTINGS.fontFamily = family;
        SETTINGS.readerFontPointSize = points;
        sdFontSystem.ensureLoaded(renderer);
        const int fontId = SETTINGS.getReaderFontId();
        for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise}) {
          renderer.setOrientation(orientation);
          auto spec = SETTINGS.readerRenderSpec(renderer.getScreenWidth() - 40, renderer.getScreenHeight() - 40);
          spec.fontId = fontId;
          char suffix[32];
          std::snprintf(suffix, sizeof(suffix), "-fp-%u-%u-%u", unsigned(family), unsigned(points),
                        unsigned(orientation));
          for (int spine = 0; spine < book.getSpineItemsCount(); ++spine) {
            Section section(book, spine, renderer, suffix);
            // Always lay out afresh: a cached section from another build must never be compared.
            if (!section.createSectionFile(spec) || !section.loadSectionFile(spec))
              fail("Fingerprint section failed: family %u, %u pt, spine %d", unsigned(family), unsigned(points), spine);
            for (uint16_t index = 0; index < section.pageCount; ++index) {
              section.currentPage = index;
              auto page = section.loadPageFromSectionFile();
              if (!page) fail("Fingerprint page failed: spine %d page %u", spine, unsigned(index));
              HashPrint layout;
              if (!page->serialize(layout))
                fail("Fingerprint page did not serialize: spine %d page %u", spine, unsigned(index));
              renderer.setRenderMode(GfxRenderer::BW);
              renderer.clearScreen();
              page->render(renderer, fontId, 20, 20);
              const uint64_t pixels = fnv1a(renderer.getFrameBuffer(), renderer.getBufferSize());
              std::fprintf(output, "%u\t%u\t%u\t%d\t%u\t%u\t%u\t%016llx\t%016llx\n", unsigned(family), unsigned(points),
                           unsigned(orientation), spine, unsigned(index), unsigned(section.pageCount),
                           unsigned(page->elements.size()), static_cast<unsigned long long>(layout.hash),
                           static_cast<unsigned long long>(pixels));
              ++pages;
            }
          }
        }
      }
    }
    SETTINGS.fontFamily = savedFamily;
    SETTINGS.readerFontPointSize = savedPoints;
    renderer.setOrientation(GfxRenderer::Portrait);
    std::fclose(output);
    LOG_INF("SMOKE", "Simulator smoke test passed: pagination fingerprint of %u pages", pages);
    std::_Exit(0);
  }

  void verifyCpfontHeadingSizes(const char* family) {
    RenderLock lock;
    const std::string cssPath = "/cpfont-headings.css";
    if (!Storage.writeFile(cssPath.c_str(), "h1 { font-size: 1.33em; } h2 { font-size: 1.17em; }"))
      fail("Cannot write heading stylesheet");
    CssParser css(ORBITINK_DATA_DIR);
    FsFile file;
    if (!Storage.openFileForRead("SMOKE", cssPath, file) || !css.loadFromStream(file))
      fail("Cannot parse heading stylesheet");
    file.close();
    if (!css.saveToCache()) fail("Cannot cache heading stylesheet");
    css.clear();
    sdFontSystem.setContentSizeScales(css.contentFontSizeScales());
    SETTINGS.readerFontPointSize = 10;
    sdFontSystem.ensureLoaded(renderer);
    const int body = SETTINGS.getReaderFontId();
    if (renderer.getFontPointSize(body) != 10 || renderer.getFontPointSize(renderer.getFontIdForSize(body, 13)) != 13 ||
        renderer.getFontPointSize(renderer.getFontIdForSize(body, 12)) != 12)
      fail("Publisher heading sizes did not match the stylesheet");
    const std::string htmlPath = "/cpfont-headings.xhtml";
    if (!Storage.writeFile(htmlPath.c_str(),
                           "<html><body><h1>Chapter Length</h1>"
                           "<h2>Among Oddly Engineered Audio</h2><p>Body text at ten points.</p></body></html>"))
      fail("Cannot write heading excerpt");
    Epub book("/cpfont-headings.epub", ORBITINK_DATA_DIR);
    if (!css.loadFromCache()) fail("Cannot load heading CSS");
    unsigned headings = 0;
    ChapterHtmlSlimParser parser(
        book, htmlPath, renderer, body, 1.0f, false, false, 1, 400, 700, false, false, false, 0,
        [&](std::unique_ptr<Page> page, uint16_t, uint16_t, uint32_t, uint32_t) {
          for (const auto& element : page->elements) {
            if (element->getTag() != TAG_PageLine) continue;
            const auto& block = *static_cast<const PageLine&>(*element).getBlock();
            if (!block.wordCount()) continue;
            const char* word = block.wordText(0);
            const unsigned size = !std::strcmp(word, "Chapter") ? 13 : !std::strcmp(word, "Among") ? 12 : 10;
            if (block.getBlockStyle().fontSize != size) fail("Heading layout used the wrong size");
            if (size != 10) ++headings;
          }
          renderer.setRenderMode(GfxRenderer::BW);
          renderer.clearScreen();
          page->renderText(renderer, body, 20, 20);
          captureStatusBarScreen("cpfont-publisher-headings");
        },
        true, "", "", 0, {}, nullptr, &css);
    if (!parser.parseAndBuildPages() || headings != 2) fail("Publisher heading excerpt did not render");
    css.clear();
    sdFontSystem.releaseLoadedFont(renderer);
    sdFontSystem.ensureLoaded(renderer);
    if (SETTINGS.getReaderFontId() != body) fail("Heading-size identity changed on reload");
    const auto dictionary = sdFontSystem.activateDictionaryFont(renderer, family, 8);
    if (!dictionary.usingDictionaryFont || sdFontSystem.restoreReaderFont(renderer) != body)
      fail("Dictionary return lost the publisher heading sizes");
    SETTINGS.readerFontPointSize = 12;
    sdFontSystem.ensureLoaded(renderer);
    const int resized = SETTINGS.getReaderFontId();
    if (renderer.getFontPointSize(renderer.getFontIdForSize(resized, 16)) != 16 ||
        renderer.getFontPointSize(renderer.getFontIdForSize(resized, 14)) != 14)
      fail("Heading targets did not follow the new body size");
    sdFontSystem.setContentSizeScales({512, 192});
    sdFontSystem.ensureLoaded(renderer);
    LOG_INF("SMOKE", "Publisher cpfont headings: sizes, layout, reload, dictionary and resize passed");
  }

  void verifyFontCacheIdentity() {
    RenderLock lock;
    const char* family = std::getenv("ORBITINK_SIMULATOR_SMOKE_FONT_FAMILY");
    Epub book(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"), ORBITINK_DATA_DIR);
    if (!family || !book.load() || book.getSpineItemsCount() == 0) fail("Font identity fixtures unavailable");
    std::snprintf(SETTINGS.sdFontFamilyName, sizeof(SETTINGS.sdFontFamilyName), "%s", family);
    SETTINGS.readerFontPointSize = 17;
    sdFontSystem.setContentSizeScales({512, 192});
    sdFontSystem.ensureLoaded(renderer);
    const int original = SETTINGS.getReaderFontId();
    if (!renderer.isSdCardFont(original) || renderer.getFontPointSize(original) != 17 ||
        renderer.getFontPointSize(renderer.getFontIdForSize(original, 14)) != 14 ||
        renderer.getFontPointSize(renderer.getFontIdForSize(original, 21)) != 21)
      fail("Font identity requires installed bitmap sizes 14, 17 and 21");
    auto spec = SETTINGS.readerRenderSpec(renderer.getScreenWidth() - 40, renderer.getScreenHeight() - 40);
    spec.fontId = original;
    Section section(book, std::min(4, book.getSpineItemsCount() - 1), renderer, "-font-identity-smoke");
    if (!section.createSectionFile(spec) || !section.loadSectionFile(spec)) fail("Cannot create font identity cache");
    renderer.ensureSdCardFontReady(original, "Cache identity probe", 0x01);
    for (unsigned pass = 0; pass < 4; ++pass) {
      // At 17pt both policies choose 14/21pt, in opposite admission order.
      sdFontSystem.releaseRegistry();
      sdFontSystem.setContentSizeScales(pass % 2 ? std::array<uint16_t, 2>{512, 192}
                                                 : std::array<uint16_t, 2>{192, 363});
      sdFontSystem.ensureLoaded(renderer);
      const int current = SETTINGS.getReaderFontId();
      if (current != original || !renderer.getSdCardFonts().at(current)->hasAdvanceTable())
        fail("Equivalent size hints reloaded the active font or changed its identity");
      spec.fontId = current;
      if (!section.loadSectionFile(spec)) fail("Equivalent size hints rejected cached pages");
    }
    // A genuinely different font-size set must still invalidate the layout.
    sdFontSystem.setContentSizeScales({256, 256});
    sdFontSystem.ensureLoaded(renderer);
    spec.fontId = SETTINGS.getReaderFontId();
    if (spec.fontId == original || section.loadSectionFile(spec)) fail("Changed size set reused stale layout");
    sdFontSystem.setContentSizeScales({192, 363});
    sdFontSystem.ensureLoaded(renderer);
    spec.fontId = SETTINGS.getReaderFontId();
    if (spec.fontId != original) fail("Restored font set lost its cache identity");
    // Section removes an incompatible file when rejecting the changed set.
    if (!section.createSectionFile(spec) || !section.loadSectionFile(spec)) fail("Cannot rebuild restored font cache");
    renderer.ensureSdCardFontReady(original, "Cache identity probe", 0x01);
    sdFontSystem.markRegistryDirty();
    sdFontSystem.ensureLoaded(renderer);
    if (SETTINGS.getReaderFontId() != original || renderer.getSdCardFonts().at(original)->hasAdvanceTable())
      fail("Font file invalidation did not force reload");
    LOG_INF("SMOKE", "Font identity: equivalent requests reuse fonts/pages; changed sets and files reload");
  }

  void verifyBitmapFontSizes() {
    const auto orientation = renderer.getOrientation();
    verifyBlockFontSizes(sdFontSystem.ensureBuiltInReaderFont(renderer), "s3-scalable");
    if (renderer.getFontPointSize(UI_12_FONT_ID) != 0 || renderer.getFontIdForSize(UI_12_FONT_ID, 24) != UI_12_FONT_ID)
      fail("Reader sizing changed UI fonts");
    if (const char* family = std::getenv("ORBITINK_SIMULATOR_SMOKE_FONT_FAMILY")) {
      std::snprintf(SETTINGS.sdFontFamilyName, sizeof(SETTINGS.sdFontFamilyName), "%s", family);
      SETTINGS.readerFontPointSize = 12;
      sdFontSystem.ensureLoaded(renderer);
      const int original = SETTINGS.getReaderFontId();
      if (!renderer.isSdCardFont(original)) fail("Bitmap SD family not loaded");
      renderer.setOrientation(GfxRenderer::Portrait);
      verifyBlockFontSizes(original, "bitmap-sd");
      renderer.setOrientation(GfxRenderer::LandscapeClockwise);
      verifyBlockFontSizes(original, "bitmap-sd-landscape");
      renderer.setOrientation(orientation);
      sdFontSystem.releaseLoadedFont(renderer);
      sdFontSystem.ensureLoaded(renderer);
      if (SETTINGS.getReaderFontId() != original) fail("Bitmap SD size identity changed on reload");
      verifyBlockFontSizes(original, "bitmap-sd-reloaded");
      if (renderer.getFontPointSize(renderer.getFontIdForSize(original, 8)) >= 12)
        fail("Bitmap SD shrinking unavailable");
      const auto dictionary = sdFontSystem.activateDictionaryFont(renderer, family, 8);
      if (!dictionary.usingDictionaryFont || dictionary.fontId == original) fail("Bitmap dictionary font did not swap");
      if (sdFontSystem.restoreReaderFont(renderer) != original) fail("Bitmap dictionary return lost content sizes");
      verifyBlockFontSizes(original, "bitmap-sd-dictionary-return");
      verifyBitmapBook(original, "sd12");
      if (std::getenv("ORBITINK_SIMULATOR_SMOKE_CPFONT_HEADINGS")) verifyCpfontHeadingSizes(family);
    }
    renderer.setOrientation(orientation);
    LOG_INF("SMOKE", "Bitmap size snapping, page cache and selection passed");
  }

  void tickFileBrowserSyncReturn() {
    const char* contextMenu = std::getenv("ORBITINK_SIMULATOR_SMOKE_CONTEXT_MENU_SYNC_RETURN");
    const bool fromLibrary = contextMenu && std::string_view(contextMenu) == "library";
    const bool fromHomeDrawer = contextMenu && std::string_view(contextMenu) == "home-drawer";
    const char* phase = std::getenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_PHASE");
    if (!phase) {
      const char* bookPath = std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK");
      if (!bookPath || !Storage.exists(bookPath)) fail("Browser sync book fixture missing");
      for (int row = 0; row < 24; ++row) {
        const std::string path = "/books/a-sync-fixture-" + std::to_string(row) + ".txt";
        if (!Storage.writeFile(path.c_str(), "Fixture")) fail("Cannot create browser row fixture");
      }
      APP_STATE.openEpubPath = bookPath;
      if (!APP_STATE.saveToFile()) fail("Cannot save browser sync book path");
      KOREADER_STORE.setCredentials("smoke", "smoke");
      // This fork has no default KOReader server: without one, Sync Book opens its settings.
      KOREADER_STORE.setServerUrl("http://kosync.invalid");
      if (!KOREADER_STORE.saveToFile()) fail("Cannot save browser sync credentials");
      if (fromLibrary) {
        RECENT_BOOKS.addOrUpdateBook(bookPath, "Sync EPUB", "", "");
        for (int row = 0; row < 12; ++row) {
          const std::string path = "/books/a-sync-fixture-" + std::to_string(row) + ".txt";
          RECENT_BOOKS.addOrUpdateBook(path, "Sync fixture", "", "");
        }
        if (!RECENT_BOOKS.saveToFile()) fail("Cannot save Library sync fixture");
        activityManager.goToLibrary();
      } else if (fromHomeDrawer) {
        // The drawer syncs the last opened book: open it once, as a reader would have.
        RECENT_BOOKS.addOrUpdateBook(bookPath, "Sync EPUB", "", "");
        activityManager.goToReader(bookPath);
      } else {
        activityManager.goToFileBrowser(bookPath);
      }
      setenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_PHASE", fromHomeDrawer ? "warm-book" : "launch", 1);
      settleFrames = 4;
      return;
    }
    if (std::string_view(phase) == "warm-book") {
      if (!activityManager.isCurrentActivityNamed("EpubReader") ||
          activityManager.requestUpdateAndWait() != RequestUpdateResult::Rendered)
        fail("Cannot open the book before the Home drawer sync");
      activityManager.goHome();
      setenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_PHASE", "launch", 1);
      settleFrames = 4;
      return;
    }
    if (std::string_view(phase) == "launch" && fromLibrary) {
      auto* library = dynamic_cast<LibraryActivity*>(activityManager.simulatorCurrentActivity());
      if (!library) fail("Expected Library before menu sync");
      {
        RenderLock lock;
        library->simulatorSetView(4, true, "Sync");
        library->simulatorSelectRow(12);
        // Restore the view even if saved global preferences differ.
        SETTINGS.librarySortMethod = 1;
        SETTINGS.librarySortDescending = false;
        if (!SETTINGS.saveToFile()) fail("Cannot save Library sync settings fixture");
        library->requestUpdate();
      }
      setenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_PHASE", "library-view", 1);
      settleFrames = 4;
      return;
    }
    if (std::string_view(phase) == "library-view") {
      auto* library = dynamic_cast<LibraryActivity*>(activityManager.simulatorCurrentActivity());
      if (!library) fail("Expected settled Library before menu sync");
      {
        RenderLock lock;
        const std::string selection = std::to_string(library->simulatorSelection());
        const std::string scroll = std::to_string(library->simulatorTopIndex());
        setenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_SELECTION", selection.c_str(), 1);
        setenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_SCROLL", scroll.c_str(), 1);
        // As if buttons had been used before: the finger must hide the focus ring.
        InputFocus::buttonsInUse() = true;
      }
      setenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_PHASE", "drawer", 1);
      // A real long press on the selected book row opens its menu (no direct menu call).
      inputScript.clear();
      addListRowLongPress(library->simulatorSelectedRow());
      inputScript.push_back(render("Library context menu opened", 4));
      inputScript.push_back(assertListLongPressMenu());
      addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));  // shows the focus on row 0
      addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
      addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
      inputScript.push_back(press(MappedInputManager::Button::Confirm));
      scriptIndex = 0;
      return;
    }
    if (std::string_view(phase) == "launch") {
      if (fromHomeDrawer) {
        if (!activityManager.isCurrentActivityNamed("Home")) fail("Expected Home before the drawer sync");
      } else {
        auto* browser = dynamic_cast<FileBrowserActivity*>(activityManager.simulatorCurrentActivity());
        if (!browser || browser->simulatorFolderPath() != "/books" || browser->simulatorSelectedIndex() == 0)
          fail("Expected a selected book inside its folder before sync");
        const std::string selection = std::to_string(browser->simulatorSelectedIndex());
        const std::string scroll = std::to_string(browser->simulatorTopIndex());
        setenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_SELECTION", selection.c_str(), 1);
        setenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_SCROLL", scroll.c_str(), 1);
      }
      setenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_PHASE", "drawer", 1);
      if (contextMenu && !fromHomeDrawer) {
        auto* browser = static_cast<FileBrowserActivity*>(activityManager.simulatorCurrentActivity());
        // A Confirm press first shows the focused entry (and scrolls it into view); then a real
        // long press on that entry opens its menu (no direct menu call) and hides the focus ring.
        inputScript.clear();
        addTap(mappedInputManager.menuButton(MappedInputManager::Button::Confirm));
        inputScript.push_back(render("Browser focus shown", 4));
        addListRowLongPress(static_cast<int>(browser->simulatorSelectedIndex()));
        inputScript.push_back(render("Browser context menu opened", 4));
        inputScript.push_back(assertListLongPressMenu());
        // The first Down only shows the focus on row 0; three more reach Sync.
        for (int row = 0; row < 4; ++row) addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        inputScript.push_back(press(MappedInputManager::Button::Confirm));
        scriptIndex = 0;
        return;
      }
      const int width = renderer.getScreenWidth();
      const int height = renderer.getScreenHeight();
      inputScript = {touchDown(width / 2, 8),
                     touchMove(width / 2, height / 4),
                     touchRelease(width / 2, height / 4),
                     render("Sync drawer opened", 4),
                     {ScriptActionType::OpenFrontlightSync, MappedInputManager::Button::Back, nullptr, 0, 0, 0},
                     render("Sync choices opened", 4)};
      // BookOrbit Sync leads the list; the KOReader credentials above serve Sync Book, next.
      // Opened by touch: the first key only shows the focus.
      addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
      addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
      inputScript.push_back(press(MappedInputManager::Button::Confirm));
      scriptIndex = 0;
      return;
    }
    if (std::string_view(phase) == "drawer") {
      if (scriptIndex + 1 == inputScript.size())
        setenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_PHASE", "network", 1);
      runReaderInputScript();
      return;
    }
    if (std::string_view(phase) == "network") {
      if (!activityManager.isCurrentActivityNamed("WifiSelection")) {
        // KOReader sync enters first and opens Wi-Fi selection on its next step.
        static int syncTicks = 0;
        if (activityManager.isCurrentActivityNamed("KOReaderSync") && ++syncTicks < 100) return;
        fail("Expected Wi-Fi selection after reboot");
      }
      const auto expectedOrigin = fromLibrary ? PendingOverlayOrigin::Library : PendingOverlayOrigin::FileBrowser;
      if (!fromHomeDrawer && (APP_STATE.pendingOverlayResume.origin != expectedOrigin ||
                              (!fromLibrary && APP_STATE.pendingOverlayResume.fileBrowserPath != "/books") ||
                              (fromLibrary && APP_STATE.pendingOverlayResume.libraryQuery != "Sync")))
        fail("Book list return route was lost across network reboot");
      setenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_PHASE", "returned", 1);
      inputScript = {press(MappedInputManager::Button::Back), release(MappedInputManager::Button::Back)};
      scriptIndex = 0;
      return;
    }
    // The Back input exits Wi-Fi selection and sync, then performs the cleanup
    // reboot. Until that happens, keep feeding the real activity input loop.
    if (std::string_view(phase) == "returned" && fromHomeDrawer && inputScript.empty()) {
      if (!activityManager.isCurrentActivityNamed("EpubReader")) fail("Drawer sync did not return to the book");
      setenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_PHASE", "closed-book", 1);
      inputScript = {press(MappedInputManager::Button::Back), release(MappedInputManager::Button::Back),
                     render("Closed the synced book", 4)};
      scriptIndex = 0;
      return;
    }
    if (!inputScript.empty()) {
      if (scriptIndex < inputScript.size()) {
        runReaderInputScript();
        return;
      }
      if (std::string_view(phase) != "closed-book") return;
    }
    if (fromHomeDrawer) {
      if (!activityManager.isCurrentActivityNamed("Home") || APP_STATE.pendingOverlayResume.valid())
        fail("Lighting drawer reopened on Home after closing the synced book");
      LOG_INF("SMOKE", "Simulator smoke test passed: a sync from the Home drawer leaves it closed");
      std::_Exit(0);
    }
    if (fromLibrary) {
      auto* library = dynamic_cast<LibraryActivity*>(activityManager.simulatorCurrentActivity());
      if (!library || library->simulatorQuery() != "Sync" || library->simulatorSort() != 4 ||
          !library->simulatorDescending())
        fail("Sync did not restore the Library view");
      if (library->simulatorSelection() !=
              std::atoi(std::getenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_SELECTION")) ||
          library->simulatorTopIndex() != std::atoi(std::getenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_SCROLL"))) {
        LOG_ERR("SMOKE", "Library actual selection=%d scroll=%d expected=%s/%s rows=%d", library->simulatorSelection(),
                library->simulatorTopIndex(), std::getenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_SELECTION"),
                std::getenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_SCROLL"), library->simulatorRowCount());
        fail("Library selection or scroll changed after sync");
      }
      if (APP_STATE.pendingOverlayResume.valid()) fail("Library sync return route was not consumed");
      LOG_INF("SMOKE", "Simulator smoke test passed: Library menu sync returns through both reboots");
      std::_Exit(0);
    }
    auto* browser = dynamic_cast<FileBrowserActivity*>(activityManager.simulatorCurrentActivity());
    if (!browser || browser->simulatorFolderPath() != "/books") fail("Sync did not return to the original folder");
    if (browser->simulatorSelectedIndex() !=
            static_cast<size_t>(std::atoi(std::getenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_SELECTION"))) ||
        browser->simulatorTopIndex() != std::atoi(std::getenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_SCROLL")))
      fail("Browser selection or scroll changed after sync");
    if (APP_STATE.pendingOverlayResume.valid()) fail("Browser sync return route was not consumed");
    LOG_INF("SMOKE", "Simulator smoke test passed: browser sync returns through both reboots");
    std::_Exit(0);
  }

  void tickFilenameFont() {
    const char* family = std::getenv("ORBITINK_SIMULATOR_SMOKE_FILENAME_FONT");
    if (scriptIndex < inputScript.size()) {
      runReaderInputScript();
      return;
    }
    inputScript.clear();
    scriptIndex = 0;
    switch (filenameFontPhase++) {
      case 0: {
        RenderLock lock;
        SETTINGS.filenameFallbackFont[0] = '\0';
        SETTINGS.uiScale = CrossPointSettings::UI_SCALE_SMALL;
        setSmokeTheme(smoke_theme::LYRA);
        UITheme::getInstance().reload();
        filenameFontSystem.invalidate();
        if (!filenameFontSystem.ensureLoaded(renderer)) fail("None filename font failed");
        const auto device = buildSystemDeviceSettingsList(getSettingsList());
        if (std::none_of(device.begin(), device.end(), [](const SettingInfo& setting) {
              return setting.action == SettingAction::FilenameFallbackFont;
            }))
          fail("Filename setting missing from Device settings");
        std::vector<FilenameFontSystem::Family> names;
        if (!filenameFontSystem.discover(names) || std::none_of(names.begin(), names.end(), [&](const auto& entry) {
              return entry.name == family && entry.error == FontLoadError::None;
            }))
          fail("Filename fixture family missing");
        for (const auto& entry : names) {
          if (entry.name == "Bitmap Only") fail("Bitmap filename font offered");
          if ((entry.name == "Variable Only" || entry.name == "Corrupt Only") && entry.error == FontLoadError::None)
            fail("Unsupported filename font lacks a failure reason");
        }
        activityManager.replaceActivity(std::make_unique<SettingsActivity>(renderer, mappedInputManager));
        queueStep("Filename Settings entry", SmokeStep::Start, 4);
        break;
      }
      case 1: {
        const auto device = buildSystemDeviceSettingsList(getSettingsList());
        const auto fontSetting = std::find_if(device.begin(), device.end(), [](const SettingInfo& setting) {
          return setting.action == SettingAction::FilenameFallbackFont;
        });
        for (int i = 0; i < 3; ++i) addTap(MappedInputManager::Button::Confirm);
        addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Filename Device settings", 4));
        inputScript.push_back(assertSettingsNavigation(3, 1));
        for (int i = 0; i < std::distance(device.begin(), fontSetting); ++i)
          addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        inputScript.push_back(render("Filename fallback setting", 4));
        break;
      }
      case 2: {
        RenderLock lock;
        captureStatusBarScreen("filename-device-setting");
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Filename font picker", 4));
        break;
      }
      case 3: {
        RenderLock lock;
        const auto* settings = dynamic_cast<SettingsActivity*>(activityManager.simulatorCurrentActivity());
        if (!settings || !settings->simulatorOptionPopupActive()) fail("Filename picker did not open");
        const auto& names = settings->simulatorFilenameFontNames();
        const char* failedFamily = std::getenv("ORBITINK_SIMULATOR_SMOKE_FILENAME_FONT_ERROR");
        if (!failedFamily) failedFamily = "Corrupt Only";
        const auto unavailable =
            std::find_if(names.begin(), names.end(), [&](const auto& entry) { return entry.name == failedFamily; });
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_FILENAME_FONT_ERROR") && unavailable == names.end())
          fail("Expected failing family is missing from picker");
        if (unavailable != names.end() && filenameFontErrorPhase < 3) {
          if (unavailable->error == FontLoadError::None) fail("Unavailable picker family lacks a failure reason");
          switch (filenameFontErrorPhase++) {
            case 0:
              for (int i = 0; i < std::distance(names.begin(), unavailable); ++i)
                addTap(MappedInputManager::Button::Down);
              inputScript.push_back(render("Unavailable UI font highlighted", 4));
              break;
            case 1:
              captureStatusBarScreen("filename-font-unavailable");
              addTap(MappedInputManager::Button::Confirm);
              inputScript.push_back(render("Unavailable UI font selected", 4));
              break;
            case 2:
              if (SETTINGS.filenameFallbackFont[0] || renderer.filenameFontId(UI_10_FONT_ID) != UI_10_FONT_ID)
                fail("Failed font selection changed the previous None choice");
              captureStatusBarScreen("filename-font-load-error");
              addTap(MappedInputManager::Button::Confirm);  // Dismiss the error.
              addTap(MappedInputManager::Button::Confirm);  // Reopen the picker.
              inputScript.push_back(render("UI font picker retry", 4));
              break;
          }
          --filenameFontPhase;
          break;
        }
        const auto found =
            std::find_if(names.begin(), names.end(), [&](const auto& entry) { return entry.name == family; });
        if (found == names.end()) fail("Filename picker lacks selected family");
        captureStatusBarScreen("filename-font-picker");
        for (int i = 0; i < std::distance(names.begin(), found); ++i) addTap(MappedInputManager::Button::Down);
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Filename font applied", 5));
        break;
      }
      case 4: {
        RenderLock lock;
        if (std::strcmp(SETTINGS.filenameFallbackFont, family) != 0) fail("Filename selection was not applied");
        const auto& fonts = renderer.getFontMap();
        for (int id : {SMALL_FONT_ID, UI_10_FONT_ID, UI_12_FONT_ID}) {
          const int compositeId = renderer.filenameFontId(id);
          if (compositeId == id) fail("Filename composite missing");
          const auto& primary = fonts.at(id);
          const auto& composite = fonts.at(compositeId);
          for (auto style : {EpdFontFamily::REGULAR, EpdFontFamily::BOLD}) {
            if (primary.getGlyphData('A', style).fontData != primary.getData(style) ||
                primary.getGlyphData('A', style).glyph != composite.getGlyphData('A', style).glyph)
              fail("Filename font replaced built-in Latin");
            const auto cjk = composite.getGlyphData(0x4e00, style);
            if (!composite.hasCodepoint(0x4e00) || !cjk.glyph || cjk.fontData == primary.getData(style))
              fail("Missing CJK fallback glyph");
            const bool covered = primary.hasCodepoint(0x4e00, style);
            const auto sharedCjk = primary.getGlyphData(0x4e00, style);
            const int sharedWidth = renderer.getTextWidth(id, "Menu 一 Հայերեն", style);
            const int aliasWidth = renderer.getTextWidth(compositeId, "Menu 一 Հայերեն", style);
            // Scalable glyph descriptors rotate through scratch slots; compare
            // their owning font and measured text, not transient addresses.
            if (!covered || !sharedCjk.glyph || sharedCjk.fontData != cjk.fontData || sharedWidth != aliasWidth) {
              LOG_ERR("SMOKE", "UI font %d style %d: covered=%d width=%d/%d", id, int(style), covered, sharedWidth,
                      aliasWidth);
              fail("Shared UI font does not measure/draw the fallback");
            }
          }
        }
        JsonDocument saved;
        SETTINGS.toJson(saved);
        saved["filenameFallbackFont"] = std::string(family);  // own bytes before mutating the settings buffer
        SETTINGS.filenameFallbackFont[0] = '\0';
        smokeFromJson(saved.as<JsonVariantConst>());
        if (std::strcmp(SETTINGS.filenameFallbackFont, family) != 0) fail("Filename JSON round trip failed");
        captureStatusBarScreen("filename-device-selected");
        Storage.mkdir("/books/日本語");
        if (!Storage.writeFile("/books/日本語/Latin 一丁.txt", "Filename font smoke"))
          fail("Cannot create mixed title");
        activityManager.replaceActivity(
            std::make_unique<FileBrowserActivity>(renderer, mappedInputManager, "/books/日本語"));
        queueStep("Filename mixed browser small", SmokeStep::Start, 8);
        break;
      }
      case 5: {
        RenderLock lock;
        captureStatusBarScreen("filename-browser-small");
        SETTINGS.uiScale = CrossPointSettings::UI_SCALE_LARGE;
        UITheme::getInstance().reload();
        activityManager.replaceActivity(
            std::make_unique<FileBrowserActivity>(renderer, mappedInputManager, "/books/日本語"));
        queueStep("Filename mixed browser large", SmokeStep::Start, 8);
        break;
      }
      case 6: {
        RenderLock lock;
        captureStatusBarScreen("filename-browser-large");
        RECENT_BOOKS.addOrUpdateBook("/books/日本語/Latin 一丁.txt", "Latin 一丁 日本語", "Author 日本語", "");
        setSmokeTheme(smoke_theme::LYRA);
        UITheme::getInstance().reload();
        activityManager.replaceActivity(std::make_unique<HomeActivity>(renderer, mappedInputManager));
        queueStep("Filename mixed Home", SmokeStep::Start, 20);
        break;
      }
      case 7: {
        RenderLock lock;
        captureStatusBarScreen("filename-home");
        auto* home = dynamic_cast<HomeActivity*>(activityManager.simulatorCurrentActivity());
        if (!home) fail("Filename Home missing");
        home->onFrontlightPanelOpened();
        SETTINGS.filenameFallbackFont[0] = '\0';
        filenameFontSystem.ensureLoaded(renderer);
        home->onFrontlightPanelClosed();
        queueStep("Filename Home refreshed after None", SmokeStep::Start, 20);
        break;
      }
      case 8: {
        RenderLock lock;
        captureStatusBarScreen("filename-home-none");
        auto* home = dynamic_cast<HomeActivity*>(activityManager.simulatorCurrentActivity());
        if (!home || renderer.filenameFontId(UI_10_FONT_ID) != UI_10_FONT_ID) fail("Filename None Home mismatch");
        home->onFrontlightPanelOpened();
        std::strncpy(SETTINGS.filenameFallbackFont, family, sizeof(SETTINGS.filenameFallbackFont) - 1);
        if (!filenameFontSystem.ensureLoaded(renderer)) fail("Filename Home reenable failed");
        home->onFrontlightPanelClosed();
        queueStep("Filename Home refreshed after selection", SmokeStep::Start, 20);
        break;
      }
      case 9: {
        RenderLock lock;
        captureStatusBarScreen("filename-home-reenabled");
        SETTINGS.librarySortMethod = 4;  // Recently Read includes TXT fixtures
        SETTINGS.libraryUseMetadata = 1;
        SETTINGS.libraryShowTxt = 1;
        SETTINGS.libraryStatusFilter = 0;
        activityManager.replaceActivity(std::make_unique<LibraryActivity>(renderer, mappedInputManager));
        queueStep("Filename mixed Library", SmokeStep::Start, 12);
        break;
      }
      case 10: {
        RenderLock lock;
        captureStatusBarScreen("filename-library");
        activityManager.simulatorCurrentActivity()->startActivityForResult(
            std::make_unique<StatsUploadActivity>(renderer, mappedInputManager), [](const ActivityResult&) {});
        queueStep("UI font remains available to network child", SmokeStep::Start, 5);
        break;
      }
      case 11: {
        RenderLock lock;
        if (!renderer.getFontMap().at(UI_10_FONT_ID).hasCodepoint(0x4e00))
          fail("Network child lost translated UI fallback");
        captureStatusBarScreen("ui-translated-network");
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("Filename Library restored after network child", 6));
        inputScript.push_back(assertActivity("Library"));
        break;
      }
      case 12: {
        RenderLock lock;
        if (renderer.filenameFontId(UI_10_FONT_ID) == UI_10_FONT_ID) fail("Network child return lost filename font");
        captureStatusBarScreen("filename-library-after-network");
        sdFontSystem.releaseForNetwork(renderer);
        if (!renderer.getFontMap().at(UI_10_FONT_ID).hasCodepoint(0x4e00))
          fail("Network release removed shared UI glyphs");
        filenameFontSystem.suspend(renderer);
        filenameFontSystem.suspend(renderer);
        filenameFontSystem.resume();
        if (filenameFontSystem.ensureLoaded(renderer) || renderer.getFontMap().at(UI_10_FONT_ID).hasCodepoint(0x4e00))
          fail("Nested storage suspension reloaded UI font");
        filenameFontSystem.resume();
        if (!filenameFontSystem.ensureLoaded(renderer)) fail("UI font failed after storage release");
        const auto identity = filenameFontSystem.fingerprint();
        sdFontSystem.releaseLoadedFont(renderer);
        if (renderer.filenameFontId(UI_10_FONT_ID) == UI_10_FONT_ID || filenameFontSystem.fingerprint() != identity)
          fail("Reader font release changed filename fallback");
        // Simulate direct entry after a cold resume/network release: reader
        // metadata screens must load their own fallback, without visiting Home.
        SETTINGS.uiScale = CrossPointSettings::UI_SCALE_SMALL;
        UITheme::getInstance().reload();
        filenameFontSystem.release(renderer);
        auto epub = std::make_shared<Epub>(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"), ORBITINK_DATA_DIR);
        if (!epub->load()) fail("Metadata EPUB could not load");
        activityManager.replaceActivity(std::make_unique<EpubReaderChapterSelectionActivity>(
            renderer, mappedInputManager, epub, epub->getPath(), 0));
        queueStep("Metadata chapters after cold entry", SmokeStep::Start, 8);
        break;
      }
      case 13: {
        RenderLock lock;
        if (renderer.filenameFontId(UI_10_FONT_ID) == UI_10_FONT_ID) fail("Chapter entry did not load fallback");
        captureStatusBarScreen("metadata-chapters-small");
        SETTINGS.uiScale = CrossPointSettings::UI_SCALE_LARGE;
        UITheme::getInstance().reload();
        auto epub = std::make_shared<Epub>(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"), ORBITINK_DATA_DIR);
        if (!epub->load()) fail("Large metadata EPUB could not load");
        activityManager.replaceActivity(std::make_unique<EpubReaderChapterSelectionActivity>(
            renderer, mappedInputManager, epub, epub->getPath(), 0));
        queueStep("Metadata chapters large", SmokeStep::Start, 6);
        break;
      }
      case 14: {
        RenderLock lock;
        captureStatusBarScreen("metadata-chapters-large");
        if (!BOOKMARKS.loadForBook("/books/metadata.epub", "Metadata", "Author", "epub"))
          fail("Metadata bookmark store failed");
        BOOKMARKS.clearAll();
        BOOKMARKS.addBookmark(0, 0.5f, 1, "Chapter 一 Հայերեն", UINT16_MAX, "Latin title 一 Հայերեն");
        activityManager.replaceActivity(std::make_unique<EpubReaderBookmarkListActivity>(renderer, mappedInputManager));
        queueStep("Metadata bookmarks", SmokeStep::Start, 6);
        break;
      }
      case 15: {
        RenderLock lock;
        captureStatusBarScreen("metadata-bookmarks");
        if (!CLIPPINGS.loadForBook("/books/metadata.epub", "Latin 一 Հայերեն", "Author", "epub"))
          fail("Metadata clipping store failed");
        if (CLIPPINGS.addClipping(0, 0, 0, 1, 0, 4, 5, "Chapter 一 Հայերեն", 0,
                                  "Latin excerpt 一 Հայերեն with more words for wrapping.", 0,
                                  0) != ClippingStore::AddResult::Added)
          fail("Metadata clipping fixture failed");
        activityManager.replaceActivity(std::make_unique<EpubReaderClippingListActivity>(renderer, mappedInputManager));
        queueStep("Metadata clippings", SmokeStep::Start, 6);
        break;
      }
      case 16: {
        RenderLock lock;
        captureStatusBarScreen("metadata-clippings");
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Metadata clipping detail", 6));
        break;
      }
      case 17: {
        RenderLock lock;
        captureStatusBarScreen("metadata-clipping-detail");
        // The book actions menu shows the title in its header (was the XTC reader menu).
        activityManager.replaceActivity(std::make_unique<FileBrowserActionActivity>(
            renderer, mappedInputManager, "Latin book title 一 Հայերեն",
            std::vector<FileBrowserActionActivity::MenuItem>{{FileBrowserAction::Delete, StrId::STR_DELETE}}));
        queueStep("Metadata book menu", SmokeStep::Start, 6);
        break;
      }
      case 18: {
        RenderLock lock;
        captureStatusBarScreen("metadata-book-menu");
        SETTINGS.filenameFallbackFont[0] = '\0';
        filenameFontSystem.ensureLoaded(renderer);
        activityManager.simulatorCurrentActivity()->requestUpdate();
        queueStep("Metadata book menu without fallback", SmokeStep::Start, 6);
        break;
      }
      case 19: {
        RenderLock lock;
        captureStatusBarScreen("metadata-book-menu-none");
        std::strcpy(SETTINGS.filenameFallbackFont, "Missing Family");
        if (filenameFontSystem.ensureLoaded(renderer) || renderer.filenameFontId(UI_10_FONT_ID) != UI_10_FONT_ID ||
            std::strcmp(SETTINGS.filenameFallbackFont, "Missing Family") != 0)
          fail("Missing family did not recover safely");
        std::strncpy(SETTINGS.filenameFallbackFont, family, sizeof(SETTINGS.filenameFallbackFont) - 1);
        if (!filenameFontSystem.ensureLoaded(renderer)) fail("Filename reload failed");
        SETTINGS.filenameFallbackFont[0] = '\0';
        if (!filenameFontSystem.ensureLoaded(renderer) || renderer.filenameFontId(UI_10_FONT_ID) != UI_10_FONT_ID)
          fail("None did not remove filename fallback");
        if (renderer.getFontMap().at(UI_10_FONT_ID).hasCodepoint(0x4e00))
          fail("None left shared UI fallback registered");
        // Settings must load the shared UI font even without a Home/Library
        // visit. --language-file can add missing characters to these labels.
        std::strncpy(SETTINGS.filenameFallbackFont, family, sizeof(SETTINGS.filenameFallbackFont) - 1);
        SETTINGS.uiScale = CrossPointSettings::UI_SCALE_SMALL;
        UITheme::getInstance().reload();
        activityManager.replaceActivity(std::make_unique<SettingsActivity>(renderer, mappedInputManager));
        queueStep("Translated Settings cold entry", SmokeStep::Start, 6);
        break;
      }
      case 20: {
        RenderLock lock;
        if (!renderer.getFontMap().at(UI_10_FONT_ID).hasCodepoint(0x4e00))
          fail("Cold Settings entry did not load UI font");
        captureStatusBarScreen("ui-translated-settings-small");
        SETTINGS.uiScale = CrossPointSettings::UI_SCALE_LARGE;
        UITheme::getInstance().reload();
        activityManager.replaceActivity(std::make_unique<SettingsActivity>(renderer, mappedInputManager));
        queueStep("Translated Settings large", SmokeStep::Start, 6);
        break;
      }
      case 21: {
        RenderLock lock;
        captureStatusBarScreen("ui-translated-settings-large");
        activityManager.simulatorCurrentActivity()->startActivityForResult(
            std::make_unique<UsbDriveActivity>(renderer, mappedInputManager), [](const ActivityResult&) {});
        queueStep("USB Drive suspends UI font", SmokeStep::Start, 6);
        break;
      }
      case 22: {
        RenderLock lock;
        if (renderer.getFontMap().at(UI_10_FONT_ID).hasCodepoint(0x4e00) || filenameFontSystem.ensureLoaded(renderer))
          fail("USB Drive reopened UI font while storage is handed off");
        activityManager.popActivity();
        queueStep("Translated Settings restored after USB", SmokeStep::Start, 6);
        break;
      }
      case 23: {
        RenderLock lock;
        if (!renderer.getFontMap().at(UI_10_FONT_ID).hasCodepoint(0x4e00))
          fail("Settings return did not restore UI fallback");
        captureStatusBarScreen("ui-translated-settings-after-usb");
        activityManager.simulatorCurrentActivity()->startActivityForResult(
            std::make_unique<CrossPointWebServerActivity>(renderer, mappedInputManager), [](const ActivityResult&) {});
        queueStep("File Transfer child keeps UI font suspended", SmokeStep::Start, 6);
        break;
      }
      case 24: {
        RenderLock lock;
        if (renderer.getFontMap().at(UI_10_FONT_ID).hasCodepoint(0x4e00) || filenameFontSystem.ensureLoaded(renderer))
          fail("File Transfer child reloaded the selected UI font");
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("Home restored after File Transfer cancellation", 8));
        break;
      }
      case 25: {
        RenderLock lock;
        if (!activityManager.simulatorCurrentActivity()->isHomeActivity() ||
            !renderer.getFontMap().at(UI_10_FONT_ID).hasCodepoint(0x4e00))
          fail("File Transfer exit did not restore UI fallback");
        SETTINGS.filenameFallbackFont[0] = '\0';
        filenameFontSystem.ensureLoaded(renderer);
        for (int id : {SMALL_FONT_ID, UI_10_FONT_ID, UI_12_FONT_ID}) {
          if (renderer.getFontMap().at(id).hasCodepoint(0x4e00)) fail("None retained borrowed UI glyphs");
        }
        LOG_INF("SMOKE",
                "Simulator smoke test passed: filename picker, mixed Latin/CJK, both UI sizes, Library, Home refresh, "
                "chapter lists, bookmarks, clippings, reader-menu titles, cold entry, persistence, storage "
                "suspension, network labels, shared UI fonts, Settings return and reader independence");
        std::_Exit(0);
      }
    }
  }

  void tickHyphenation() {
    if (scriptIndex < inputScript.size()) {
      runReaderInputScript();
      return;
    }
    inputScript.clear();
    scriptIndex = 0;
    const char* savedStage = std::getenv("ORBITINK_HYPHENATION_SMOKE_STAGE");
    const int stage = savedStage ? std::atoi(savedStage) : 0;
    auto* manager = dynamic_cast<HyphenationManagerActivity*>(activityManager.simulatorCurrentActivity());
    if (stage == 2) {
      switch (hyphenationPhase++) {
        case 0: {
          const char* ui = std::getenv("ORBITINK_HYPHENATION_SMOKE_UI");
          if (ui && std::strcmp(I18N.getCode(), ui)) fail("Pack removal changed the UI language");
          if (Hyphenator::patternIdentity("de-DE") || !Hyphenator::patternIdentity("en") ||
              !HyphenationPackStore::hasSource("de"))
            fail("Pack removal changed the wrong resources");
          SETTINGS.hyphenationEnabled = true;
          activityManager.goToReader(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"), true);
          inputScript.push_back(render("Missing pack reader", 8));
          break;
        }
        case 1:
        case 4:
          if (!activityManager.isCurrentActivityNamed("Confirmation")) {
            --hyphenationPhase;
            break;  // Wait for the first laid-out page and its missing-pack prompt.
          }
          {
            RenderLock lock;
            captureStatusBarScreen("hyphenation-missing");
          }
          if (hyphenationPhase == 2) {
            addTap(MappedInputManager::Button::Back);
            inputScript.push_back(render("Read without missing pack", 12));
          } else {
            addTap(MappedInputManager::Button::Down);
            addTap(MappedInputManager::Button::Confirm);
            inputScript.push_back(render("Open manager from reader", 8));
          }
          break;
        case 2:
          if (!activityManager.isCurrentActivityNamed("EpubReader")) fail("Missing pack cancel did not resume reading");
          activityManager.goHome();
          inputScript.push_back(render("Home before new reader session", 4));
          break;
        case 3:
          activityManager.goToReader(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"), true);
          inputScript.push_back(render("New reader session", 8));
          break;
        case 5:
          if (!manager) fail("Missing pack prompt did not open its manager");
          if (!manager->allowPowerAsConfirmInReaderMode()) fail("Reader manager disabled Power-as-Confirm");
          addTap(MappedInputManager::Button::Back);
          inputScript.push_back(render("Reader after manager cancel", 12));
          break;
        default:
          if (!activityManager.isCurrentActivityNamed("EpubReader")) fail("Manager cancel did not resume reading");
          LOG_INF("SMOKE",
                  "Simulator smoke test passed: hyphenation install/remove reboots, UI language preservation, "
                  "missing-pack prompt and reader return");
          std::_Exit(0);
      }
      return;
    }
    switch (hyphenationPhase++) {
      case 0: {
        const char* ui = std::getenv("ORBITINK_HYPHENATION_SMOKE_UI");
        if (ui && std::strcmp(I18N.getCode(), ui)) fail("Hyphenation update changed the UI language");
        if (HyphenationPackStore::isInstalled("de") != (stage == 1)) fail("Hyphenation boot selection mismatch");
        if (!HyphenationPackStore::hasSource("de")) fail("Hyphenation source was removed");
        if (!Hyphenator::patternIdentity("en")) fail("Built-in English unavailable");
        if (!Hyphenator::patternIdentity("fr")) fail("Built-in French unavailable");
        if (stage == 0 && HyphenationPackStore::install("es") != hyphenation_pack::Result::Invalid)
          fail("A renamed pack bypassed language identity validation");
        if (stage == 1) {
          Hyphenator::setPreferredLanguage("GER");
          if (Hyphenator::breakOffsets("Satellitensystems", false).empty()) fail("Installed German patterns unused");
        }
        const auto settings = buildReaderPageLayoutSettingsList(getSettingsList());
        auto row = std::find_if(settings.begin(), settings.end(),
                                [](const auto& setting) { return setting.nameId == StrId::STR_HYPHENATION; });
        if (row == settings.end() || ++row == settings.end() || row->action != SettingAction::ManageHyphenation)
          fail("Hyphenation manager is not next to its setting");
        activityManager.replaceActivity(
            std::make_unique<HyphenationManagerActivity>(renderer, mappedInputManager, "de"));
        inputScript.push_back(render("Hyphenation language list", 5));
        break;
      }
      case 1: {
        if (!manager || manager->simulatorOptionDisabled(0)) fail("Built-in English is crossed out");
        const char* expected = stage ? tr(STR_INSTALLED) : tr(STR_HYPHENATION_INSTALL_ACTION);
        if (!std::strstr(manager->simulatorLabel(2), expected) ||
            std::strstr(manager->simulatorLabel(2), tr(STR_ASSET_USE)))
          fail("Hyphenation row status does not match pack state");
        {
          RenderLock lock;
          captureStatusBarScreen(stage ? "hyphenation-installed" : "hyphenation-sd");
        }
        // A pack with an SD source installs directly, with no actions menu.
        if (!stage) setenv("ORBITINK_HYPHENATION_SMOKE_STAGE", "1", 1);
        addTap(MappedInputManager::Button::Confirm);  // the first key only shows the focus
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render(stage ? "Hyphenation actions" : "Install hyphenation from SD", stage ? 4 : 10));
        break;
      }
      case 2:
        if (!stage) fail("Hyphenation install from SD did not restart");
        if (!manager || std::strcmp(manager->simulatorOptionLabel(0), tr(STR_UPDATE)) ||
            std::strcmp(manager->simulatorOptionLabel(1), tr(STR_DELETE)) ||
            std::strcmp(manager->simulatorOptionLabel(2), tr(STR_CANCEL)))
          fail("Installed pack does not offer Update, Delete and Cancel");
        {
          RenderLock lock;
          captureStatusBarScreen("hyphenation-remove");
        }
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("Cancel hyphenation actions", 4));
        break;
      case 3:
        if (!HyphenationPackStore::isInstalled("de")) fail("Cancel changed installed hyphenation");
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Reopen hyphenation actions", 4));
        break;
      case 4:
        setenv("ORBITINK_HYPHENATION_SMOKE_STAGE", "2", 1);
        addTap(MappedInputManager::Button::Up);  // Cancel -> Delete
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Delete hyphenation pack", 10));
        break;
      default:
        fail("Hyphenation operation did not restart");
    }
  }

  // ListFocus-t: the list screens that share util/ListFocus.h, opened with a finger. The option
  // picker (no current choice, as Settings Backups opens it): no ring, no "Selected" mark; a
  // Confirm release that closed a picker above it (release suppressed) only shows the ring and
  // picks nothing; Down then moves it and Confirm picks that row. OPDS servers: the first Confirm
  // only shows the ring, a touch hides it. Settings Backups: its picker opens with no ring and
  // no current choice.
  unsigned listFocusPhase = 0;
  unsigned listFocusWaitTicks = 0;
  int listFocusResult = -1;
  const Activity* listFocusTouchMenu = nullptr;
  void tickListFocus() {
    if (scriptIndex < inputScript.size()) {
      runReaderInputScript();
      return;
    }
    inputScript.clear();
    scriptIndex = 0;
    auto* current = activityManager.simulatorCurrentActivity();
    auto* picker = dynamic_cast<OptionSelectionActivity*>(current);
    auto* opds = dynamic_cast<OpdsServerListActivity*>(current);
    const auto waitFor = [this](const char* name) {
      if (activityManager.isCurrentActivityNamed(name)) return true;
      if (++listFocusWaitTicks > 600) fail("%s did not open", name);
      return false;
    };
    const auto touchEmpty = [this] {
      const int x = renderer.getScreenWidth() / 2;
      const int y = renderer.getScreenHeight() * 4 / 5;  // below the rows, above the button hints
      inputScript.push_back(touchDown(x, y));
      inputScript.push_back(touchRelease(x, y));
    };
    switch (listFocusPhase) {
      case 0:
        if (!mappedInputManager.hasTouchHardware()) fail("List focus smoke needs a touch profile");
        if (!activityManager.isCurrentActivityNamed("Home")) return;
        InputFocus::buttonsInUse() = false;  // the lists are opened with a finger
        listFocusResult = -1;
        current->startActivityForResult(
            std::make_unique<OptionSelectionActivity>(
                renderer, mappedInputManager, "SmokeListFocusPicker", StrId::STR_SETTINGS_TITLE,
                std::vector<std::string>{"First", "Second", "Third"}, OptionSelectionActivity::NO_CURRENT, false, true),
            [this](const ActivityResult& result) {
              if (!result.isCancelled && std::holds_alternative<OptionSelectionResult>(result.data))
                listFocusResult = std::get<OptionSelectionResult>(result.data).index;
            });
        listFocusWaitTicks = 0;
        ++listFocusPhase;
        return;
      case 1:
        if (!waitFor("SmokeListFocusPicker")) return;
        if (!picker) fail("Option picker missing");
        if (ListFocusSmokeTest::shown(*picker)) fail("Option picker opened by touch shows a focus ring");
        if (ListFocusSmokeTest::marksCurrent(*picker)) fail("Option picker with no current choice marks one Selected");
        // The Confirm that closes a picker above this list: the picker acts on the press and
        // suppresses the release, which then reaches this list. Hold Confirm first, since a
        // suppression expires once the button is up.
        inputScript.push_back(press(MappedInputManager::Button::Confirm));
        ++listFocusPhase;
        return;
      case 2:
        if (!picker || !mappedInputManager.isPressed(MappedInputManager::Button::Confirm))
          fail("Confirm is not held on the option picker");
        mappedInputManager.suppressNextConfirmRelease();
        inputScript.push_back(release(MappedInputManager::Button::Confirm));
        inputScript.push_back(render("Option picker suppressed Confirm", 4));
        ++listFocusPhase;
        return;
      case 3:
        if (!picker || listFocusResult >= 0) fail("A suppressed Confirm picked a row of the option picker");
        if (!ListFocusSmokeTest::shown(*picker) || ListFocusSmokeTest::selected(*picker) != 0)
          fail("First Confirm did not show the ring on the first option (%d)", ListFocusSmokeTest::selected(*picker));
        addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        inputScript.push_back(render("Option picker Down", 4));
        ++listFocusPhase;
        return;
      case 4:
        if (!picker || ListFocusSmokeTest::selected(*picker) != 1)
          fail("Down after the reveal did not move the option ring (%d)",
               picker ? ListFocusSmokeTest::selected(*picker) : -1);
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Option picker Confirm", 4));
        ++listFocusPhase;
        return;
      case 5:
        if (listFocusResult != 1) fail("Option picker returned %d instead of the second option", listFocusResult);
        if (!activityManager.isCurrentActivityNamed("Home")) return;
        InputFocus::buttonsInUse() = false;
        current->startActivityForResult(std::make_unique<OpdsServerListActivity>(renderer, mappedInputManager),
                                        [](const ActivityResult&) {});
        listFocusWaitTicks = 0;
        ++listFocusPhase;
        return;
      case 6:
        if (!waitFor("OpdsServerList")) return;
        if (!opds) fail("OPDS server list missing");
        if (ListFocusSmokeTest::shown(*opds)) fail("OPDS server list opened by touch shows a focus ring");
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("OPDS list first Confirm", 4));
        ++listFocusPhase;
        return;
      case 7:
        if (!opds || ListFocusSmokeTest::popupOpen(*opds)) fail("First Confirm with no ring acted on the OPDS list");
        if (!ListFocusSmokeTest::shown(*opds)) fail("First Confirm did not show the OPDS focus ring");
        touchEmpty();
        inputScript.push_back(render("OPDS list touch", 4));
        ++listFocusPhase;
        return;
      case 8:
        if (!opds || ListFocusSmokeTest::shown(*opds)) fail("A touch did not hide the OPDS focus ring");
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("OPDS list exit", 4));
        ++listFocusPhase;
        return;
      case 9:
        if (!activityManager.isCurrentActivityNamed("Home")) return;
        InputFocus::buttonsInUse() = false;
        current->startActivityForResult(std::make_unique<SettingsBackupActivity>(renderer, mappedInputManager),
                                        [](const ActivityResult&) {});
        listFocusWaitTicks = 0;
        ++listFocusPhase;
        return;
      case 10:
        if (!waitFor("SettingsBackupPick")) return;
        if (!picker) fail("Settings Backups picker missing");
        if (ListFocusSmokeTest::shown(*picker)) fail("Settings Backups opened by touch shows a focus ring");
        if (ListFocusSmokeTest::marksCurrent(*picker)) fail("Settings Backups marks \"Back up now\" Selected");
        // A book's actions menu (Files/Library long press, catalog cover) opened by touch.
        InputFocus::buttonsInUse() = false;
        current->startActivityForResult(
            std::make_unique<FileBrowserActionActivity>(
                renderer, mappedInputManager, "Smoke book",
                std::vector<FileBrowserActionActivity::MenuItem>{{FileBrowserAction::Rename, StrId::STR_RENAME},
                                                                 {FileBrowserAction::Delete, StrId::STR_DELETE}},
                false, false),
            [](const ActivityResult&) {});
        listFocusWaitTicks = 0;
        ++listFocusPhase;
        return;
      case 11: {
        if (!waitFor("FileBrowserAction")) return;
        auto* menu = dynamic_cast<FileBrowserActionActivity*>(current);
        if (!menu) fail("Book actions menu missing");
        if (ListFocusSmokeTest::shown(*menu)) fail("Book actions menu opened by touch highlights a row");
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Book actions first Confirm", 4));
        ++listFocusPhase;
        return;
      }
      case 12: {
        auto* menu = dynamic_cast<FileBrowserActionActivity*>(current);
        if (!menu || ListFocusSmokeTest::chose(*menu)) fail("First Confirm with no ring acted on the book actions");
        if (!ListFocusSmokeTest::shown(*menu) || ListFocusSmokeTest::selected(*menu) != 0)
          fail("First Confirm did not show the ring on the first action (%d)", ListFocusSmokeTest::selected(*menu));
        addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        inputScript.push_back(render("Book actions Down", 4));
        ++listFocusPhase;
        return;
      }
      case 13: {
        auto* menu = dynamic_cast<FileBrowserActionActivity*>(current);
        listFocusTouchMenu = menu;
        if (!menu || ListFocusSmokeTest::selected(*menu) != 1)
          fail("Down after the reveal did not move the book actions ring (%d)",
               menu ? ListFocusSmokeTest::selected(*menu) : -1);
        {
          // Quick Actions, opened with a finger (a gesture or the status bar), mark no row either.
          SETTINGS.quickActionSlots[0] = CrossPointSettings::FORCE_REFRESH;
          SETTINGS.quickActionSlots[1] = CrossPointSettings::LIBRARY;
          InputFocus::buttonsInUse() = false;
          OptionPopup quick;
          QuickActions::showConfiguredPopup(quick, [] {});
          if (!quick.isActive()) fail("Quick Actions did not open");
          if (quick.simulatorFocusShown()) fail("Quick Actions opened by touch highlight a row");
          InputFocus::buttonsInUse() = true;
          QuickActions::showConfiguredPopup(quick, [] {});
          if (!quick.simulatorFocusShown()) fail("Quick Actions opened with a button hide their focus");
        }
        // Opened with a button (a held Confirm, the Menu key): the focus shows at once and the
        // first Down moves it.
        InputFocus::buttonsInUse() = true;
        current->startActivityForResult(
            std::make_unique<FileBrowserActionActivity>(
                renderer, mappedInputManager, "Smoke book by button",
                std::vector<FileBrowserActionActivity::MenuItem>{{FileBrowserAction::Rename, StrId::STR_RENAME},
                                                                 {FileBrowserAction::Delete, StrId::STR_DELETE}},
                false, false),
            [](const ActivityResult&) {});
        listFocusWaitTicks = 0;
        ++listFocusPhase;
        return;
      }
      case 14: {
        auto* menu = dynamic_cast<FileBrowserActionActivity*>(current);
        if (!menu || menu == listFocusTouchMenu) {
          if (++listFocusWaitTicks > 600) fail("Book actions opened by button did not open");
          return;
        }
        if (!ListFocusSmokeTest::shown(*menu) || ListFocusSmokeTest::selected(*menu) != 0)
          fail("Book actions opened with a button do not show the focus on the first action");
        addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        inputScript.push_back(render("Book actions by button Down", 4));
        ++listFocusPhase;
        return;
      }
      case 15: {
        auto* menu = dynamic_cast<FileBrowserActionActivity*>(current);
        if (!menu || ListFocusSmokeTest::selected(*menu) != 1)
          fail("The first Down in book actions opened with a button did not move the focus (%d)",
               menu ? ListFocusSmokeTest::selected(*menu) : -1);
        // Receiving a file from a nearby reader, opened with a finger (File transfer list).
        InputFocus::buttonsInUse() = false;
        current->startActivityForResult(std::make_unique<NearbyBookTransferActivity>(
                                            renderer, mappedInputManager, NearbyBookTransferActivity::Mode::Receive),
                                        [](const ActivityResult&) {});
        listFocusWaitTicks = 0;
        ++listFocusPhase;
        return;
      }
      case 16: {
        if (!waitFor("NearbyBookTransfer")) return;
        auto* nearby = dynamic_cast<NearbyBookTransferActivity*>(current);
        if (!nearby) fail("Nearby receive screen missing");
        if (ListFocusSmokeTest::shown(*nearby)) fail("Nearby receive opened by touch shows a focus ring");
        addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        inputScript.push_back(render("Nearby receive first Down", 4));
        ++listFocusPhase;
        return;
      }
      case 17: {
        auto* nearby = dynamic_cast<NearbyBookTransferActivity*>(current);
        if (!nearby || !ListFocusSmokeTest::shown(*nearby) || ListFocusSmokeTest::selected(*nearby) != 0)
          fail("The first Down on Nearby receive did not only show the ring on Start receiving");
        addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        inputScript.push_back(render("Nearby receive second Down", 4));
        ++listFocusPhase;
        return;
      }
      case 18: {
        auto* nearby = dynamic_cast<NearbyBookTransferActivity*>(current);
        if (!nearby || ListFocusSmokeTest::selected(*nearby) != 1)
          fail("The second Down on Nearby receive did not move the ring to Change folder");
        // Settings > BookOrbit is longer than the screen: a finger swipe must page it.
        InputFocus::buttonsInUse() = false;
        current->startActivityForResult(std::make_unique<BookOrbitSettingsActivity>(renderer, mappedInputManager),
                                        [](const ActivityResult&) {});
        listFocusWaitTicks = 0;
        ++listFocusPhase;
        return;
      }
      case 19: {
        if (!waitFor("BookOrbitSettings")) return;
        auto* bookOrbit = dynamic_cast<BookOrbitSettingsActivity*>(current);
        if (!bookOrbit || bookOrbit->simulatorTopIndex() != 0) fail("BookOrbit settings did not open at the top");
        const int x = renderer.getScreenWidth() / 2;
        const int height = renderer.getScreenHeight();
        inputScript.push_back(touchDown(x, height * 3 / 4));
        inputScript.push_back(touchMove(x, height / 2));
        inputScript.push_back(touchRelease(x, height / 3));
        inputScript.push_back(render("BookOrbit settings swiped up", 4));
        ++listFocusPhase;
        return;
      }
      case 20: {
        auto* bookOrbit = dynamic_cast<BookOrbitSettingsActivity*>(current);
        if (!bookOrbit) fail("BookOrbit settings missing after the swipe");
        // A page that holds every row has nothing to scroll; one that does not must move.
        if (bookOrbit->simulatorOverflows() ? bookOrbit->simulatorTopIndex() <= 0 : bookOrbit->simulatorTopIndex() != 0)
          fail("A swipe up left BookOrbit settings at top %d (rows %s the page)", bookOrbit->simulatorTopIndex(),
               bookOrbit->simulatorOverflows() ? "overflow" : "fit");
        const int x = renderer.getScreenWidth() / 2;
        const int height = renderer.getScreenHeight();
        inputScript.push_back(touchDown(x, height / 3));
        inputScript.push_back(touchMove(x, height / 2));
        inputScript.push_back(touchRelease(x, height * 3 / 4));
        inputScript.push_back(render("BookOrbit settings swiped down", 4));
        ++listFocusPhase;
        return;
      }
      case 21: {
        auto* bookOrbit = dynamic_cast<BookOrbitSettingsActivity*>(current);
        if (!bookOrbit || bookOrbit->simulatorTopIndex() != 0)
          fail("A swipe down did not bring BookOrbit settings back to the top (top %d)",
               bookOrbit ? bookOrbit->simulatorTopIndex() : -1);
        LOG_INF("SMOKE",
                "Simulator smoke test passed: list focus on the option picker, OPDS servers, backups, book actions, "
                "Quick Actions and Nearby receive; BookOrbit settings scroll by touch");
        std::_Exit(0);
      }
      default:
        fail("Unexpected list focus phase");
    }
  }

  // The Wi-Fi networks screen opened with a finger (OrbitInk charter, util/ListFocus.h): no
  // focus ring, each row says in words whether the network is saved or secured (no legend),
  // the first button press only shows the ring and selects nothing, the next one moves it,
  // and a touch hides it again. The script sets CROSSPOINT_SIM_WIFI_NETWORKS and saved
  // credentials for "smoke-saved" (secured) and "smoke-saved-open" (open, no password).
  unsigned wifiFocusPhase = 0;
  unsigned wifiFocusWaitTicks = 0;
  void tickWifiListFocus() {
    if (scriptIndex < inputScript.size()) {
      runReaderInputScript();
      return;
    }
    inputScript.clear();
    scriptIndex = 0;
    auto* wifi = dynamic_cast<WifiSelectionActivity*>(activityManager.simulatorCurrentActivity());
    switch (wifiFocusPhase) {
      case 0:
        if (!mappedInputManager.hasTouchHardware()) fail("Wi-Fi list focus smoke needs a touch profile");
        if (!activityManager.isCurrentActivityNamed("Home")) return;
        InputFocus::buttonsInUse() = false;  // the screen is opened with a finger
        activityManager.simulatorCurrentActivity()->startActivityForResult(
            std::make_unique<WifiSelectionActivity>(renderer, mappedInputManager, false), [](const ActivityResult&) {});
        ++wifiFocusPhase;
        return;
      case 1: {
        if (!wifi || !wifi->simulatorShowsNetworkList()) {
          if (++wifiFocusWaitTicks > 600) fail("Wi-Fi network list did not appear");
          return;
        }
        if (wifi->simulatorFocusShown()) fail("Wi-Fi list opened by touch shows a focus ring");
        const struct {
          const char* ssid;
          StrId expected;
        } rows[] = {{"smoke-saved", StrId::STR_WIFI_SAVED_SECURED},
                    {"smoke-secured", StrId::STR_WIFI_SECURED},
                    {"smoke-open", StrId::STR_WIFI_OPEN},
                    {"smoke-saved-open", StrId::STR_WIFI_SAVED_OPEN}};
        for (const auto& row : rows) {
          const char* subtitle = wifi->simulatorRowSubtitle(row.ssid);
          if (!subtitle || std::strcmp(subtitle, I18N.get(row.expected)) != 0)
            fail("Wi-Fi row %s says \"%s\" instead of \"%s\"", row.ssid, subtitle ? subtitle : "(none)",
                 I18N.get(row.expected));
        }
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Wi-Fi list first Confirm", 4));
        ++wifiFocusPhase;
        return;
      }
      case 2:
        if (!wifi || !wifi->simulatorShowsNetworkList()) fail("First Confirm with no focus ring acted on a network");
        if (!wifi->simulatorFocusShown() || wifi->simulatorSelectedIndex() != 0)
          fail("First Confirm did not show the ring on the first network (%d)", wifi->simulatorSelectedIndex());
        addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        inputScript.push_back(render("Wi-Fi list Down", 4));
        ++wifiFocusPhase;
        return;
      case 3: {
        if (!wifi || !wifi->simulatorFocusShown() || wifi->simulatorSelectedIndex() != 1)
          fail("Down after the reveal did not move the ring (%d)", wifi ? wifi->simulatorSelectedIndex() : -1);
        const int x = renderer.getScreenWidth() / 2;
        const int y = renderer.getScreenHeight() * 4 / 5;  // below the rows, above the button hints
        inputScript.push_back(touchDown(x, y));
        inputScript.push_back(touchRelease(x, y));
        inputScript.push_back(render("Wi-Fi list touch", 4));
        ++wifiFocusPhase;
        return;
      }
      default:
        if (!wifi || !wifi->simulatorShowsNetworkList()) fail("Touch below the rows left the network list");
        if (wifi->simulatorFocusShown()) fail("A touch did not hide the Wi-Fi focus ring");
        LOG_INF("SMOKE", "Simulator smoke test passed: Wi-Fi list focus ring and row status");
        std::_Exit(0);
    }
  }

  // Time zones (beta.3 n° 7): settings saved by beta.2 with UTC+1 become Central Europe, the
  // offset follows summer time on the right night, the offset row is read-only while a zone is
  // chosen, dates of the past use the offset of their own day, and Manual keeps the last offset.
  void tickTimeZone() {
    if (!activityManager.isCurrentActivityNamed("Home")) {
      if (++traceWaitTicks > 600) fail("Home did not open");
      return;
    }
    constexpr uint8_t CENTRAL_EUROPE = 3;
    if (SETTINGS.clockTimeZone != CENTRAL_EUROPE)
      fail("Saved UTC+1 became zone %u, not Central Europe", static_cast<unsigned>(SETTINGS.clockTimeZone));
    const std::string saved = readTraceFile(ORBITINK_DATA_DIR "/crossink-settings.json");
    if (saved.find("\"clockTimeZone\": 3") == std::string::npos &&
        saved.find("\"clockTimeZone\":3") == std::string::npos)
      fail("The chosen time zone was not saved:\n%s", saved.c_str());
    // 29 March 2026: summer time starts at 01:00 UTC (02:00 -> 03:00 local).
    const time_t beforeChange = 1774745940;  // 2026-03-29 00:59:00 UTC
    const time_t afterChange = 1774746000;   // 2026-03-29 01:00:00 UTC
    const time_t winter = 1797325200;        // 2026-12-15 09:00:00 UTC
    const time_t summer = 1782896400;        // 2026-07-01 09:00:00 UTC
    const auto localTime = [&](const time_t when, char* out, const size_t size) {
      SimulatorWallClock::freezeAt(when);
      LocalTime::refresh();
      // The simulator's HalClock prints host local time: apply the offset as lib/hal does.
      const time_t local = when + (static_cast<int>(SETTINGS.clockUtcOffsetQ) - 48) * 15 * 60;
      tm parts{};
      gmtime_r(&local, &parts);
      snprintf(out, size, "%02d:%02d", parts.tm_hour, parts.tm_min);
    };
    char text[16];
    localTime(beforeChange, text, sizeof(text));
    if (SETTINGS.clockUtcOffsetQ != 52 || std::strcmp(text, "01:59") != 0)
      fail("Before the change: offset %u, clock %s (want 52, 01:59)", static_cast<unsigned>(SETTINGS.clockUtcOffsetQ),
           text);
    localTime(afterChange, text, sizeof(text));
    if (SETTINGS.clockUtcOffsetQ != 56 || std::strcmp(text, "03:00") != 0)
      fail("After the change: offset %u, clock %s (want 56, 03:00)", static_cast<unsigned>(SETTINGS.clockUtcOffsetQ),
           text);
    localTime(winter, text, sizeof(text));
    if (SETTINGS.clockUtcOffsetQ != 52 || std::strcmp(text, "10:00") != 0)
      fail("In winter: offset %u, clock %s (want 52, 10:00)", static_cast<unsigned>(SETTINGS.clockUtcOffsetQ), text);
    if (LocalTime::offsetQAt(summer) != 56) fail("A summer date read in winter is not in summer time");
    // The offset row is read-only while a zone is chosen, editable again with Manual.
    const auto& all = getSettingsList();
    const SettingInfo* offsetRow = nullptr;
    for (const auto& setting : all)
      if (setting.valuePtr == &CrossPointSettings::clockUtcOffsetQ) offsetRow = &setting;
    if (!offsetRow || !isSettingDisabled(*offsetRow)) fail("UTC offset row is editable while a zone is chosen");
    SETTINGS.clockTimeZone = 0;
    localTime(summer, text, sizeof(text));
    if (SETTINGS.clockUtcOffsetQ != 52) fail("Manual did not keep the last offset");
    if (isSettingDisabled(*offsetRow)) fail("UTC offset row stays read-only with Manual");
    SimulatorWallClock::thaw();
    LOG_INF("SMOKE", "Simulator smoke test passed: time zone");
    std::_Exit(0);
  }

  // Diagnostics detailed trace (beta.3 n° 18): one line per touch, button and screen, a frame
  // line with the time since the input, nothing private, the file rotation, the automatic
  // switch-off after the chosen duration, and nothing written once it is off.
  std::string readTraceFile(const char* path) {
    auto file = Storage.open(path, O_RDONLY);
    if (!file) return {};
    std::string text(static_cast<size_t>(file.size()), '\0');
    const int read = file.read(reinterpret_cast<uint8_t*>(&text[0]), text.size());
    file.close();
    text.resize(read > 0 ? static_cast<size_t>(read) : 0);
    return text;
  }

  void tickDetailedTrace() {
    if (scriptIndex < inputScript.size()) {
      runReaderInputScript();
      return;
    }
    inputScript.clear();
    scriptIndex = 0;
    static constexpr const char* kSentinel = "PRIVATE_TRACE_SENTINEL";
    static constexpr const char* kTypedSecret = "pqqp";
    switch (tracePhase) {
      case 0: {
        if (!mappedInputManager.hasTouchHardware()) fail("Detailed trace smoke needs a touch profile");
        if (!activityManager.isCurrentActivityNamed("Home")) {
          if (++traceWaitTicks > 600) fail("Home did not open");
          return;
        }
        if (Trace::active()) fail("Detailed trace is on by default");
        TraceLog::clearFiles();
        {
          RenderLock lock;
          std::strcpy(SETTINGS.deviceName, kSentinel);
          std::strcpy(SETTINGS.opdsServerUrl, kSentinel);
          std::strcpy(SETTINGS.opdsPassword, kSentinel);
          SETTINGS.diagTrace = 1;
          SETTINGS.diagTraceMinutes = 0;  // 15 min
          SETTINGS.diagLogEnabled = 1;
        }
        Diagnostics::applySettings();
        if (!Trace::active()) fail("Detailed trace did not start");
        const uint32_t left = Trace::remainingSeconds();
        if (left < 14 * 60 || left > 15 * 60) fail("Detailed trace period is %lu s, not 15 min", (unsigned long)left);
        const int x = renderer.getScreenWidth() / 2;
        inputScript.push_back(touchDown(x, 8));  // status band: no action
        inputScript.push_back(touchRelease(x, 8));
        inputScript.push_back(render("Trace tap", 4));
        ++tracePhase;
        return;
      }
      case 1:
        activityManager.simulatorCurrentActivity()->startActivityForResult(
            std::make_unique<AboutActivity>(renderer, mappedInputManager), [](const ActivityResult&) {});
        inputScript.push_back(render("Trace About", 6));
        ++tracePhase;
        return;
      case 2:
        if (!activityManager.isCurrentActivityNamed("About")) fail("About did not open");
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("Trace Back", 6));
        ++tracePhase;
        return;
      case 3:
        // Text entry: a password typed with the finger must leave no input or frame line.
        if (!activityManager.isCurrentActivityNamed("Home")) fail("Back did not return Home");
        activityManager.simulatorCurrentActivity()->startActivityForResult(
            std::make_unique<KeyboardEntryActivity>(renderer, mappedInputManager, "Password", "", 64,
                                                    InputType::Password),
            [](const ActivityResult&) {});
        inputScript.push_back(render("Trace keyboard", 6));
        ++tracePhase;
        return;
      case 4: {
        auto* keyboard = dynamic_cast<KeyboardEntryActivity*>(activityManager.simulatorCurrentActivity());
        if (!keyboard) fail("Keyboard did not open");
        for (const char key : std::string(kTypedSecret)) {
          int x = 0;
          int y = 0;
          if (!ScreenCalibrationSmokeTest::keyboardKeyCenter(*keyboard, key, x, y)) fail("No key '%c'", key);
          inputScript.push_back(touchDown(x, y));
          inputScript.push_back(touchRelease(x, y));
          inputScript.push_back(render("Trace key", 2));
        }
        ++tracePhase;
        return;
      }
      case 5: {
        auto* keyboard = dynamic_cast<KeyboardEntryActivity*>(activityManager.simulatorCurrentActivity());
        if (!keyboard || ScreenCalibrationSmokeTest::keyboardText(*keyboard) != kTypedSecret)
          fail("Typed password is \"%s\", not the sentinel",
               keyboard ? ScreenCalibrationSmokeTest::keyboardText(*keyboard).c_str() : "(no keyboard)");
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("Trace keyboard Back", 6));
        ++tracePhase;
        return;
      }
      case 6: {
        if (!activityManager.isCurrentActivityNamed("Home")) fail("Back did not close the keyboard");
        // A tap that lands while a frame is being drawn is shown by the next frame: the frame
        // in progress must not claim it (beta.3 A4 report P1).
        // Each frame keeps its own drawing time: the tap must not reset it mid-render.
        Trace::frameStarting();
        {
          trace::Span drawing(trace::Phase::Render);
          std::this_thread::sleep_for(std::chrono::milliseconds(40));
          Trace::tap(1, 1);
        }
        Trace::frame("TraceProbeDuring");
        Trace::frameStarting();
        {
          trace::Span drawing(trace::Phase::Render);
          std::this_thread::sleep_for(std::chrono::milliseconds(40));
        }
        Trace::frame("TraceProbeNext");
        if (!TraceLog::flush()) fail("Trace flush failed");
        const std::string text = readTraceFile(TraceLog::PATH);
        for (const char* expected : {"trace on for 15 min", "input touch ", "input tap ", "screen open About",
                                     "frame About", "input back press", "input back release", "screen close About",
                                     "screen open Home", "frame Home", " ms after back"}) {
          if (text.find(expected) == std::string::npos) fail("Trace file lacks \"%s\":\n%s", expected, text.c_str());
        }
        if (text.find("frame TraceProbeDuring: ") == std::string::npos)
          fail("A frame drawn before a tap claimed it:\n%s", text.c_str());
        const auto probeDraw = [&text](const char* name) {
          const size_t at = text.find(name);
          const size_t draw = at == std::string::npos ? at : text.find("draw=", at);
          return draw == std::string::npos ? -1L : std::strtol(text.c_str() + draw + 5, nullptr, 10);
        };
        if (probeDraw("frame TraceProbeDuring") < 30 || probeDraw("frame TraceProbeNext") < 30)
          fail("A probe frame lost its drawing time (during %ld ms, next %ld ms):\n%s",
               probeDraw("frame TraceProbeDuring"), probeDraw("frame TraceProbeNext"), text.c_str());
        const size_t nextAt = text.find("frame TraceProbeNext ");
        const std::string nextLine =
            nextAt == std::string::npos ? std::string() : text.substr(nextAt, text.find('\n', nextAt) - nextAt);
        if (nextLine.find(" ms after tap:") == std::string::npos)
          fail("The frame after a tap during a render does not report it:\n%s", text.c_str());
        if (text.find(kSentinel) != std::string::npos) fail("Trace file holds private settings text");
        const size_t keyboardOpen = text.find("screen open KeyboardEntry");
        const size_t keyboardClose = text.find("screen close KeyboardEntry");
        if (keyboardOpen == std::string::npos || keyboardClose == std::string::npos || keyboardClose < keyboardOpen)
          fail("Trace file lacks the keyboard screen lines");
        const std::string typing = text.substr(keyboardOpen, keyboardClose - keyboardOpen);
        if (typing.find("input masked (text entry)") == std::string::npos) fail("Keyboard input was not masked");
        for (const char* leak : {"input touch", "input tap", "input swipe", "input long", " press", " release",
                                 "frame KeyboardEntry", "ms after"}) {
          if (typing.find(leak) != std::string::npos)
            fail("Trace file shows \"%s\" while the password was typed:\n%s", leak, typing.c_str());
        }
        if (text.find("input unmasked", keyboardClose) == std::string::npos)
          fail("Trace did not unmask after the keyboard");
        // The trace stays out of the journal (system.log), which the journal switch writes.
        DiagnosticsLog::flush();
        const std::string journal = readTraceFile(ORBITINK_DATA_DIR "/diagnostics/system.log");
        if (journal.empty()) fail("Journal was not written during the trace smoke");
        if (journal.find("[TRC]") != std::string::npos || journal.find("input masked") != std::string::npos)
          fail("Trace lines reached system.log");
        const char* book = std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK");
        if (book && *book && text.find(book) != std::string::npos) fail("Trace file holds a book path");
        // Rotation: well past one file, the older half moves to trace.1.log and both stay bounded.
        char line[128];
        for (int i = 0; i < 6000; ++i) {
          const int length = snprintf(line, sizeof(line), "[0] rotation filler %05d %s\n", i,
                                      "................................................................");
          TraceLog::push(line, static_cast<size_t>(length));
          if (i % 20 == 0) TraceLog::flush();
        }
        TraceLog::flush();
        auto current = Storage.open(TraceLog::PATH, O_RDONLY);
        auto previous = Storage.open(TraceLog::PATH_1, O_RDONLY);
        if (!current || !previous) fail("Trace rotation did not keep two files");
        const uint32_t currentSize = current.size();
        const uint32_t previousSize = previous.size();
        current.close();
        previous.close();
        if (currentSize > TraceLog::FILE_BYTES || previousSize > TraceLog::FILE_BYTES)
          fail("Trace files outgrew their limit (%lu, %lu)", (unsigned long)currentSize, (unsigned long)previousSize);
        const TraceLog::Status status = TraceLog::status();
        if (status.droppedLines != 0)
          fail("Trace dropped %lu lines while flushed often", (unsigned long)status.droppedLines);
        // Automatic switch-off once the period is over: the setting is saved off.
        Trace::simulatorAdvance(15 * 60);
        Trace::service();
        if (Trace::active() || SETTINGS.diagTrace != 0) fail("Detailed trace did not switch itself off");
        const std::string after = readTraceFile(TraceLog::PATH);
        if (after.find("trace off (time is up)") == std::string::npos) fail("Trace file lacks the switch-off line");
        const int x = renderer.getScreenWidth() / 2;
        inputScript.push_back(touchDown(x, 8));
        inputScript.push_back(touchRelease(x, 8));
        inputScript.push_back(render("Trace tap after off", 4));
        traceSizeAfterOff = after.size();
        ++tracePhase;
        return;
      }
      default: {
        TraceLog::flush();
        if (readTraceFile(TraceLog::PATH).size() != traceSizeAfterOff) fail("Trace still written after switch-off");
        LOG_INF("SMOKE", "Simulator smoke test passed: detailed trace");
        std::_Exit(0);
      }
    }
  }

  // The frontlight time picker as users see it: OrbitInk chrome, the device's default
  // calibration, 24-hour clock (the default) then 12-hour clock. Each pass types an hour
  // on the keypad and returns minutes since midnight through OK.
  void tickTimePicker() {
    struct Pass {
      uint8_t clockFormat;
      uint16_t start;
      int16_t first;   // keypad value, or -5 = switch AM/PM with the buttons (Left, then Down)
      int16_t second;  // -1 = backspace, -3 = none
      unsigned hourAfter;
      int result;
      const char* capture;
    };
    // 24 h from 08:03: "2" then "0" is 20:03; "2" then "5" keeps 02:03 (25 is no hour).
    // 12 h from 08:03: "1", backspace, "0" is 12 AM, i.e. 00:03. From 20:03 (8 PM): "9" keeps
    // the afternoon, 21:03; switching AM/PM gives 08:03.
    static constexpr uint16_t kMorning = 8 * 60 + 3;
    static constexpr uint16_t kEvening = 20 * 60 + 3;
    static constexpr Pass passes[] = {{0, kMorning, 2, 0, 20, 20 * 60 + 3, "time-picker-24h"},
                                      {0, kMorning, 2, 5, 2, 2 * 60 + 3, "time-picker-24h-invalid"},
                                      {1, kMorning, 1, -1, 0, 3, "time-picker-12h"},
                                      {1, kEvening, 9, -3, 21, 21 * 60 + 3, "time-picker-12h-pm"},
                                      {1, kEvening, -5, -3, 8, 8 * 60 + 3, "time-picker-12h-switch"}};
    if (scriptIndex < inputScript.size()) {
      runReaderInputScript();
      return;
    }
    inputScript.clear();
    scriptIndex = 0;
    const Pass& pass = passes[calibrationPickerPass];
    const int margin = std::max<int>(1, HalScreenCalibration::defaults().edges[0] - 1);
    const auto tap = [&](const int16_t value) {
      auto* picker = dynamic_cast<FrontlightTimePickerActivity*>(activityManager.simulatorCurrentActivity());
      RenderLock lock;
      freeink::ui::Interaction hit;
      if (!picker || !ScreenCalibrationSmokeTest::timePickerHit(*picker, value, hit, margin))
        fail("Time picker key %d missing or ink outside the calibrated screen", value);
      inputScript.push_back(touchDown(hit.rect.x + hit.rect.width / 2, hit.rect.y + hit.rect.height / 2));
      inputScript.push_back(touchRelease(hit.rect.x + hit.rect.width / 2, hit.rect.y + hit.rect.height / 2));
      inputScript.push_back(render("Time picker touch", 4));
    };
    switch (calibrationPhase++) {
      case 0: {
        if (!mappedInputManager.hasTouchHardware()) fail("Time picker smoke needs a touch profile");
        {
          RenderLock lock;
          setSmokeTheme(smoke_theme::BOOKORBIT);
          SETTINGS.uiScale = CrossPointSettings::UI_SCALE_SMALL;
          SETTINGS.clockFormat = pass.clockFormat;
          UITheme::getInstance().reload();
          renderer.setOrientation(GfxRenderer::Portrait);
          renderer.setViewableInsets(HalScreenCalibration::defaults());
        }
        calibrationPickerResult = -1;
        activityManager.simulatorCurrentActivity()->startActivityForResult(
            std::make_unique<FrontlightTimePickerActivity>(renderer, mappedInputManager, StrId::STR_FRONTLIGHT_SCHEDULE,
                                                           pass.start),
            [this](const ActivityResult& result) {
              if (!result.isCancelled && std::holds_alternative<IntervalResult>(result.data))
                calibrationPickerResult = static_cast<int>(std::get<IntervalResult>(result.data).value);
            });
        queueStep("Time picker entry", SmokeStep::Start, 4);
        break;
      }
      case 1: {
        const auto* picker = dynamic_cast<FrontlightTimePickerActivity*>(activityManager.simulatorCurrentActivity());
        if (!picker) fail("Time picker did not open");
        if (ScreenCalibrationSmokeTest::timePickerShowsPeriod(*picker) != (pass.clockFormat == 1))
          fail("Time picker AM/PM field does not follow the clock format (%u)", pass.clockFormat);
        if (ScreenCalibrationSmokeTest::timePickerHour(*picker) != pass.start / 60u)
          fail("Time picker did not open at its stored time (%u)", pass.start);
        {
          RenderLock lock;
          captureStatusBarScreen(pass.capture);
        }
        if (pass.first == -5) {
          addTap(MappedInputManager::Button::Left);  // Hour -> AM/PM (the fields wrap)
          addTap(MappedInputManager::Button::Down);  // switch it
          inputScript.push_back(render("Time picker AM/PM switched", 4));
        } else {
          tap(pass.first);
        }
        break;
      }
      case 2:
        if (pass.second != -3)
          tap(pass.second);
        else
          queueStep("Time picker idle", SmokeStep::Start, 1);
        break;
      case 3: {
        const auto* picker = dynamic_cast<FrontlightTimePickerActivity*>(activityManager.simulatorCurrentActivity());
        if (pass.second == -1) {
          // Backspace cleared the pending "1": "0" now selects midnight.
          tap(0);
          break;
        }
        queueStep("Time picker typed", SmokeStep::Start, 1);
        (void)picker;
        break;
      }
      case 4: {
        const auto* picker = dynamic_cast<FrontlightTimePickerActivity*>(activityManager.simulatorCurrentActivity());
        if (!picker || ScreenCalibrationSmokeTest::timePickerHour(*picker) != pass.hourAfter)
          fail("Time picker hour %u after typing, expected %u",
               picker ? ScreenCalibrationSmokeTest::timePickerHour(*picker) : 99u, pass.hourAfter);
        tap(-2);
        break;
      }
      case 5:
        if (calibrationPickerResult != pass.result)
          fail("Time picker OK returned %d, expected %d", calibrationPickerResult, pass.result);
        if (++calibrationPickerPass < std::size(passes)) {
          calibrationPhase = 0;
          queueStep("Time picker next pass", SmokeStep::Start, 1);
          break;
        }
        LOG_INF("SMOKE", "Simulator smoke test passed: frontlight time picker 24-hour and 12-hour entry, AM/PM switch");
        std::_Exit(0);
    }
  }

  void tickCalibration() {
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_THEME_CALIBRATION")) {
      RenderLock lock;
      if (!ScreenCalibrationSmokeTest::themeArtwork(
              [this](const std::string& name) { captureStatusBarScreen(name.c_str()); }))
        fail("Theme calibration artwork escaped the safe area");
      if (!ScreenCalibrationSmokeTest::themeCoverGeneration(
              [this](const std::string& name) { captureStatusBarScreen(name.c_str()); }))
        fail("Theme thumbnail generation did not match its displayed size");
      if (!ScreenCalibrationSmokeTest::orbitInkViewport(
              lock, [this](const std::string& name) { captureStatusBarScreen(name.c_str()); }))
        fail("OrbitInk screens drew in the hidden border of a wide calibration");
      LOG_INF("SMOKE", "Simulator smoke test passed: Minimal/Dashboard calibrated home and sleep artwork");
      std::_Exit(0);
    }
    if (scriptIndex < inputScript.size()) {
      runReaderInputScript();
      return;
    }
    inputScript.clear();
    scriptIndex = 0;
    const auto renderCapture = [&](const char* name) {
      RenderLock lock;
      captureStatusBarScreen(name);
    };
    const auto tapControl = [&](ScreenCalibrationActivity& editor, int value) {
      freeink::ui::Interaction hit;
      bool found = false;
      for (int y = 48; y < renderer.getScreenHeight() - 48 && !found; y += 4) {
        for (int x = 48; x < renderer.getScreenWidth() - 48; x += 4) {
          if (editor.simulatorHit(x, y, hit) && hit.value == value) {
            found = true;
            break;
          }
        }
      }
      if (!found) fail("Calibration touch target not published: %d", value);
      inputScript.push_back(touchDown(hit.rect.x + hit.rect.width / 2, hit.rect.y + hit.rect.height / 2));
      inputScript.push_back(touchRelease(hit.rect.x + hit.rect.width / 2, hit.rect.y + hit.rect.height / 2));
    };
    const auto openTimePicker = [&] {
      {
        RenderLock lock;
        setSmokeTheme(calibrationPickerPass == 0 ? smoke_theme::CLASSIC : smoke_theme::MINIMAL);
        SETTINGS.uiScale = CrossPointSettings::UI_SCALE_SMALL;
        UITheme::getInstance().reload();
        renderer.setOrientation(GfxRenderer::Portrait);
        renderer.setViewableInsets(ScreenInsets{{{32, 32, 32, 32}}});
      }
      calibrationPickerResult = -1;
      activityManager.simulatorCurrentActivity()->startActivityForResult(
          std::make_unique<FrontlightTimePickerActivity>(renderer, mappedInputManager, StrId::STR_FRONTLIGHT_SCHEDULE,
                                                         8 * 60 + 3),
          [this](const ActivityResult& result) {
            if (!result.isCancelled && std::holds_alternative<IntervalResult>(result.data))
              calibrationPickerResult = static_cast<int>(std::get<IntervalResult>(result.data).value);
          });
      queueStep("Calibration time picker entry", SmokeStep::Start, 4);
    };
    const auto tapTimePicker = [&](const int16_t value) {
      auto* picker = dynamic_cast<FrontlightTimePickerActivity*>(activityManager.simulatorCurrentActivity());
      RenderLock lock;
      freeink::ui::Interaction hit;
      if (!picker || !ScreenCalibrationSmokeTest::timePickerHit(*picker, value, hit))
        fail("Calibration time picker key %d or field bounds failed", value);
      inputScript.push_back(touchDown(hit.rect.x + hit.rect.width / 2, hit.rect.y + hit.rect.height / 2));
      inputScript.push_back(touchRelease(hit.rect.x + hit.rect.width / 2, hit.rect.y + hit.rect.height / 2));
      inputScript.push_back(render("Calibration time picker touch", 4));
    };
    switch (calibrationPhase++) {
      case 0: {
        {
          RenderLock lock;
          renderer.setOrientation(GfxRenderer::LandscapeClockwise);
        }
        activityManager.replaceActivity(std::make_unique<SettingsActivity>(renderer, mappedInputManager));
        queueStep("Calibration Settings entry", SmokeStep::Start, 4);
        break;
      }
      case 1: {
        auto settings = buildGroupedDisplaySettingsList(getSettingsList());
        hideDisplayStatusBarUnderOrbitInkChrome(settings, OrbitInkUi::chromeApplies());
        const auto it = std::find_if(settings.begin(), settings.end(), [](const auto& setting) {
          return setting.action == SettingAction::ScreenCalibration;
        });
        if (it == settings.end()) fail("Calibration missing from Display Settings");
        for (auto i = settings.begin(); i <= it; ++i)
          addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Calibration opened from Settings", 4));
        inputScript.push_back(assertActivity("ScreenCalibration"));
        break;
      }
      case 2: {
        auto* editor = dynamic_cast<ScreenCalibrationActivity*>(activityManager.simulatorCurrentActivity());
        if (!editor || renderer.getOrientation() != GfxRenderer::Portrait) fail("Calibration portrait entry failed");
        renderCapture("calibration-initial");
        calibrationExpected = renderer.getCalibrationInsets();
        addTap(MappedInputManager::Button::Confirm);
        for (int i = 0; i < 12; ++i) addTap(MappedInputManager::Button::Up);
        for (int i = 0; i < 20; ++i) addTap(MappedInputManager::Button::Down);
        addTap(MappedInputManager::Button::Confirm);
        addTap(MappedInputManager::Button::Down);
        addTap(MappedInputManager::Button::Confirm);
        for (int i = 0; i < 5; ++i) addTap(MappedInputManager::Button::Down);
        addTap(MappedInputManager::Button::Confirm);
        calibrationExpected.edges[0] = 20;
        calibrationExpected.adjust(1, 5);
        inputScript.push_back(render("Calibration button draft", 4));
        break;
      }
      case 3: {
        auto* editor = dynamic_cast<ScreenCalibrationActivity*>(activityManager.simulatorCurrentActivity());
        if (!editor || editor->simulatorDraft() != calibrationExpected ||
            renderer.getCalibrationInsets() != HalScreenCalibration::defaults())
          fail("Calibration draft changed live geometry");
        renderCapture("calibration-edited-buttons");
        // Tune both corner rows with buttons, independently of edge calibration.
        for (int i = 0; i < 3; ++i) addTap(MappedInputManager::Button::Down);
        addTap(MappedInputManager::Button::Confirm);
        for (int i = 0; i < 40; ++i) addTap(MappedInputManager::Button::Down);
        addTap(MappedInputManager::Button::Confirm);
        addTap(MappedInputManager::Button::Down);
        addTap(MappedInputManager::Button::Confirm);
        for (int i = 0; i < 12; ++i) addTap(MappedInputManager::Button::Down);
        addTap(MappedInputManager::Button::Confirm);
        // Relative to the device defaults (the EEGO A4 starts at 35 px, other profiles at 0).
        calibrationExpected.adjustCorner(0, 40);
        calibrationExpected.adjustCorner(1, 12);
        for (int i = 0; i < 2; ++i) addTap(MappedInputManager::Button::Down);
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Calibration saved back to Settings", 4));
        inputScript.push_back(assertActivity("Settings"));
        break;
      }
      case 4:
        if (renderer.getCalibrationInsets() != calibrationExpected ||
            HalScreenCalibration::load() != calibrationExpected ||
            renderer.getOrientation() != GfxRenderer::LandscapeClockwise)
          fail("Calibration save or orientation restore failed");
        {
          const auto* settings = dynamic_cast<SettingsActivity*>(activityManager.simulatorCurrentActivity());
          if (!settings) fail("Calibration did not return to Settings");
          // Settings draws in the logical viewport; its safe area, placed on the
          // whole panel, must be exactly the saved calibration.
          const auto safe = settings->simulatorSafeRect();
          const auto expected = calibrationExpected.rotated(static_cast<unsigned>(renderer.getOrientation()));
          const int vx = renderer.getViewportX();
          const int vy = renderer.getViewportY();
          renderer.setFullPanel(true);
          const int panelW = renderer.getScreenWidth();
          const int panelH = renderer.getScreenHeight();
          renderer.setFullPanel(false);
          if (safe.x + vx != expected.edges[3] || safe.y + vy != expected.edges[0] ||
              safe.width != panelW - expected.edges[1] - expected.edges[3] ||
              safe.height != panelH - expected.edges[0] - expected.edges[2])
            fail("Settings kept its old calibration safe area");
        }
        renderCapture("calibration-save-return");
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Calibration reopened", 4));
        break;
      case 5: {
        auto* editor = dynamic_cast<ScreenCalibrationActivity*>(activityManager.simulatorCurrentActivity());
        if (!editor || editor->simulatorDraft() != calibrationExpected)
          fail("Calibration reopen lost persisted values");
        renderCapture("calibration-custom-corners");
        for (int i = 0; i < 6; ++i) addTap(MappedInputManager::Button::Down);
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Calibration reset draft", 4));
        break;
      }
      case 6: {
        auto* editor = dynamic_cast<ScreenCalibrationActivity*>(activityManager.simulatorCurrentActivity());
        if (!editor || editor->simulatorDraft() != HalScreenCalibration::defaults() ||
            renderer.getCalibrationInsets() != calibrationExpected ||
            HalScreenCalibration::load() != calibrationExpected)
          fail("Calibration Reset was not transactional");
        renderCapture("calibration-reset-draft");
        addTap(MappedInputManager::Button::Down);
        addTap(MappedInputManager::Button::Down);
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Calibration cancelled", 4));
        inputScript.push_back(assertActivity("Settings"));
        break;
      }
      case 7:
        if (renderer.getCalibrationInsets() != calibrationExpected ||
            HalScreenCalibration::load() != calibrationExpected ||
            renderer.getOrientation() != GfxRenderer::LandscapeClockwise)
          fail("Calibration Cancel changed saved geometry");
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Calibration touch entry", 4));
        break;
      case 8: {
        auto* editor = dynamic_cast<ScreenCalibrationActivity*>(activityManager.simulatorCurrentActivity());
        if (!editor) fail("Calibration touch entry failed");
        if (mappedInputManager.hasTouch()) {
          tapControl(*editor, 16);  // Right edge increase.
          calibrationExpected.adjust(1, 1);
          tapControl(*editor, 19);  // Top corner increase.
          tapControl(*editor, 14);  // Bottom corner decrease.
          calibrationExpected.adjustCorner(0, 1);
          calibrationExpected.adjustCorner(1, -1);
        } else {
          addTap(MappedInputManager::Button::Confirm);
          addTap(MappedInputManager::Button::Down);
          addTap(MappedInputManager::Button::Confirm);
          calibrationExpected.adjust(0, 1);
        }
        inputScript.push_back(render("Calibration touch draft", 4));
        break;
      }
      case 9: {
        auto* editor = dynamic_cast<ScreenCalibrationActivity*>(activityManager.simulatorCurrentActivity());
        if (!editor || editor->simulatorDraft() != calibrationExpected) fail("Calibration touch adjustment failed");
        renderCapture("calibration-edited-touch");
        if (mappedInputManager.hasTouch())
          tapControl(*editor, 7);
        else {
          for (int i = 0; i < 7; ++i) addTap(MappedInputManager::Button::Down);
          addTap(MappedInputManager::Button::Confirm);
        }
        inputScript.push_back(render("Calibration touch saved", 4));
        break;
      }
      case 10: {
        if (!activityManager.isCurrentActivityNamed("Settings") ||
            renderer.getCalibrationInsets() != calibrationExpected ||
            HalScreenCalibration::load() != calibrationExpected)
          fail("Calibration touch save failed");
        {
          RenderLock lock;
          SETTINGS.uiScale = CrossPointSettings::UI_SCALE_LARGE;
        }
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Calibration current language large UI", 4));
        break;
      }
      case 11: {
        auto* editor = dynamic_cast<ScreenCalibrationActivity*>(activityManager.simulatorCurrentActivity());
        if (!editor) fail("Calibration localized reopen failed");
        renderCapture("calibration-localized-large");
        const char* storage = std::getenv("ORBITINK_CALIBRATION_PATH");
        calibrationStoragePath = storage ? storage : ".screen-calibration.nvs";
        setenv("ORBITINK_CALIBRATION_PATH", "/missing-calibration-directory/settings", 1);
        if (mappedInputManager.hasTouch()) {
          tapControl(*editor, 15);
          inputScript.push_back(render("Calibration unsaved touch edit", 4));
          tapControl(*editor, 7);
        } else {
          addTap(MappedInputManager::Button::Confirm);
          addTap(MappedInputManager::Button::Down);
          addTap(MappedInputManager::Button::Confirm);
          for (int i = 0; i < 7; ++i) addTap(MappedInputManager::Button::Down);
          addTap(MappedInputManager::Button::Confirm);
        }
        inputScript.push_back(render("Calibration save error", 4));
        break;
      }
      case 12: {
        auto* editor = dynamic_cast<ScreenCalibrationActivity*>(activityManager.simulatorCurrentActivity());
        if (!editor || !editor->simulatorSaveFailed() || renderer.getCalibrationInsets() != calibrationExpected)
          fail("Calibration save error changed live geometry or dismissed the editor");
        renderCapture("calibration-save-failed");
        setenv("ORBITINK_CALIBRATION_PATH", calibrationStoragePath.c_str(), 1);
        if (HalScreenCalibration::load() != calibrationExpected) fail("Failed save changed persisted geometry");
        if (mappedInputManager.hasTouch())
          tapControl(*editor, 8);
        else
          addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("Calibration save failure cancelled", 4));
        break;
      }
      case 13: {
        if (!activityManager.isCurrentActivityNamed("Settings"))
          fail("Calibration error cancel did not restore Settings");
        RenderLock lock;
        if (!ScreenCalibrationSmokeTest::safeAreaContract(
                lock, [this](const std::string& name) { captureStatusBarScreen(name.c_str()); }))
          fail("Calibration default/custom UI boundary contract failed");
        if (!ScreenCalibrationSmokeTest::geometry(
                lock, [this](const std::string& name) { captureStatusBarScreen(name.c_str()); }))
          fail("Calibration maximum headers, status, touch targets, or list bounds failed");
        if (!ScreenCalibrationSmokeTest::calibrationEditor(
                lock, [this](const std::string& name) { captureStatusBarScreen(name.c_str()); }))
          fail("Calibration responsive controls or draft preview failed");
        if (!ScreenCalibrationSmokeTest::cornerClearance(
                [this](const std::string& name) { captureStatusBarScreen(name.c_str()); }))
          fail("Corner clearance changed status bar vertical position");
        if (!ScreenCalibrationSmokeTest::statusBarOrigin(lock))
          fail("Calibration status bar origin differs between screens");
        if (!ScreenCalibrationSmokeTest::keyboardAndHints(
                lock, [this](const std::string& name) { captureStatusBarScreen(name.c_str()); }))
          fail("Calibration hints, keyboard edge keys, or font picker resume failed");
        for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise,
                                       GfxRenderer::PortraitInverted, GfxRenderer::LandscapeCounterClockwise}) {
          renderer.setOrientation(orientation);
          renderer.clearScreen();
          const auto safe = UITheme::getInstance().getScreenSafeArea(renderer);
          const auto expected = calibrationExpected.rotated(static_cast<unsigned>(orientation));
          const auto panel = ScreenCalibrationSmokeTest::panelFrame();
          if (safe.x + panel.x != expected.edges[3] || safe.y + panel.y != expected.edges[0] ||
              safe.width != panel.width - expected.edges[1] - expected.edges[3] ||
              safe.height != panel.height - expected.edges[0] - expected.edges[2])
            fail("Calibration safe area did not rotate");
          renderer.drawRect(safe.x, safe.y, safe.width, safe.height);
          GUI.drawHeader(renderer, Rect{safe.x, safe.y + 40, safe.width, 100}, tr(STR_SCREEN_CALIBRATION));
          captureStatusBarScreen(("calibration-orientation-" + std::to_string(static_cast<int>(orientation))).c_str());
        }
        renderer.setOrientation(GfxRenderer::Portrait);
        if (!ScreenCalibrationSmokeTest::txt(lock))
          fail("TXT calibration reflow or reading-position preservation failed");
        captureStatusBarScreen("calibration-txt-reflow");
        lock.unlock();
        activityManager.goToReader(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"));
        queueStep("Calibration EPUB entry", SmokeStep::Start, 5);
        break;
      }
      case 14: {
        auto* reader = dynamic_cast<EpubReaderActivity*>(activityManager.simulatorCurrentActivity());
        if (!reader || !ScreenCalibrationSmokeTest::epubReady(*reader)) {
          --calibrationPhase;
          queueStep("Calibration EPUB ready", SmokeStep::Start, 4);
          break;
        }
        renderCapture("calibration-epub-before-reflow");
        if (!ScreenCalibrationSmokeTest::reflowEpub(*reader))
          fail("EPUB did not invalidate changed calibration dimensions");
        queueStep("Calibration EPUB reflow", SmokeStep::Start, 5);
        break;
      }
      case 15: {
        auto* reader = dynamic_cast<EpubReaderActivity*>(activityManager.simulatorCurrentActivity());
        if (!reader || !ScreenCalibrationSmokeTest::epubReady(*reader)) {
          --calibrationPhase;
          queueStep("Calibration EPUB reflow complete", SmokeStep::Start, 4);
          break;
        }
        RenderLock lock;
        if (!ScreenCalibrationSmokeTest::reflowedEpub(*reader))
          fail("EPUB calibration reflow lost position or viewport");
        captureStatusBarScreen("calibration-epub-after-reflow");
        lock.unlock();
        activityManager.goHome();
        queueStep("Calibration Home resume entry", SmokeStep::Start, 4);
        break;
      }
      case 16: {
        auto* home = dynamic_cast<HomeActivity*>(activityManager.simulatorCurrentActivity());
        if (!home) fail("Calibration Home entry failed");
        calibrationResumedHome = home;
        home->onFrontlightPanelOpened();
        {
          RenderLock lock;
          renderer.setViewableInsets(ScreenInsets{{{32, 32, 32, 32}}});
        }
        home->onFrontlightPanelClosed();
        queueStep("Calibration Home geometry rebuilt", SmokeStep::Start, 4);
        break;
      }
      case 17: {
        if (!activityManager.isCurrentActivityNamed("Home") ||
            activityManager.simulatorCurrentActivity() == calibrationResumedHome)
          fail("Home did not recreate layout after calibration returned from panel");
        renderCapture("calibration-home-resume-max32");
        activityManager.goToFileBrowser("/books");
        queueStep("Calibration browser resume entry", SmokeStep::Start, 4);
        break;
      }
      case 18: {
        auto* browser = dynamic_cast<FileBrowserActivity*>(activityManager.simulatorCurrentActivity());
        if (!browser || browser->simulatorSafeRect().x + ScreenCalibrationSmokeTest::panelFrame().x != 32)
          fail("Browser initial calibration bounds failed");
        {
          RenderLock lock;
          renderer.setViewableInsets(HalScreenCalibration::defaults());
        }
        browser->onFrontlightPanelClosed();
        queueStep("Calibration browser defaults restored", SmokeStep::Start, 4);
        break;
      }
      case 19: {
        auto* browser = dynamic_cast<FileBrowserActivity*>(activityManager.simulatorCurrentActivity());
        if (!browser || browser->simulatorSafeRect().x != HalScreenCalibration::defaults().edges[3] ||
            browser->simulatorSafeRect().y != HalScreenCalibration::defaults().edges[0])
          fail("Browser retained old SDK bounds after calibration reset");
        renderCapture("calibration-browser-resume-reset");
        if (mappedInputManager.hasTouchHardware()) {
          openTimePicker();
          break;
        }
        LOG_INF("SMOKE",
                "Simulator smoke test passed: calibration buttons/touch, persistence/errors, localization, rotations, "
                "headers/list bounds, suspended Home/browser/menu, TXT/EPUB reflow");
        std::_Exit(0);
      }
      case 20:
        renderCapture(calibrationPickerPass == 0 ? "calibration-time-picker-classic-max32"
                                                 : "calibration-time-picker-roundedraff-max32");
        tapTimePicker(1);
        break;
      case 21:
        // The pending first digit enables the adjacent backspace target.
        {
          auto* picker = dynamic_cast<FrontlightTimePickerActivity*>(activityManager.simulatorCurrentActivity());
          RenderLock lock;
          freeink::ui::Interaction hit;
          if (!picker || !ScreenCalibrationSmokeTest::timePickerHit(*picker, -1, hit))
            fail("Calibration time picker backspace bounds failed");
        }
        tapTimePicker(-1);
        break;
      case 22:
        tapTimePicker(0);
        break;
      case 23: {
        const auto* picker = dynamic_cast<FrontlightTimePickerActivity*>(activityManager.simulatorCurrentActivity());
        if (!picker || !ScreenCalibrationSmokeTest::timePickerHourIsTwelve(*picker))
          fail("Calibration time picker 0 did not select 12 AM");
        tapTimePicker(-2);
        break;
      }
      case 24:
        if (!activityManager.isCurrentActivityNamed("FileBrowser") || calibrationPickerResult != 3)
          fail("Calibration time picker OK did not return 12:03 AM");
        if (++calibrationPickerPass < 2) {
          calibrationPhase = 20;
          openTimePicker();
          break;
        }
        LOG_INF("SMOKE", "Simulator smoke test passed: calibration and max32 Classic/Minimal time picker touch");
        std::_Exit(0);
    }
  }

  void tickReceiveFolder() {
    if (scriptIndex < inputScript.size()) {
      runReaderInputScript();
      return;
    }
    inputScript.clear();
    scriptIndex = 0;
    static constexpr const char* paths[] = {"/", "/receive", "/receive/empty"};
    switch (receiveFolderPhase++) {
      case 0: {
        Storage.mkdir("/receive");
        Storage.mkdir("/receive/empty");
        {
          RenderLock lock;
          setSmokeTheme(receiveFolderPass < 8 ? smoke_theme::CLASSIC : smoke_theme::LYRA);
          SETTINGS.uiScale =
              receiveFolderPass % 2 ? CrossPointSettings::UI_SCALE_LARGE : CrossPointSettings::UI_SCALE_SMALL;
          renderer.setOrientation(static_cast<GfxRenderer::Orientation>((receiveFolderPass / 2) % 4));
          renderer.setViewableInsets(ScreenInsets{{{32, 32, 32, 32}}});
          UITheme::getInstance().reload();
        }
        receiveFolderReturned = false;
        receiveFolderResult.clear();
        const char* path = receiveFolderPass == 18   ? "/receive"
                           : receiveFolderPass == 19 ? "/receive/empty"
                           : receiveFolderPass >= 16 ? "/"
                                                     : paths[receiveFolderPass % 3];
        activityManager.simulatorCurrentActivity()->startActivityForResult(
            std::make_unique<FileBrowserActivity>(renderer, mappedInputManager, path,
                                                  FileBrowserActivity::Mode::PickDirectory),
            [this](const ActivityResult& result) {
              receiveFolderReturned = true;
              receiveFolderCancelled = result.isCancelled;
              if (const auto* selected = std::get_if<FilePathResult>(&result.data))
                receiveFolderResult = selected->path;
            });
        queueStep("Receive folder picker opened", SmokeStep::Start, 4);
        break;
      }
      case 1: {
        auto* picker = dynamic_cast<FileBrowserActivity*>(activityManager.simulatorCurrentActivity());
        if (!picker) fail("Receive folder picker missing");
        if ((receiveFolderPass == 18 && picker->simulatorFolderPath() == "/receive") ||
            (receiveFolderPass == 19 && picker->simulatorFolderPath() == "/receive/empty")) {
          addTap(receiveFolderPass == 18 ? MappedInputManager::Button::Confirm : MappedInputManager::Button::Back);
          inputScript.push_back(render("Receive folder navigation", 4));
          receiveFolderPhase = 1;
          break;
        }
        {
          RenderLock lock;
          captureStatusBarScreen(("receive-folder-" + std::to_string(receiveFolderPass)).c_str());
        }
        if (receiveFolderPass == 16) {
          addTap(MappedInputManager::Button::Back);
        } else if (receiveFolderPass == 17 || !mappedInputManager.hasTouchHardware()) {
          addTap(MappedInputManager::Button::Right);
        } else {
          const auto button = picker->simulatorDirectorySelectRect();
          const auto safe = picker->simulatorSafeRect();
          if (button.width <= 0 || button.height < 44 || button.x < safe.x || button.y < safe.y ||
              button.right() > safe.right() || button.bottom() > safe.bottom())
            fail("Receive folder Select button missing or outside safe bounds");
          const int x = button.x + button.width / 2;
          const int y = button.y + button.height / 2;
          inputScript = {touchDown(x, y), touchRelease(x, y)};
        }
        inputScript.push_back(render("Receive folder picker returned", 4));
        break;
      }
      case 2:
        if (!receiveFolderReturned || receiveFolderCancelled != (receiveFolderPass == 16))
          fail("Receive folder selection/cancellation did not return to caller");
        if (receiveFolderPass != 16 &&
            receiveFolderResult != (receiveFolderPass == 18   ? "/receive/empty"
                                    : receiveFolderPass == 19 ? "/receive"
                                    : receiveFolderPass >= 16 ? "/"
                                                              : paths[receiveFolderPass % 3]))
          fail("Receive folder picker returned wrong directory");
        if (++receiveFolderPass < 20) {
          receiveFolderPhase = 0;
          queueStep("Next receive folder layout", SmokeStep::Start, 2);
        } else {
          LOG_INF("SMOKE",
                  "Simulator smoke test passed: receive folder touch selection, empty/root folders, "
                  "navigation, cancellation and physical selection across themes/scales/rotations");
          std::_Exit(0);
        }
        break;
    }
  }

  // File browser multi-select: a folder of books and a loose file move together into
  // another folder (each book keeps its cache, so its reading position), a hidden file
  // stays out of the batch, then Delete asks first and removes only after OK.
  unsigned fileSelectionPhase = 0;
  unsigned fileSelectionRowStep = 0;

  static bool writeSmokeFile(const char* path, const char* text) {
    FsFile file;
    if (!Storage.openFileForWrite("SMOKE", path, file)) return false;
    const size_t length = strlen(text);
    const bool written = file.write(reinterpret_cast<const uint8_t*>(text), length) == length;
    return file.close() && written;
  }

  static bool copySmokeFile(const char* from, const char* to) {
    FsFile in;
    FsFile out;
    if (!Storage.openFileForRead("SMOKE", from, in)) return false;
    if (!Storage.openFileForWrite("SMOKE", to, out)) {
      in.close();
      return false;
    }
    uint8_t buffer[512];
    bool ok = true;
    for (int got = in.read(buffer, sizeof(buffer)); got > 0; got = in.read(buffer, sizeof(buffer))) {
      ok = ok && out.write(buffer, static_cast<size_t>(got)) == static_cast<size_t>(got);
    }
    in.close();
    return out.close() && ok;
  }

  FileBrowserActivity* fileSelectionBrowser(const char* why) {
    auto* browser = dynamic_cast<FileBrowserActivity*>(activityManager.simulatorCurrentActivity());
    if (!browser) fail("File selection: browser missing (%s)", why);
    return browser;
  }

  void tapRect(const freeink::ui::Rect& rect, const char* what) {
    if (rect.width <= 0 || rect.height <= 0) fail("File selection: %s not laid out", what);
    const int x = rect.x + rect.width / 2;
    const int y = rect.y + rect.height / 2;
    inputScript.push_back(touchDown(x, y));
    inputScript.push_back(touchRelease(x, y));
  }

  void tickFileSelection() {
    if (scriptIndex < inputScript.size()) {
      runReaderInputScript();
      return;
    }
    inputScript.clear();
    scriptIndex = 0;
    static constexpr const char* OLD_BOOK = "/select-src/Series/v1.epub";
    static constexpr const char* NEW_BOOK = "/select-dst/Series/v1.epub";
    switch (fileSelectionPhase++) {
      case 0: {
        if (!mappedInputManager.hasTouchHardware()) fail("File selection smoke needs a touch simulator");
        const char* book = std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK");
        if (!book || !Storage.exists(book)) fail("File selection: smoke book missing");
        Storage.mkdir("/select-src/Series");
        // A Series folder already at the destination: the move merges into it, as when the
        // same move runs again after a cut. (The card's mkdir refuses an existing folder; the
        // simulator's accepts it, so FileBatchOpsTest's SdFat-like fake guards that part.)
        Storage.mkdir("/select-dst/Series");
        if (!copySmokeFile(book, OLD_BOOK) || !writeSmokeFile("/select-src/notes.txt", "notes") ||
            !writeSmokeFile("/select-dst/Series/v0.txt", "volume 0") ||
            !writeSmokeFile("/select-src/.hidden.txt", "hidden"))
          fail("File selection: fixture not written");
        // Stand-in for a reading position: a file in the book's path-keyed cache.
        const std::string oldCache = Epub::cachePathForFilePath(OLD_BOOK, ORBITINK_DATA_DIR);
        Storage.mkdir(oldCache.c_str());
        if (!writeSmokeFile((oldCache + "/smoke-progress.bin").c_str(), "page 42"))
          fail("File selection: cache marker not written");
        RECENT_BOOKS.addOrUpdateBook(OLD_BOOK, "Series 1", "Author", "");
        SETTINGS.showHiddenFiles = 1;
        activityManager.replaceActivity(
            std::make_unique<FileBrowserActivity>(renderer, mappedInputManager, "/select-src"));
        queueStep("File selection fixture", SmokeStep::Start, 4);
        break;
      }
      case 1: {
        auto* browser = fileSelectionBrowser("fixture");
        if (browser->simulatorSelecting()) fail("File selection: started in selection mode");
        tapRect(browser->simulatorSelectIconRect(), "header Select icon");
        inputScript.push_back(render("File selection mode", 4));
        break;
      }
      case 2: {
        auto* browser = fileSelectionBrowser("select icon");
        // A finger ticks rows one by one before All is tried: three rows (.hidden.txt,
        // Series/ and notes.txt), tapped once to tick, then once more to untick.
        const auto tapEveryRow = [this, browser](const char* what) {
          for (int row = 0; row < 3; ++row) {
            int x = 0, y = 0;
            if (!browser->simulatorRowCenter(row, x, y)) fail("File selection: row %d not laid out (%s)", row, what);
            inputScript.push_back(touchDown(x, y));
            inputScript.push_back(touchRelease(x, y));
            inputScript.push_back(render(what, 4));
          }
        };
        switch (fileSelectionRowStep++) {
          case 0:
            if (!browser->simulatorSelecting() || browser->simulatorSelectedCount() != 0)
              fail("File selection: header icon did not start an empty selection");
            tapEveryRow("File selection row ticked");
            fileSelectionPhase = 2;
            break;
          case 1:
            // The hidden file is listed but refuses the tick.
            if (!browser->simulatorSelecting() || browser->simulatorSelectedCount() != 2)
              fail("File selection: tapping the rows selected %u items, expected 2",
                   static_cast<unsigned>(browser->simulatorSelectedCount()));
            tapEveryRow("File selection row unticked");
            fileSelectionPhase = 2;
            break;
          default:
            if (!browser->simulatorSelecting() || browser->simulatorSelectedCount() != 0)
              fail("File selection: tapping the rows again left %u items selected",
                   static_cast<unsigned>(browser->simulatorSelectedCount()));
            tapRect(browser->simulatorBatchRect(0), "All button");
            inputScript.push_back(render("File selection all", 4));
            break;
        }
        break;
      }
      case 3: {
        auto* browser = fileSelectionBrowser("all");
        // Series/ and notes.txt; the hidden file is listed but never selectable.
        if (browser->simulatorSelectedCount() != 2)
          fail("File selection: All selected %u items, expected 2",
               static_cast<unsigned>(browser->simulatorSelectedCount()));
        tapRect(browser->simulatorBatchRect(1), "Move button");
        inputScript.push_back(render("File selection destination picker", 4));
        break;
      }
      case 4: {
        auto* picker = fileSelectionBrowser("picker");
        if (picker->simulatorSelecting()) fail("File selection: Move did not open the destination picker");
        picker->simulatorOpenFolder("/select-dst");
        queueStep("File selection picker at destination", SmokeStep::Start, 4);
        break;
      }
      case 5: {
        auto* picker = fileSelectionBrowser("picker destination");
        if (picker->simulatorFolderPath() != "/select-dst") fail("File selection: picker not at destination");
        tapRect(picker->simulatorDirectorySelectRect(), "Move here button");
        inputScript.push_back(render("File selection moved", 6));
        break;
      }
      case 6: {
        auto* browser = fileSelectionBrowser("after move");
        if (browser->simulatorSelecting()) fail("File selection: still selecting after the move");
        if (!Storage.exists(NEW_BOOK) || !Storage.exists("/select-dst/Series/v0.txt") ||
            Storage.exists("/select-src/Series") || !Storage.exists("/select-dst/notes.txt") ||
            Storage.exists("/select-src/notes.txt"))
          fail("File selection: items not moved");
        if (!Storage.exists("/select-src/.hidden.txt") || Storage.exists("/select-dst/.hidden.txt"))
          fail("File selection: the hidden file was touched");
        const std::string newCache = Epub::cachePathForFilePath(NEW_BOOK, ORBITINK_DATA_DIR);
        if (!Storage.exists((newCache + "/smoke-progress.bin").c_str()))
          fail("File selection: the book's reading data stayed at its old path");
        bool recentMoved = false;
        for (const auto& recent : RECENT_BOOKS.getBooks()) {
          if (recent.path == OLD_BOOK) fail("File selection: recents still name the old path");
          recentMoved = recentMoved || recent.path == NEW_BOOK;
        }
        if (!recentMoved) fail("File selection: recents lost the moved book");
        browser->simulatorOpenFolder("/select-dst");
        queueStep("File selection at destination", SmokeStep::Start, 4);
        break;
      }
      case 7: {
        auto* browser = fileSelectionBrowser("destination");
        tapRect(browser->simulatorSelectIconRect(), "header Select icon");
        inputScript.push_back(render("File selection mode at destination", 4));
        break;
      }
      case 8: {
        auto* browser = fileSelectionBrowser("destination select");
        tapRect(browser->simulatorBatchRect(0), "All button");
        inputScript.push_back(render("File selection all at destination", 4));
        break;
      }
      case 9: {
        auto* browser = fileSelectionBrowser("destination all");
        if (browser->simulatorSelectedCount() != 2) fail("File selection: All did not select both moved items");
        tapRect(browser->simulatorBatchRect(2), "Delete button");
        inputScript.push_back(render("File selection delete confirmation", 4));
        inputScript.push_back(assertActivity("Confirmation"));
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("File selection delete cancelled", 4));
        break;
      }
      case 10: {
        auto* browser = fileSelectionBrowser("cancel");
        if (!Storage.exists(NEW_BOOK) || !Storage.exists("/select-dst/notes.txt"))
          fail("File selection: cancelling the confirmation deleted something");
        if (!browser->simulatorSelecting() || browser->simulatorSelectedCount() != 2)
          fail("File selection: cancelling the confirmation lost the selection");
        tapRect(browser->simulatorBatchRect(2), "Delete button");
        inputScript.push_back(render("File selection delete asked again", 4));
        inputScript.push_back(assertActivity("Confirmation"));
        // Cancel holds the focus, which the first key only shows; the destructive choice takes a
        // deliberate move first.
        addTap(MappedInputManager::Button::Up);
        addTap(MappedInputManager::Button::Up);
        inputScript.push_back(render("File selection delete focus on Confirm", 4));
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("File selection deleted", 6));
        break;
      }
      case 11: {
        auto* browser = fileSelectionBrowser("deleted");
        if (Storage.exists("/select-dst/Series") || Storage.exists("/select-dst/notes.txt"))
          fail("File selection: Delete left items behind");
        if (browser->simulatorSelecting()) fail("File selection: still selecting after Delete");
        if (!Storage.exists("/select-src/.hidden.txt")) fail("File selection: the hidden file was deleted");
        browser->simulatorOpenFolder(ORBITINK_DATA_DIR);
        queueStep("File selection protected folder", SmokeStep::Start, 4);
        break;
      }
      case 12: {
        // Nothing in a hidden or system folder can join a batch: no Select icon there.
        auto* browser = fileSelectionBrowser("protected folder");
        if (browser->simulatorFolderPath() != ORBITINK_DATA_DIR) fail("File selection: protected folder not opened");
        if (browser->simulatorSelectIconRect().width > 0)
          fail("File selection: the Select icon is offered in %s", ORBITINK_DATA_DIR);
        SETTINGS.showHiddenFiles = 0;
        LOG_INF("SMOKE",
                "Simulator smoke test passed: file selection (header Select, rows ticked and unticked by touch, All, "
                "Move into a picked folder with "
                "the book's reading data, hidden file untouched, Delete cancelled then confirmed, no Select icon in "
                "the data folder)");
        std::_Exit(0);
      }
    }
  }

  // What's New: shown once over Home, Close marks it seen and saves, Settings reopens it without touching that state.
  void tickReleaseNotes() {
    if (scriptIndex < inputScript.size()) {
      runReaderInputScript();
      return;
    }
    inputScript.clear();
    scriptIndex = 0;
    switch (releaseNotesPhase) {
      case 0: {
        // A fresh state file has revision 0, so Home hands over to What's New on its own.
        if (!activityManager.isCurrentActivityNamed("ReleaseNotes")) {
          if (++releaseNotesWait > 600) fail("What's New was not shown over Home on a fresh state");
          return;
        }
        auto* notes = dynamic_cast<ReleaseNotesActivity*>(activityManager.simulatorCurrentActivity());
        if (!notes) fail("What's New activity type mismatch");
        if (APP_STATE.releaseNotesSeen != 0) fail("What's New was marked seen before it was dismissed");
        if (std::strcmp(I18N.getCode(), "EN")) fail("Release notes smoke expects the English UI");
        if (!I18N.hasTranslation(StrId::STR_WHATS_NEW) || releaseNotesNeedLanguageUpdate())
          fail("English What's New must have every note translated");
        if (notes->simulatorPageCount() < 1) fail("What's New has no pages");
        if (notes->simulatorPageCount() > 1) {
          addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
          addTap(mappedInputManager.menuButton(MappedInputManager::Button::Up));
        }
        inputScript.push_back(render("What's New over Home", 4));
        releaseNotesPhase = 1;
        break;
      }
      case 1:
        captureStatusBarScreen("release-notes-first-run");
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("What's New closed", 6));
        releaseNotesPhase = 2;
        releaseNotesWait = 0;
        break;
      case 2: {
        if (activityManager.isCurrentActivityNamed("ReleaseNotes")) fail("What's New did not close");
        if (APP_STATE.releaseNotesSeen != RELEASE_NOTES_REVISION) fail("Close did not mark What's New seen");
        const String saved = Storage.readFile(CrossPointState::getFilePath());
        JsonDocument doc;
        if (deserializeJson(doc, saved) || doc["releaseNotesSeen"].as<int>() != RELEASE_NOTES_REVISION)
          fail("Close did not save releaseNotesSeen");
        if (++releaseNotesWait < 60) return;  // Stay on Home long enough for a repeat push to show up.
        if (!activityManager.isCurrentActivityNamed("Home")) fail("Expected Home after closing What's New");
        // Reopen from Settings with an unseen revision: it must not touch the stored value.
        APP_STATE.releaseNotesSeen = 0;
        activityManager.goToSettings();
        queueStep("Settings for Release Notes", SmokeStep::Start, 4);
        releaseNotesPhase = 3;
        break;
      }
      case 3: {
        const auto settings = buildSystemSettingsParentList(getSettingsList());
        if (settings.size() < 2 || settings[settings.size() - 2].action != SettingAction::ReleaseNotes ||
            settings.back().action != SettingAction::About)
          fail("Release Notes row is not directly above About");
        // On the Updates screen, a tap on the release notes row opens them.
        auto* settingsScreen = dynamic_cast<SettingsActivity*>(activityManager.simulatorCurrentActivity());
        if (!settingsScreen) fail("Settings missing before Release Notes");
        settingsScreen->simulatorOpenUpdates();
        if (!settingsScreen->simulatorUpdatesShown()) fail("The Update row did not open the Updates screen");
        const int x = renderer.getScreenWidth() / 2;
        int y = 0;
        while (y < renderer.getScreenHeight() && UpdatesR3::hitTest(renderer, x, y) != UpdatesR3::Hit::Notes) y++;
        if (y == renderer.getScreenHeight()) fail("The Updates screen has no release notes row");
        y += 20;  // inside the row, clear of its edge
        inputScript.push_back(render("Updates opened from Settings", 4));
        inputScript.push_back(touchDown(x, y));
        inputScript.push_back(touchRelease(x, y));
        inputScript.push_back(render("Release Notes opened from the Updates screen", 4));
        inputScript.push_back(assertActivity("ReleaseNotes"));
        releaseNotesPhase = 4;
        break;
      }
      case 4:
        if (APP_STATE.releaseNotesSeen != 0) fail("Opening Release Notes from Settings changed the seen revision");
        captureStatusBarScreen("release-notes-from-settings");
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("Release Notes closed to Settings", 4));
        inputScript.push_back(assertActivity("Settings"));
        releaseNotesPhase = 5;
        break;
      case 5:
        if (const auto* settingsScreen = dynamic_cast<SettingsActivity*>(activityManager.simulatorCurrentActivity());
            !settingsScreen || !settingsScreen->simulatorUpdatesShown())
          fail("Release Notes did not close to the Updates screen");
        if (APP_STATE.releaseNotesSeen != 0) fail("Leaving Release Notes from Settings changed the seen revision");
        activityManager.goHome();
        queueStep("Home before What's New OK", SmokeStep::Start, 4);
        releaseNotesPhase = 6;
        break;
      case 6:
        // FirstRun OK closes the notes and marks them seen.
        if (!activityManager.isCurrentActivityNamed("Home")) fail("Expected Home before What's New OK");
        saveReleaseNotesState(0);
        openFirstRunReleaseNotes("What's New for OK");
        releaseNotesPhase = 7;
        break;
      case 7:
        if (currentReleaseNotes().simulatorActionCount() != 1) fail("What's New must show only OK");
        addTap(MappedInputManager::Button::Confirm);
        // English and French are built in: the main action is OK, which closes the notes.
        inputScript.push_back(render("What's New OK", 6));
        inputScript.push_back(assertActivity("Home"));
        releaseNotesPhase = 30;
        break;
      case 30:
        if (APP_STATE.releaseNotesSeen != RELEASE_NOTES_REVISION ||
            savedStateValue("releaseNotesSeen") != RELEASE_NOTES_REVISION)
          fail("What's New OK did not save releaseNotesSeen");
        queueStep("Home after What's New OK", SmokeStep::Start, 4);
        releaseNotesPhase = 13;
        break;
      case 13:
        // Touch: only a completed tap on OK dismisses; a swipe that starts on the button pages.
        if (!activityManager.isCurrentActivityNamed("Home")) fail("Expected Home before What's New touch checks");
        saveReleaseNotesState(0);
        {
          RenderLock lock;
          const GfxRenderer::Orientation orientations[] = {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise,
                                                           GfxRenderer::LandscapeCounterClockwise,
                                                           GfxRenderer::PortraitInverted};
          renderer.setOrientation(orientations[releaseNotesPass % 4]);
        }
        openFirstRunReleaseNotes("What's New for touch");
        releaseNotesPhase = 14;
        break;
      case 14: {
        const auto& notes = currentReleaseNotes();
        char captureName[48];
        std::snprintf(captureName, sizeof(captureName), "release-notes-touch-orientation-%d", releaseNotesPass);
        captureStatusBarScreen(captureName);
        const Rect later = notes.simulatorActionRect(kReleaseNotesDismissAction);
        if (later.width <= 0 || later.height <= 0) fail("What's New has no OK button");
        const int x = later.x + later.width / 2;
        const int y = later.y + later.height / 2;
        // First check a fresh-screen tap in each orientation, then a swipe followed by a tap.
        if (releaseNotesPass < 4) {
          releaseNotesPhase = 15;
          break;
        }
        inputScript = {touchDown(x, y),
                       touchMove(x, y - 120),
                       touchMove(x, y - 240),
                       touchRelease(x, y - 240),
                       render("What's New swipe from OK", 4),
                       assertActivity("ReleaseNotes")};
        releaseNotesPhase = 15;
        break;
      }
      case 15: {
        const auto& notes = currentReleaseNotes();
        // Notes that fit on one page stay there: the swipe must still not dismiss them.
        const int expectedPage = releaseNotesPass < 4 ? 0 : std::min(1, notes.simulatorPageCount() - 1);
        if (notes.simulatorPage() != expectedPage)
          fail("OK touch check expected page %d, got %d", expectedPage, notes.simulatorPage());
        if (APP_STATE.releaseNotesSeen != 0) fail("Swipe from OK marked What's New seen");
        const Rect later = notes.simulatorActionRect(kReleaseNotesDismissAction);
        const int x = later.x + later.width / 2;
        const int y = later.y + later.height / 2;
        inputScript = {touchDown(x, y), touchRelease(x, y), render("What's New OK tapped", 6), assertActivity("Home")};
        releaseNotesPhase = 16;
        break;
      }
      case 16:
        if (APP_STATE.releaseNotesSeen != RELEASE_NOTES_REVISION ||
            savedStateValue("releaseNotesSeen") != RELEASE_NOTES_REVISION)
          fail("OK tap did not save releaseNotesSeen");
        if (++releaseNotesPass < 8) {
          releaseNotesPhase = 13;
          break;
        }
        releaseNotesPass = 0;
        {
          RenderLock lock;
          renderer.setOrientation(GfxRenderer::Portrait);
        }
        releaseNotesPhase = 17;
        break;
      case 17:
        // Landscape: rotating an open What's New rebuilds its pages, and every page stays clear of the hints.
        if (!activityManager.isCurrentActivityNamed("Home")) fail("Expected Home before What's New landscape checks");
        saveReleaseNotesState(0);
        openFirstRunReleaseNotes("What's New for landscape");
        releaseNotesPhase = 18;
        break;
      case 18: {
        auto& notes = currentReleaseNotes();
        if (renderer.getOrientation() != GfxRenderer::Orientation::Portrait) fail("Landscape check expects portrait");
        releaseNotesPortraitPages = notes.simulatorPageCount();
        releaseNotesPortraitWidth = notes.simulatorLayoutWidth();
        rotateReleaseNotes(notes, releaseNotesPass == 0 ? GfxRenderer::Orientation::LandscapeClockwise
                                                        : GfxRenderer::Orientation::LandscapeCounterClockwise);
        releaseNotesPhase = 19;
        break;
      }
      case 19:
        checkReleaseNotesLandscapePage(true);
        releaseNotesPhase = 20;
        break;
      case 20: {
        auto& notes = currentReleaseNotes();
        if (notes.simulatorPage() + 1 < notes.simulatorPageCount()) {
          addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
          inputScript.push_back(render("What's New landscape next page", 3));
          releaseNotesPhase = 21;
          break;
        }
        if (++releaseNotesPass < 2) {
          rotateReleaseNotes(notes, GfxRenderer::Orientation::LandscapeCounterClockwise);
          releaseNotesPhase = 19;
          break;
        }
        rotateReleaseNotes(notes, GfxRenderer::Orientation::Portrait);
        releaseNotesPhase = 22;
        break;
      }
      case 21:
        checkReleaseNotesLandscapePage(false);
        releaseNotesPhase = 20;
        break;
      case 22: {
        const auto& notes = currentReleaseNotes();
        if (notes.simulatorLayoutWidth() != releaseNotesPortraitWidth ||
            notes.simulatorPageCount() != releaseNotesPortraitPages)
          fail("Rotating back to portrait did not restore the portrait pages");
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("What's New closed after rotation", 4));
        inputScript.push_back(assertActivity("Home"));
        releaseNotesPhase = 23;
        break;
      }
      case 23:
        LOG_INF("SMOKE",
                "Simulator smoke test passed: release notes shown once over Home, Close saves seen, Release Notes from "
                "Settings "
                "opens notes without changing seen, OK closes and saves seen"
                ", OK tap dismisses but a swipe from the button pages"
                ", landscape rebuilds pages clear of the button hints");
        std::_Exit(0);
    }
  }

  static void saveReleaseNotesState(const uint16_t seen) {
    APP_STATE.releaseNotesSeen = seen;
    if (!APP_STATE.saveToFile()) fail("Cannot save release notes state");
  }

  static int savedStateValue(const char* key) {
    const String saved = Storage.readFile(CrossPointState::getFilePath());
    JsonDocument doc;
    if (deserializeJson(doc, saved)) fail("Cannot parse saved state");
    return doc[key] | -1;
  }

  static ReleaseNotesActivity& currentReleaseNotes() {
    auto* notes = dynamic_cast<ReleaseNotesActivity*>(activityManager.simulatorCurrentActivity());
    if (!notes) fail("Expected What's New to be the current activity");
    return *notes;
  }

  void openFirstRunReleaseNotes(const char* label) {
    activityManager.pushActivity(
        std::make_unique<ReleaseNotesActivity>(renderer, mappedInputManager, ReleaseNotesActivity::Mode::FirstRun));
    inputScript.push_back(render(label, 4));
    inputScript.push_back(assertActivity("ReleaseNotes"));
  }

  void rotateReleaseNotes(ReleaseNotesActivity& notes, const GfxRenderer::Orientation orientation) {
    {
      RenderLock lock;
      renderer.setOrientation(orientation);
      notes.simulatorSetPage(0);
    }
    inputScript.push_back(render("What's New rotated", 4));
  }

  // Pages must be rebuilt for the rotated screen, the text and header stay inside the area the hints leave free,
  // and the hint strip itself looks the same on every page, so no page draws text under it.
  void checkReleaseNotesLandscapePage(const bool firstPage) {
    const auto& notes = currentReleaseNotes();
    {
      RenderLock lock;
      char name[64];
      std::snprintf(name, sizeof(name), "release-notes-landscape-%s-page-%d", releaseNotesPass == 0 ? "cw" : "ccw",
                    notes.simulatorPage() + 1);
      captureStatusBarScreen(name);
    }
    const int width = renderer.getScreenWidth();
    const int height = renderer.getScreenHeight();
    if (width <= height) fail("What's New landscape check is not in landscape");
    if (notes.simulatorLayoutWidth() != width || notes.simulatorLayoutHeight() != height)
      fail("What's New pages were not rebuilt after rotation");
    if (firstPage && notes.simulatorPage() != 0) fail("What's New landscape check did not start on page 1");
    const bool touch = mappedInputManager.hasTouch();
    const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, !touch, false);
    const Rect body = notes.simulatorBodyRect();
    const Rect header = notes.simulatorHeaderRect();
    for (const Rect& r : {body, header}) {
      if (r.x < safe.x || r.x + r.width > safe.x + safe.width || r.y < safe.y || r.y + r.height > safe.y + safe.height)
        fail("What's New content escaped the hint-safe area (%d,%d %dx%d vs %d,%d %dx%d)", r.x, r.y, r.width, r.height,
             safe.x, safe.y, safe.width, safe.height);
    }
    // Touch devices and, since the Install Languages button, button devices both draw an on-screen action.
    const Rect action = notes.simulatorActionRect(0);
    if (action.width <= 0 || action.x < safe.x || action.x + action.width > safe.x + safe.width ||
        action.y + action.height > safe.y + safe.height)
      fail("What's New action button escaped the hint-safe area in landscape");
    if (body.y + body.height > action.y) fail("What's New text overlaps the action button in landscape");

    std::vector<uint8_t> strip;
    {
      RenderLock lock;
      for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
          const bool inSafe = x >= safe.x && x < safe.x + safe.width && y >= safe.y && y < safe.y + safe.height;
          if (!inSafe) strip.push_back(renderer.isPixelBlack(x, y) ? 1 : 0);
        }
      }
    }
    if (!touch && std::find(strip.begin(), strip.end(), 1) == strip.end())
      fail("What's New landscape drew no button hints");
    if (firstPage) {
      releaseNotesHintStrip = std::move(strip);
    } else if (strip != releaseNotesHintStrip) {
      fail("What's New page %d drew under the side button hints", notes.simulatorPage() + 1);
    }
    LOG_INF("SMOKE", "What's New landscape %s page %d/%d (portrait had %d pages)", releaseNotesPass == 0 ? "cw" : "ccw",
            notes.simulatorPage() + 1, notes.simulatorPageCount(), releaseNotesPortraitPages);
  }

  void tickAbout() {
    if (scriptIndex < inputScript.size()) {
      runReaderInputScript();
      return;
    }
    inputScript.clear();
    scriptIndex = 0;
    switch (aboutPhase++) {
      case 0: {
        // Repeat the actual Settings entry/return route at both scales and rotations.
        {
          RenderLock lock;
          SETTINGS.uiScale = aboutPass % 2 ? CrossPointSettings::UI_SCALE_LARGE : CrossPointSettings::UI_SCALE_SMALL;
          setSmokeTheme(aboutPass < 2 ? smoke_theme::LYRA : smoke_theme::CLASSIC);
          static constexpr GfxRenderer::Orientation orientations[] = {
              GfxRenderer::Orientation::Portrait, GfxRenderer::Orientation::LandscapeClockwise,
              GfxRenderer::Orientation::PortraitInverted, GfxRenderer::Orientation::LandscapeCounterClockwise};
          renderer.setOrientation(orientations[aboutPass / 2]);
          UITheme::getInstance().reload();
        }
        activityManager.replaceActivity(std::make_unique<SettingsActivity>(renderer, mappedInputManager));
        queueStep("About Settings entry", SmokeStep::Start, 4);
        break;
      }
      case 1: {
        const auto settings = buildSystemSettingsParentList(getSettingsList());
        if (settings.back().action != SettingAction::About) fail("About missing from System");
        for (int i = 0; i < 3; ++i) addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("About System tab", 3));
        for (size_t i = 0; i < settings.size(); ++i)
          addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        inputScript.push_back(assertSettingsNavigation(3, static_cast<int>(settings.size())));
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("About opened from Settings", 4));
        inputScript.push_back(assertActivity("About"));
        break;
      }
      case 2: {
        auto* about = dynamic_cast<AboutActivity*>(activityManager.simulatorCurrentActivity());
        if (!about || about->simulatorTopIndex() != 0) fail("About initial viewport mismatch");
        if (aboutPass % 2 && !about->simulatorFirstHeading()) {
          RenderLock lock;
          about->simulatorSetFirstHeading(
              "Geräteprofil mit ausführlicher Hardwarebeschreibung und Diagnoseinformationen");
          aboutPhase = 2;
          inputScript.push_back(render("About long localized heading", 3));
          break;
        }
        const auto action = about->simulatorExportButtonRect();
        const auto header = TouchHeaderBackButton::headerRect(renderer, mappedInputManager);
        if (action.width <= 0 || action.height < 56 || action.x < UITheme::getInstance().getMetrics().listSidePadding ||
            action.y < header.y + header.height ||
            action.x + action.width > renderer.getScreenWidth() - UITheme::getInstance().getMetrics().listSidePadding ||
            action.y + action.height >= renderer.getScreenHeight())
          fail("About full-width export action escaped content bounds");
        {
          RenderLock lock;
          if (!renderer.isPixelBlack(action.x, action.y + action.height / 2) ||
              !renderer.isPixelBlack(action.x + action.width / 2, action.y))
            fail("About export action has no visible outline");
        }
        const auto& snapshot = about->simulatorSnapshot();
        if (!snapshot.simulated || !snapshot.device || snapshot.width != display.getDisplayWidth() ||
            snapshot.height != display.getDisplayHeight() || snapshot.chip || snapshot.sdk || snapshot.internalFree)
          fail("About simulator presented real hardware data");
        if ((snapshot.touch == HalDeviceInfo::Presence::Simulated) != gpio.hasTouch())
          fail("About touch profile mismatch");
        aboutSnapshotUptime = snapshot.uptimeSeconds;
        {
          RenderLock lock;
          captureStatusBarScreen(("about-first-" + std::to_string(aboutPass)).c_str());
        }
        const int nextPage =
            std::min(about->simulatorVisibleRows(), about->simulatorRowCount() - about->simulatorVisibleRows());
        // Even a slow release must page once, with no auto-repeat before release.
        for (const auto button : {MappedInputManager::Button::Down, MappedInputManager::Button::Up}) {
          const bool down = button == MappedInputManager::Button::Down;
          inputScript.push_back(press(button));
          inputScript.push_back({ScriptActionType::WaitForNavigationHold, button, nullptr, 0, 0, 0});
          inputScript.push_back({ScriptActionType::AssertAboutTopIndex, button, nullptr, 0, down ? 0 : nextPage, 0});
          inputScript.push_back(release(button));
          inputScript.push_back(render("About single page after held-button release", 3));
          inputScript.push_back({ScriptActionType::AssertAboutTopIndex, button, nullptr, 0, down ? nextPage : 0, 0});
        }
        addTap(MappedInputManager::Button::Down);
        inputScript.push_back(render("About next page", 3));
        break;
      }
      case 3: {
        const auto* about = dynamic_cast<AboutActivity*>(activityManager.simulatorCurrentActivity());
        if (!about ||
            about->simulatorTopIndex() !=
                std::min(about->simulatorVisibleRows(), about->simulatorRowCount() - about->simulatorVisibleRows()))
          fail("About Down skipped or repeated a page");
        // Repeated paging must reach the last diagnostic and clamp at the end.
        for (int i = 0; i < 30; ++i) addTap(MappedInputManager::Button::Right);
        inputScript.push_back(render("About last page", 3));
        inputScript.push_back(assertActivity("About"));
        break;
      }
      case 4: {
        const auto* about = static_cast<AboutActivity*>(activityManager.simulatorCurrentActivity());
        if (about->simulatorTopIndex() + about->simulatorVisibleRows() != about->simulatorRowCount() ||
            about->simulatorSnapshot().uptimeSeconds != aboutSnapshotUptime)
          fail("About last page or stable snapshot mismatch");
        {
          RenderLock lock;
          captureStatusBarScreen(("about-last-" + std::to_string(aboutPass)).c_str());
        }
        const int x = renderer.getScreenWidth() / 2;
        const int y = renderer.getScreenHeight() / 2;
        inputScript = {touchDown(x, y), touchMove(x, y + 120), touchRelease(x, y + 120),
                       render("About swipe previous", 3)};
        break;
      }
      case 5: {
        const auto* about = static_cast<AboutActivity*>(activityManager.simulatorCurrentActivity());
        if (about->simulatorTopIndex() != std::max(0, about->simulatorRowCount() - about->simulatorVisibleRows() * 2))
          fail("About Up skipped or repeated a page");
        // The edge of the full-width outline belongs to the action too.
        const auto hit = about->simulatorExportButtonRect();
        // Wait for the activity's own repaint; a forced render masks broken feedback.
        inputScript = {touchDown(hit.x + 1, hit.y + hit.height / 2), render(nullptr, 6)};
        break;
      }
      case 6: {
        const auto* about = static_cast<AboutActivity*>(activityManager.simulatorCurrentActivity());
        if (!about->simulatorExportPressed() || about->simulatorScopePopupActive())
          fail("About export press feedback or release timing mismatch");
        {
          RenderLock lock;
          const auto hit = about->simulatorExportButtonRect();
          // Probe inside the straight left edge, past the outline: the OrbitInk button's
          // rounded corner (r3 radius, 2 px frame) covers (3, 3) at the Metalio's scale.
          if (!renderer.isPixelBlack(hit.x + OrbitInkTokens::kFrame + 2, hit.y + hit.height / 2))
            fail("About export press did not invert the action");
          captureStatusBarScreen(("about-pressed-" + std::to_string(aboutPass)).c_str());
        }
        const auto hit = about->simulatorExportButtonRect();
        inputScript = {touchRelease(hit.x + 1, hit.y + hit.height / 2), render("About export edge release", 3)};
        break;
      }
      case 7: {
        const auto* about = static_cast<AboutActivity*>(activityManager.simulatorCurrentActivity());
        if (!about->simulatorScopePopupActive()) fail("About export full-width hitbox missed its edge");
        {
          RenderLock lock;
          captureStatusBarScreen(("about-scope-" + std::to_string(aboutPass)).c_str());
        }
        // Cancel is still selected by default on scope entry.
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("About default scope cancellation", 3));
        break;
      }
      case 8: {
        const auto* about = static_cast<AboutActivity*>(activityManager.simulatorCurrentActivity());
        if (about->simulatorScopePopupActive() || Storage.exists(SupportInfo::Path))
          fail("About scope cancellation wrote export or stayed open");
        const auto hit = about->simulatorExportButtonRect();
        // Horizontal drag-off does not page the list, so only the activity's
        // press-state repaint can clear the inversion after cancellation.
        inputScript = {touchDown(hit.x + hit.width / 2, hit.y + hit.height / 2),
                       touchMove(hit.x - 1, hit.y + hit.height / 2), touchRelease(hit.x - 1, hit.y + hit.height / 2),
                       render(nullptr, 6)};
        break;
      }
      case 9: {
        const auto* about = static_cast<AboutActivity*>(activityManager.simulatorCurrentActivity());
        if (about->simulatorScopePopupActive() || about->simulatorExportPressed())
          fail("About drag-off activated export or left pressed feedback");
        const auto hit = about->simulatorExportButtonRect();
        {
          RenderLock lock;
          if (renderer.isPixelBlack(hit.x + OrbitInkTokens::kFrame + 2, hit.y + hit.height / 2))
            fail("About drag-off did not repaint cleared feedback");
        }
        inputScript = {touchDown(hit.x + hit.width / 2, hit.y + hit.height + 2),
                       touchRelease(hit.x + hit.width / 2, hit.y + hit.height + 2),
                       render("About tap outside export", 3)};
        break;
      }
      case 10: {
        const auto* about = static_cast<AboutActivity*>(activityManager.simulatorCurrentActivity());
        if (about->simulatorScopePopupActive()) fail("About export hitbox extends below its outline");
        supportOpenScope();
        break;
      }
      case 11:
        supportSelectScope(1);
        break;
      case 12: {
        RenderLock lock;
        captureStatusBarScreen(("about-confirmation-" + std::to_string(aboutPass)).c_str());
        // Confirm without moving the selection must choose the default Cancel.
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("About default confirmation cancellation", 4));
        inputScript.push_back(assertActivity("About"));
        break;
      }
      case 13: {
        if (Storage.exists(SupportInfo::Path)) fail("About confirmation cancellation wrote export");
        const auto header = TouchHeaderBackButton::headerRect(renderer, mappedInputManager);
        const auto hit = TouchHeaderBackButton::layout(header).touchRect;
        inputScript = {touchDown(hit.x + hit.width / 2, hit.y + hit.height / 2),
                       touchRelease(hit.x + hit.width / 2, hit.y + hit.height / 2)};
        inputScript.push_back(render("About returns to Settings", 4));
        inputScript.push_back(
            assertSettingsNavigation(3, static_cast<int>(buildSystemSettingsParentList(getSettingsList()).size())));
        break;
      }
      case 14:
        if (++aboutPass < 8) {
          aboutPhase = 0;
          break;
        }
        LOG_INF("SMOKE",
                "Simulator smoke test passed: About navigation, paging, snapshot, bold/long headings, full-width "
                "export outline/press/hitbox, default cancellations, scales and orientations");
        std::_Exit(0);
    }
  }

  void supportOpenScope() {
    auto* about = dynamic_cast<AboutActivity*>(activityManager.simulatorCurrentActivity());
    if (!about) fail("Support export did not return to About");
    const auto hit = about->simulatorExportButtonRect();
    inputScript = {touchDown(hit.x + hit.width / 2, hit.y + hit.height / 2),
                   touchRelease(hit.x + hit.width / 2, hit.y + hit.height / 2)};
    inputScript.push_back(render("Support scope selection", 3));
  }
  void supportSelectScope(int scope) {
    auto* about = dynamic_cast<AboutActivity*>(activityManager.simulatorCurrentActivity());
    if (!about || !about->simulatorScopePopupActive()) fail("Support scope popup missing");
    const auto hit = about->simulatorScopePopup().simulatorOptionRect(scope);
    if (hit.width <= 0 || hit.height <= 0) fail("Support scope option is not visible");
    inputScript = {touchDown(hit.x + hit.width / 2, hit.y + hit.height / 2),
                   touchRelease(hit.x + hit.width / 2, hit.y + hit.height / 2)};
    inputScript.push_back(render("Support scope confirmation", 4));
    inputScript.push_back(assertActivity("Confirmation"));
  }
  void supportConfirmWrite() {
    // The first key only shows the focus, on Cancel.
    addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
    addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
    addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(render("Support export result", 4));
    inputScript.push_back(assertActivity("About"));
  }
  void checkSupportExport(bool book) {
    const std::string contents = Storage.readFile(SupportInfo::Path).c_str();
    if (contents.find("PRIVATE_SUPPORT") != std::string::npos) fail("Support export leaked private data");
    JsonDocument doc;  // Host-only regression inspection, never part of firmware export.
    if (deserializeJson(doc, contents)) fail("Support export invalid JSON");
    if (doc["version"].as<int>() != 1 || !doc["about"]["runtimeData"].is<const char*>())
      fail("Support export schema missing");
    if (std::strcmp(doc["about"]["chipAndMemoryStatus"], "unsupported") || !doc["about"]["internalFreeBytes"].isNull())
      fail("Support export invented simulator heap");
    if (std::strcmp(doc["firmware"]["freeinkSdkSha"], AppVersion::sdkSha()))
      fail("Support export SDK provenance mismatch");
    if (!book) {
      if (std::strcmp(doc["bookContext"]["status"], "excluded") ||
          !doc["bookContext"]["effectiveReaderPreferences"].isNull())
        fail("Device scope included book settings");
    } else {
      const auto prefs = doc["bookContext"]["effectiveReaderPreferences"];
      if (std::strcmp(doc["bookContext"]["status"], "loaded") ||
          prefs["readerFontPointSize"]["value"].as<int>() != 27 ||
          std::strcmp(prefs["readerFontPointSize"]["source"], "book_override") ||
          std::strcmp(prefs["orientation"]["source"], "global_default") ||
          !doc["bookContext"]["fontSelectionOverride"].as<bool>() ||
          !doc["bookContext"]["dictionaryOverride"].as<bool>())
        fail("Support book inheritance mismatch");
    }
  }
  void checkSupportLegacyAndMissingRecords() {
    const auto cache = Epub::cachePathForFilePath(APP_STATE.openEpubPath, ORBITINK_DATA_DIR);
    const auto path = cache + "/reader_settings.bin";
    uint8_t legacy[88]{};  // Actual v4 format: single margin, legacy dark byte, no dictionary or mask.
    legacy[0] = 4;
    legacy[1] = 1;
    legacy[6] = 2;
    legacy[8] = 255;
    legacy[9] = 99;
    legacy[10] = 255;
    legacy[12] = 99;
    legacy[13] = 2;
    legacy[17] = 99;
    auto writeRecord = [&] {
      auto file = Storage.open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC);
      if (!file || file.write(legacy, sizeof(legacy)) != sizeof(legacy) || !file.sync())
        fail("Legacy support fixture write failed");
      file.close();
    };
    auto exportDocument = [&] {
      if (SupportInfoExport::save(true) != SupportInfo::Result::Saved) fail("Support context export failed");
      JsonDocument document;
      const auto contents = Storage.readFile(SupportInfo::Path);
      if (deserializeJson(document, contents)) fail("Support context invalid JSON");
      if (std::strstr(contents.c_str(), "PRIVATE_SUPPORT")) fail("Support context leaked private data");
      return document;
    };
    // A v11 image override must not be mistaken for a custom-font override.
    uint8_t grayscale[158]{};
    grayscale[0] = 11;
    grayscale[1] = 1;
    grayscale[155] = 4;  // Image grayscale is bit 18; custom font moved to bit 19.
    grayscale[157] = SETTINGS.imageGrayscale ? 0 : 1;
    {
      auto file = Storage.open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC);
      if (!file || file.write(grayscale, sizeof(grayscale)) != sizeof(grayscale) || !file.sync())
        fail("Grayscale support fixture write failed");
      file.close();
      auto d = exportDocument();
      auto field = d["bookContext"]["effectiveReaderPreferences"]["imageGrayscale"];
      if (!field["value"].is<int>() || field["value"].as<int>() != grayscale[157] ||
          std::strcmp(field["source"], "book_override") || d["bookContext"]["fontSelectionOverride"].as<bool>())
        fail("Support grayscale override confused with custom font");
    }
    writeRecord();
    {
      auto d = exportDocument();
      auto prefs = d["bookContext"]["effectiveReaderPreferences"];
      if (prefs["readerFontPointSize"]["value"].as<int>() != 14 ||
          prefs["lineHeightPercent"]["value"].as<int>() != 70 || prefs["wordSpacing"]["value"].as<int>() != 8 ||
          prefs["screenMarginHorizontal"]["value"].as<int>() != 150 ||
          prefs["orientation"]["value"].as<int>() != SETTINGS.orientation ||
          prefs["imageRendering"]["value"].as<int>() != SETTINGS.imageRendering ||
          prefs["embeddedStyle"]["value"].as<int>() != 1)
        fail("Legacy support normalization mismatch");
    }
    std::memcpy(legacy + 24, "PRIVATE_SUPPORT_SENTINEL_FONT", 29);
    writeRecord();
    {
      auto d = exportDocument();
      auto field = d["bookContext"]["effectiveReaderPreferences"]["readerFontPointSize"];
      if (!field["value"].isNull() || std::strcmp(field["status"], "unavailable_legacy_custom_font_size"))
        fail("Legacy custom font size misrepresented");
    }
    legacy[0] = 99;
    writeRecord();
    {
      auto d = exportDocument();
      if (std::strcmp(d["bookContext"]["status"], "invalid_record") ||
          !d["bookContext"]["effectiveReaderPreferences"].isNull())
        fail("Invalid support context misrepresented");
    }
    if (!Storage.remove(path.c_str())) fail("Support missing-record fixture failed");
    {
      auto d = exportDocument();
      if (std::strcmp(d["bookContext"]["status"], "inherited_no_record") ||
          std::strcmp(d["bookContext"]["effectiveReaderPreferences"]["readerFontPointSize"]["source"],
                      "global_default"))
        fail("Missing support record did not inherit");
    }
    if (!Storage.rmdir(cache.c_str())) fail("Support unavailable-cache fixture failed");
    {
      auto d = exportDocument();
      if (std::strcmp(d["bookContext"]["status"], "unavailable")) fail("Absent support cache misrepresented");
    }
  }

  void tickSupportExport() {
    if (scriptIndex < inputScript.size()) {
      runReaderInputScript();
      return;
    }
    inputScript.clear();
    scriptIndex = 0;
    switch (supportPhase++) {
      case 0: {
        {
          RenderLock lock;
          std::strcpy(SETTINGS.deviceName, "PRIVATE_SUPPORT_SENT");
          std::strcpy(SETTINGS.opdsServerUrl, "PRIVATE_SUPPORT_SENTINEL_URL");
          std::strcpy(SETTINGS.opdsUsername, "PRIVATE_SUPPORT_SENTINEL_USER");
          std::strcpy(SETTINGS.opdsPassword, "PRIVATE_SUPPORT_SENTINEL_PASSWORD");
          std::strcpy(SETTINGS.sdFontFamilyName, "PRIVATE_SUPPORT_SENTINEL_FONT");
          std::strcpy(SETTINGS.dictionarySdFontFamilyName, "PRIVATE_SUPPORT_SENTINEL_DICT");
          std::strcpy(SETTINGS.opdsDownloadFolder, "PRIVATE_SUPPORT_SENTINEL_FOLDER");
          std::strcpy(SETTINGS.nearbyReceiveFolder, "PRIVATE_SUPPORT_SENTINEL_NEARBY");
        }
        APP_STATE.openEpubPath = std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK");
        const auto cache = Epub::cachePathForFilePath(APP_STATE.openEpubPath, ORBITINK_DATA_DIR);
        Storage.mkdir(cache.c_str());
        uint8_t record[157]{};  // Fixed v10 fixture; includes poisoned font names, no metadata parse.
        record[0] = 10;
        record[1] = 9;
        record[6] = 27;
        record[7] = 100;
        record[10] = 5;
        record[11] = 5;
        std::memcpy(record + 24, "PRIVATE_SUPPORT_SENTINEL_BOOK_FONT", 33);
        std::memcpy(record + 88, "PRIVATE_SUPPORT_SENTINEL_BOOK_DICT", 33);
        record[152] = 18;
        record[153] = 2;
        record[155] = 4;  // font point-size bit1, font name bit18.
        auto f = Storage.open((cache + "/reader_settings.bin").c_str(), O_WRONLY | O_CREAT | O_TRUNC);
        if (!f || f.write(record, sizeof(record)) != sizeof(record) || !f.sync()) fail("Support fixture write failed");
        f.close();
        for (const char* name : {"wifi.json", "opds.json", "koreader.json", "ttf-rendering.json"})
          Storage.writeFile((std::string(ORBITINK_DATA_DIR "/") + name).c_str(), "PRIVATE_SUPPORT_SENTINEL_CONFIG");
        activityManager.replaceActivity(std::make_unique<AboutActivity>(renderer, mappedInputManager));
        queueStep("Support About entry", SmokeStep::Start, 4);
        break;
      }
      case 1:
        supportOpenScope();
        break;
      case 2:  // Default selection cancels; it must never generate a file.
      {
        RenderLock lock;
        captureStatusBarScreen("support-scope");
      }
        addTap(MappedInputManager::Button::Confirm);  // the first key only shows the focus
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("Support scope cancelled", 3));
        break;
      case 3:
        if (Storage.exists(SupportInfo::Path)) fail("Scope cancellation wrote export");
        supportOpenScope();
        break;
      case 4:
        supportSelectScope(1);
        break;
      case 5: {
        RenderLock lock;
        captureStatusBarScreen("support-confirmation");
      }
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("Support confirmation cancelled", 4));
        inputScript.push_back(assertActivity("About"));
        break;
      case 6:
        if (Storage.exists(SupportInfo::Path)) fail("Confirmation cancellation wrote export");
        supportOpenScope();
        break;
      case 7:
        supportSelectScope(1);
        break;
      case 8:
        supportConfirmWrite();
        break;
      case 9: {
        RenderLock lock;
        captureStatusBarScreen("support-saved");
      }
        checkSupportExport(false);
        priorSupportExport = Storage.readFile(SupportInfo::Path).c_str();
        // A directory at the temp filename deterministically rejects the HAL write.
        if (!Storage.mkdir(SupportInfo::TempPath) || !Storage.writeFile("/orbitink-support.json.tmp/blocker", "test"))
          fail("Support failure fixture failed");
        supportOpenScope();
        break;
      case 10:
        supportSelectScope(1);
        break;
      case 11:
        supportConfirmWrite();
        break;
      case 12: {
        RenderLock lock;
        captureStatusBarScreen("support-failed");
      }
        if (std::string(Storage.readFile(SupportInfo::Path).c_str()) != priorSupportExport)
          fail("Failed export destroyed prior file");
        if (!Storage.remove("/orbitink-support.json.tmp/blocker") || !Storage.rmdir(SupportInfo::TempPath))
          fail("Support failure fixture cleanup failed");
        if (static_cast<AboutActivity*>(activityManager.simulatorCurrentActivity())->simulatorExportStatus() !=
            StrId::STR_SUPPORT_FAILED)
          fail("Support failure was not shown");
        supportOpenScope();
        break;
      case 13:
        supportSelectScope(2);
        break;
      case 14:
        supportConfirmWrite();
        break;
      case 15:
        checkSupportExport(true);
        checkSupportLegacyAndMissingRecords();
        if (Storage.exists(SupportInfo::TempPath) || Storage.exists(SupportInfo::BackupPath))
          fail("Support transaction files remained");
        if (static_cast<AboutActivity*>(activityManager.simulatorCurrentActivity())->simulatorExportStatus() !=
            StrId::STR_SUPPORT_SAVED)
          fail("Support success was not shown");
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("Support About exit", 4));
        break;
      case 16:
        LOG_INF("SMOKE",
                "Simulator smoke test passed: support export privacy, explicit scopes, cancellation, failure "
                "preservation and EPUB inheritance");
        std::_Exit(0);
    }
  }

  void tickFontBrowserReturn() {
    static unsigned phase = 0;
    const char* family = std::getenv("ORBITINK_SIMULATOR_SMOKE_FONT_FAMILY");
    if (!family) fail("Font browser return requires an SD font fixture");
    if (phase == 0) {
      if (!activityManager.isCurrentActivityNamed("WifiSelection")) return;
      if (sdFontSystem.registry().getFamilyCount() || sdFontSystem.resolveFontId(family, 12))
        fail("Minimal network boot eagerly loaded reader fonts");
      // Cancel the real network child, then leave Download Fonts through its
      // normal result/onExit path without installing or deleting anything.
      ActivityResult cancelled;
      cancelled.isCancelled = true;
      activityManager.simulatorCurrentActivity()->setResult(std::move(cancelled));
      activityManager.simulatorCurrentActivity()->finish();
      ++phase;
      return;
    }
    if (phase == 1) {
      if (!activityManager.isCurrentActivityNamed("Home")) return;
      if (std::strcmp(SETTINGS.sdFontFamilyName, family) != 0) fail("Font browser changed the saved selection");
      const int fontId = sdFontSystem.resolveFontId(family, SETTINGS.readerFontPointSize);
      if (!fontId || SETTINGS.getReaderFontId() != fontId) fail("Font browser return lost the SD font resolver");
      activityManager.goToReader(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"));
      ++phase;
      return;
    }
    auto* reader = dynamic_cast<EpubReaderActivity*>(activityManager.simulatorCurrentActivity());
    if (!reader) return;
    if (!EpubReaderCompletionSmokeTest::fontBrowserReturn(*reader, family)) return;
    {
      RenderLock lock;
      captureStatusBarScreen("font-browser-return");
    }
    LOG_INF("SMOKE", "Simulator smoke test passed: font browser return");
    std::_Exit(0);
  }

  void tickSleepScreenColors() {
    // A sleep transition must save/exit the outgoing reader without delivering
    // another input frame, including any stale hold exposed after capture stops.
    struct SleepInputProbe final : Activity {
      int& loops;
      bool& exited;
      SleepInputProbe(int& loops, bool& exited)
          : Activity("SleepInputProbe", ::renderer, mappedInputManager), loops(loops), exited(exited) {}
      void loop() override { ++loops; }
      void onExit() override { exited = true; }
    };
    int outgoingLoops = 0;
    bool outgoingExited = false;
    SETTINGS.sleepScreen = CrossPointSettings::OVERLAY;
    SETTINGS.quickResumeSleepScreen = CrossPointSettings::QUICK_RESUME_SLEEP_SCREEN::QUICK_RESUME_NEVER;
    activityManager.replaceActivity(std::make_unique<SleepInputProbe>(outgoingLoops, outgoingExited));
    activityManager.loop();
    activityManager.goToSleep();
    if (outgoingLoops || !outgoingExited || !activityManager.isCurrentActivityNamed("Sleep"))
      fail("Sleep dispatched outgoing input or skipped reader cleanup");

    // Observe the actual framebuffer at reader exit, while saves would still
    // be blocking on an SD card. Quick Resume should already be its final frame.
    struct SleepFeedbackProbe final : Activity {
      bool readerPage;
      uint64_t& frameAtPreparation;
      uint64_t& frameAtExit;
      SleepFeedbackProbe(bool readerPage, uint64_t& frameAtPreparation, uint64_t& frameAtExit)
          : Activity("SleepFeedbackProbe", ::renderer, mappedInputManager),
            readerPage(readerPage),
            frameAtPreparation(frameAtPreparation),
            frameAtExit(frameAtExit) {}
      void prepareForSleep() override {
        frameAtPreparation = hashBytes(renderer.getFrameBuffer(), renderer.getBufferSize());
        if (readerPage && SETTINGS.sleepScreen == CrossPointSettings::CUSTOM)
          captureStatusBarScreen("custom-before-plugins");
      }
      bool canSnapshotForSleepOverlay() const override { return readerPage; }
      void onExit() override {
        frameAtExit = hashBytes(renderer.getFrameBuffer(), renderer.getBufferSize());
        if (readerPage && SETTINGS.sleepScreen == CrossPointSettings::QUICK_RESUME)
          captureStatusBarScreen("quick-resume-at-exit");
        if (readerPage && SETTINGS.sleepScreen == CrossPointSettings::READING_STATS_SLEEP)
          captureStatusBarScreen("stats-popup-at-exit");
      }
    };
    SETTINGS.pluginsEnabled = 1;
    for (const bool readerPage : {false, true}) {
      APP_STATE.lastSleepFromReader = readerPage;
      for (int mode = 0; mode < CrossPointSettings::SLEEP_SCREEN_MODE_COUNT; ++mode) {
        // Frames compared across goToSleep may show the clock.
        const SimulatorWallClock::Freeze sameMinute;
        SETTINGS.sleepScreen = mode;
        uint64_t frameAtPreparation = 0;
        uint64_t frameAtExit = 0;
        activityManager.replaceActivity(
            std::make_unique<SleepFeedbackProbe>(readerPage, frameAtPreparation, frameAtExit));
        activityManager.loop();
        uint64_t pageFrame;
        {
          RenderLock lock;
          renderer.clearScreen();
          renderer.drawText(UI_12_FONT_ID, 30, 40, "A page before sleep");
          pageFrame = hashBytes(renderer.getFrameBuffer(), renderer.getBufferSize());
        }
        activityManager.goToSleep();
        RenderLock lock;
        const auto finalFrame = hashBytes(renderer.getFrameBuffer(), renderer.getBufferSize());
        const bool quickResume = mode == CrossPointSettings::QUICK_RESUME;
        const bool overlay = mode == CrossPointSettings::OVERLAY;
        // Transient popups on retained screens restore their pixels in the draw buffer
        // immediately after refreshing the panel. Other screens keep the popup until final paint.
        const bool needsCleanBackdrop = overlay || (quickResume && !readerPage);
        if (!frameAtPreparation || !frameAtExit || (frameAtPreparation == pageFrame) != needsCleanBackdrop)
          fail("Wrong sleep feedback or damaged backdrop at plugin preparation");
        if (readerPage && quickResume && (frameAtPreparation != frameAtExit || finalFrame != frameAtExit))
          fail("Quick Resume must retain its first frame through reader exit");
        if (mode == CrossPointSettings::READING_STATS_SLEEP &&
            (frameAtPreparation != frameAtExit || finalFrame == frameAtExit))
          fail("Reading Stats must paint after reader saves");
        if (overlay && finalFrame != pageFrame) fail("Page Overlay retained the popup or lost its backdrop");
      }
    }

    SETTINGS.sleepScreen = CrossPointSettings::BLANK;
    if (!activityManager.goToSleep()) fail("Blank sleep frame was not reported as monochrome");
    RenderLock lock;
    SETTINGS.shortPwrBtn = CrossPointSettings::SLEEP;
    SETTINGS.longPwrBtn = CrossPointSettings::TOGGLE_DARK_MODE;
    mappedInputManager.simulatorInjectRelease(MappedInputManager::Button::Power);
    if (getPowerButtonAction() != CrossPointSettings::SLEEP) fail("Short Power selected the long-press action");
    mappedInputManager.simulatorClearInputFrame();
    SETTINGS.quickResumeSleepScreen = CrossPointSettings::QUICK_RESUME_SLEEP_SCREEN::QUICK_RESUME_NEVER;
    APP_STATE.openEpubPath.clear();
    APP_STATE.lastSleepFromReader = false;
    const char* captures = std::getenv("ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_CAPTURES");
    for (const bool inverted : {false, true}) {
      SETTINGS.screenInverted = inverted;
      for (const auto mode : {CrossPointSettings::OVERLAY, CrossPointSettings::QUICK_RESUME, CrossPointSettings::DARK,
                              CrossPointSettings::LIGHT, CrossPointSettings::BLANK}) {
        SETTINGS.sleepScreen = mode;
        display.setInverted(inverted);
        renderer.clearScreen();
        renderer.drawText(UI_12_FONT_ID, 30, 40, "Page Overlay");
        renderer.drawText(UI_12_FONT_ID, 30, 80, "Keep the current page colors.");
        SleepActivity sleep(renderer, mappedInputManager, false);
        sleep.onEnter();
        const bool retained = mode == CrossPointSettings::OVERLAY || mode == CrossPointSettings::QUICK_RESUME;
        if (!retained && !sleep.hasMonochromeFrame()) fail("Generated sleep screen lost monochrome classification");
        if (mode == CrossPointSettings::QUICK_RESUME && sleep.hasMonochromeFrame())
          fail("Quick Resume must not assume the retained page is monochrome");
        if (display.isInverted() != (retained && inverted)) fail("Sleep screen changed page colors");
        if (SETTINGS.screenInverted != inverted) fail("Sleep screen changed the Dark Mode preference");
        if (mode == CrossPointSettings::OVERLAY && renderer.isPixelBlack(10, 10))
          fail("Page Overlay changed the logical background");
        if (captures && mode == CrossPointSettings::OVERLAY) {
          std::filesystem::create_directories(captures);
          const auto path = std::filesystem::path(captures) / (inverted ? "overlay-dark.pgm" : "overlay-light.pgm");
          FILE* image = std::fopen(path.c_str(), "wb");
          if (!image) fail("Cannot open sleep screen capture");
          std::fprintf(image, "P5\n%d %d\n255\n", renderer.getScreenWidth(), renderer.getScreenHeight());
          for (int y = 0; y < renderer.getScreenHeight(); ++y)
            for (int x = 0; x < renderer.getScreenWidth(); ++x)
              std::fputc(renderer.isPixelBlack(x, y) != display.isInverted() ? 0 : 255, image);
          if (std::fclose(image) != 0) fail("Cannot save sleep screen capture");
        }
      }
    }
    SETTINGS.sleepScreen = CrossPointSettings::OVERLAY;
    SETTINGS.screenInverted = 1;
    if (!Storage.writeFile("/sleep.bmp", "invalid bitmap")) fail("Cannot create broken overlay fixture");
    SleepActivity fallback(renderer, mappedInputManager, false);
    fallback.onEnter();
    if (display.isInverted() || SETTINGS.screenInverted != 1)
      fail("Page Overlay fallback inverted the default sleep screen or changed Dark Mode");
    SETTINGS.quickResumeSleepScreen = CrossPointSettings::QUICK_RESUME_SLEEP_SCREEN::QUICK_RESUME_AFTER_TIMEOUT;
    SleepActivity timeout(renderer, mappedInputManager, false, {}, true);
    timeout.onEnter();
    if (!display.isInverted()) fail("Timed Quick Resume lost Dark Mode");
    if (timeout.hasMonochromeFrame()) fail("Timed Quick Resume must preserve unknown retained colors");
    LOG_INF("SMOKE", "Simulator smoke test passed: sleep screen colors and fallback");
    std::_Exit(0);
  }

  void tickImpl() {
    mappedInputManager.simulatorClearInputFrame();
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_SLEEP_SCREEN_COLORS")) {
      tickSleepScreenColors();
      return;
    }
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_PLUGINS")) {
      runPluginSmokeTestTick();
      return;
    }
    if (tickDataLayoutSmokeTest()) return;

    if (settleFrames > 0) {
      --settleFrames;
      if (settleFrames == 0 && activeStepName != nullptr) {
        renderCurrentStep(activeStepName);
        activeStepName = nullptr;
      }
      return;
    }

    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_FONT_BROWSER_RETURN")) {
      tickFontBrowserReturn();
      return;
    }

    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_HYPHENATION")) {
      tickHyphenation();
      return;
    }
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_FILENAME_FONT")) {
      tickFilenameFont();
      return;
    }
    if (tickUpstreamFeatureSmokeTest()) return;
    if (tickAssetDownloadSmokeTest()) return;
    if (tickOpdsCatalogSmokeTest()) return;
    if (tickRedrawTouchSmokeTest()) return;
    if (tickBookmarkListSmokeTest()) return;

    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_SUPPORT_EXPORT")) {
      tickSupportExport();
      return;
    }
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_LIST_FOCUS")) {
      tickListFocus();
      return;
    }
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_WIFI_LIST_FOCUS")) {
      tickWifiListFocus();
      return;
    }
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_PAGINATION_FINGERPRINT")) {
      tickPaginationFingerprint();
      return;
    }
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_TIME_ZONE")) {
      tickTimeZone();
      return;
    }
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_DETAILED_TRACE")) {
      tickDetailedTrace();
      return;
    }
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_TIME_PICKER")) {
      tickTimePicker();
      return;
    }
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_CALIBRATION")) {
      tickCalibration();
      return;
    }
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_RECEIVE_FOLDER")) {
      tickReceiveFolder();
      return;
    }
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_FILE_SELECTION")) {
      tickFileSelection();
      return;
    }
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_ABOUT")) {
      tickAbout();
      return;
    }
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_RELEASE_NOTES")) {
      tickReleaseNotes();
      return;
    }
    if (std::getenv("ORBITINK_SIMULATOR_SMOKE_FILE_BROWSER_SYNC_RETURN")) {
      tickFileBrowserSyncReturn();
      return;
    }

    switch (step) {
      case SmokeStep::Start:
        LOG_INF("SMOKE", "Starting simulator smoke test");
        verifyThemeDefaultsAndUseButtonScreens();
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_DICTIONARY_HINTS")) {
          RenderLock lock;
          const auto capture = [&](const std::string& name) { captureStatusBarScreen(name.c_str()); };
          if (!ScreenCalibrationSmokeTest::dictionaryHints(lock, capture)) fail("Dictionary hint pixels changed");
          LOG_INF("SMOKE", "Simulator smoke test passed: dictionary hint backgrounds and stale labels");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_UNICODE_SPACES") ||
            std::getenv("ORBITINK_SIMULATOR_SMOKE_RULED_LINES")) {
          const char* book = std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK");
          if (!book || !Storage.exists(book)) fail("Reader fixture is missing");
          if (std::getenv("ORBITINK_SIMULATOR_SMOKE_RULED_LINES")) {
            SETTINGS.ruledLines = reopenedRuledLayout ? 1 : 0;
            if (!SETTINGS.saveToFile()) fail("Cannot save ruled line preference");
          }
          activityManager.goToReader(book, true);
          queueStep("Reader fixture", SmokeStep::Reader, 8);
          break;
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_READER_TOP_DRAWER")) {
          activityManager.goToReader(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"), true);
          queueStep("Reader before top drawer", SmokeStep::Reader, 12);
          break;
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_HOME_SWIPE")) {
          buildHomeSwipeScript();
          step = SmokeStep::ReaderInput;
          break;
        }
        if (std::getenv("ORBITINK_KOSYNC_SETTINGS_UI")) {
          KOREADER_STORE.setCustomHeader(0, "CF-Access-Client-Id", "fixture-id");
          activityManager.replaceActivity(std::make_unique<KOReaderSettingsActivity>(renderer, mappedInputManager));
          inputScript.clear();
          scriptIndex = 0;
          inputCompletionStep = SmokeStep::Done;
          inputScript.push_back(render("Sync settings", 100));
          // The first Down only shows the focus (opened without a button press), then three
          // reach Server Type.
          for (int i = 0; i < 4; ++i) addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
          addTap(MappedInputManager::Button::Confirm);
          inputScript.push_back(render("Sync server types", 200));
          step = SmokeStep::ReaderInput;
          break;
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_APP_NOTES")) {
          activityManager.replaceActivity(std::make_unique<EntryRenderSmokeActivity>(renderer, mappedInputManager));
          queueStep("Entry render isolation and short note", SmokeStep::Done, 8);
          break;
        }
        if (std::getenv("ORBITINK_READING_TEST_MENU") && Storage.exists("/expected-progress.json")) {
          if (Storage.exists("/menu-network-checked")) {
            if (!activityManager.isCurrentActivityNamed("Library") || APP_STATE.pendingOverlayResume.valid())
              fail("Completed menu sync did not return to Library");
            // Sync Book reconciled the book, so the position kept for it is gone.
            if (std::getenv("ORBITINK_READING_TEST_MENU_KEPT") && !SyncParked::empty())
              fail("Sync Book left the book's kept position");
            if (std::getenv("ORBITINK_READING_TEST_COLD")) {
              const bool expected = !std::getenv("ORBITINK_READING_TEST_RECOVERY_CANCEL") &&
                                    !std::getenv("ORBITINK_READING_TEST_PERCENT_ONLY") &&
                                    !std::getenv("ORBITINK_READING_TEST_NO_REMOTE");
              if (writeProgressSnapshot("/read/unread.epub", "/unread-progress.json") != expected)
                fail("Unread-book recovery must save only after a valid, confirmed remote position");
            }
            LOG_INF("SMOKE", "Stats upload transport smoke passed");
            std::_Exit(0);
          }
          if (!Storage.writeFile("/menu-network-checked", "checked")) fail("Cannot mark menu sync reboot");
          const char* selectedBook =
              std::getenv("ORBITINK_READING_TEST_COLD") ? "/read/unread.epub" : "/read/first.epub";
          if (APP_STATE.openEpubPath != selectedBook || !activityManager.hasActivityNamed(KOReaderSyncActivity::NAME))
            fail("Book menu did not reboot into selected book sync");
          inputScript.clear();
          scriptIndex = 0;
          inputCompletionStep = SmokeStep::StatsUploadEmptyDone;
          inputScript.push_back(render("Selected book combined sync", 100));
          if (std::getenv("ORBITINK_READING_TEST_COLD") && !std::getenv("ORBITINK_READING_TEST_PERCENT_ONLY") &&
              !std::getenv("ORBITINK_READING_TEST_NO_REMOTE")) {
            if (std::getenv("ORBITINK_READING_TEST_RECOVERY_CANCEL")) addTap(MappedInputManager::Button::Down);
            addTap(MappedInputManager::Button::Confirm);
            inputScript.push_back(render("Explicit remote progress recovery", 100));
          }
          step = SmokeStep::ReaderInput;
          break;
        }
        // Applying remote progress intentionally reboots into the reader. The
        // isolated fixture marks re-entry so this test cannot repeat uploads.
        if (std::getenv("ORBITINK_READING_TEST_CURRENT") && Storage.exists("/expected-progress.json")) {
          LOG_INF("SMOKE", "Stats upload transport smoke passed");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_STATS_TEST_READER_RESET")) {
          if (!ReaderMenuOrientationSmokeTest::resetCounters()) fail("Live reader reset lost its counter identity");
          LOG_INF("SMOKE", "EPUB live reader counter reset passed");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SYNC_DIAGNOSTICS_CAPTURES") || std::getenv("ORBITINK_PROGRESS_DISCOVERY_TEST"))
          verifySyncDiagnosticsScreens(renderer, mappedInputManager);
        verifyStatsUploadContract();
        if (prepareReadingUploadSmokeTest()) {
          WiFi.mode(WIFI_STA);
          WiFi.begin("reading-smoke");
          if (const char* matching = std::getenv("ORBITINK_READING_TEST_MATCHING")) {
            // Sync state keyed by Filename ids: a recorded book, a prepared
            // folder and a kept position, all dropped by a confirmed change.
            if (!SyncState::load().save()) fail("Cannot save sync state fixture");
            SyncScope scope;
            scope.path = "/read";
            scope.prepared = true;
            scope.cursor = 5;
            if (!SyncState::putScope(scope)) fail("Cannot prepare the sync scope fixture");
            if (!parkRemoteFixture("/read/first.epub") || SyncIds::generation() == 0)
              fail("Cannot record sync ids and a kept position");
            inputScript.clear();
            scriptIndex = 0;
            inputCompletionStep = SmokeStep::MatchingChangeDone;
            if (std::strcmp(matching, "web") == 0) {
              // The web settings page saves through the settings list (after its own warning).
              for (const auto& setting : getSettingsList())
                if (setting.key && std::strcmp(setting.key, "koMatchMethod") == 0)
                  setting.valueSetter(static_cast<uint8_t>(DocumentMatchMethod::BINARY));
              inputScript.push_back(render("Web Document Matching change", 2));
              step = SmokeStep::ReaderInput;
              break;
            }
            activityManager.replaceActivity(std::make_unique<KOReaderSettingsActivity>(renderer, mappedInputManager));
            inputScript.push_back(render("Sync Server settings", 10));
            // Opened without a button press, no row is highlighted (R3): the first Up only shows
            // the focus. Then Up wraps to Send Metadata, then Document Matching.
            addTap(mappedInputManager.menuButton(MappedInputManager::Button::Up));
            addTap(mappedInputManager.menuButton(MappedInputManager::Button::Up));
            addTap(mappedInputManager.menuButton(MappedInputManager::Button::Up));
            addTap(MappedInputManager::Button::Confirm);
            inputScript.push_back(render("Document Matching warning", 10));
            inputScript.push_back(assertActivity("Confirmation"));
            // Cancel is selected first; Confirm is the second option.
            if (std::strcmp(matching, "confirm") == 0)
              addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
            addTap(MappedInputManager::Button::Confirm);
            inputScript.push_back(render("Sync Server after the warning", 10));
            inputScript.push_back(assertActivity("KOReaderSettings"));
            step = SmokeStep::ReaderInput;
            break;
          }
          if (const char* kept = std::getenv("ORBITINK_READING_TEST_OPEN_KEPT")) {
            // Another reader left first.epub further ahead (page 7 of 10 vs 2), or
            // well behind it.
            const bool prepared = std::strcmp(kept, "unprepared") != 0;
            const bool behind = std::strcmp(kept, "behind") == 0;
            if (!SyncState::load().save()) fail("Cannot save sync state fixture");
            SyncScope scope;
            scope.path = prepared ? "/read" : "/read-sibling";
            scope.prepared = true;
            if (!SyncState::putScope(scope)) fail("Cannot prepare the sync scope fixture");
            if (behind) {
              Epub book("/read/first.epub", ORBITINK_DATA_DIR);
              if (!EpubReaderUtils::saveProgress(book, 1, 0, 4)) fail("Cannot move the local position to chapter 2");
            }
            if (!parkRemoteFixture("/read/first.epub", behind ? 0.1f : 1.0f)) fail("Cannot keep a remote position");
            activityManager.goToReader("/read/first.epub");
            inputScript.clear();
            scriptIndex = 0;
            inputCompletionStep = SmokeStep::KeptPositionDone;
            inputScript.push_back(render("Reader with a kept position", 80));
            if (prepared && !behind) {
              inputScript.push_back(assertActivity("Confirmation"));
              // Stay here is selected first; Continue is the second option.
              if (std::strcmp(kept, "accept") == 0)
                addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
              addTap(MappedInputManager::Button::Confirm);
              inputScript.push_back(render("Reader after the kept position choice", 80));
            }
            inputScript.push_back(assertActivity("EpubReader"));
            step = SmokeStep::ReaderInput;
            break;
          }
          if (std::getenv("ORBITINK_READING_TEST_MENU")) {
            for (const auto* path : {"/read/first.epub", "/read/notes.txt", "/read/book.xtc"}) {
              const auto actions = BookActions::buildBookActionItems(path, true);
              const auto count = std::count_if(actions.begin(), actions.end(), [](const auto& item) {
                return item.action == FileBrowserAction::SyncProgress;
              });
              // A leftover XTC file is no longer a book: no Sync Book entry.
              if (count != (std::string(path) == "/read/first.epub" ? 1 : 0))
                fail("Book menu sync availability mismatch");
            }
            if (!WIFI_STORE.addCredential("reading-smoke", "")) fail("Cannot save test Wi-Fi");
            WIFI_STORE.setLastConnectedSsid("reading-smoke");
            APP_STATE.openEpubPath = "/read/sub/second.EPUB";
            if (!APP_STATE.saveToFile() || !KOREADER_STORE.saveToFile()) fail("Cannot save menu sync fixture");
            PendingOverlayResume resume;
            resume.origin = PendingOverlayOrigin::Library;
            resume.tab = 4;
            resume.pane = true;
            if (std::getenv("ORBITINK_READING_TEST_MENU_KEPT") && !parkRemoteFixture("/read/first.epub"))
              fail("Cannot keep a remote position");
            if (std::getenv("ORBITINK_READING_TEST_UNCACHED")) {
              // The Home drawer's Sync Book route (startGlobalSyncProgress) on a book with no
              // cache (never opened, or after Clear cache): unlike the file browser's Sync
              // Book, nothing builds it before the network reboot, so the sync must build it
              // before Wi-Fi to place the remote position.
              Epub unread("/read/unread.epub", ORBITINK_DATA_DIR);
              if (!unread.clearCache() || Storage.exists(unread.getCachePath().c_str()))
                fail("Cannot remove the never-opened book's cache");
              APP_STATE.openEpubPath = "/read/unread.epub";
              APP_STATE.setPendingOverlayResume(std::move(resume));
              if (!APP_STATE.saveToFile() || !startGlobalSyncProgress()) fail("Cannot start the drawer sync");
              break;
            }
            BookActions::syncProgress(
                renderer, mappedInputManager,
                std::getenv("ORBITINK_READING_TEST_COLD") ? "/read/unread.epub" : "/read/first.epub",
                std::move(resume));
            break;
          }
          const bool currentBook = std::getenv("ORBITINK_READING_TEST_CURRENT");
          // Earlier checks leave Lyra on; ORBITINK_SIMULATOR_SMOKE_THEME=8 shows the sync screens
          // under the OrbitInk theme for the gallery. Unset, nothing changes.
          applyRequestedTheme();
          if (currentBook)
            activityManager.replaceActivity(std::make_unique<KOReaderSyncActivity>(
                renderer, mappedInputManager, "/read/first.epub", DocumentMatchMethod::FILENAME, SETTINGS.orientation));
          else if (std::getenv("ORBITINK_READING_TEST_CLIPPINGS_ONLY")) {
            // Sync Clippings lists the clippings folder; no overall stats, stats, or progress.
            // Started as if from File Transfer opened inside a book: leaving reopens it.
            auto sync = std::make_unique<StatsUploadActivity>(renderer, mappedInputManager, std::string{},
                                                              StatsUploadActivity::Scope::Clippings, true);
            sync->setReturnToFileTransfer("/read/first.epub", false);
            activityManager.replaceActivity(std::move(sync));
            inputScript.clear();
            scriptIndex = 0;
            inputCompletionStep = SmokeStep::StatsUploadEmptyDone;
            inputScript.push_back(render("Sync Clippings result", 100));
            inputScript.push_back(assertActivity("StatsUpload"));
            addTap(MappedInputManager::Button::Back);
            inputScript.push_back(render("Back to the book", 60));
            inputScript.push_back(assertActivity("EpubReader"));
            step = SmokeStep::ReaderInput;
            break;
          } else if (std::getenv("ORBITINK_READING_TEST_ALL")) {
            // Sync Books walks the Library index, not a folder.
            library::BuildStats stats;
            if (!library::buildLibraryIndex("/", stats)) fail("Cannot build Sync Books Library fixture");
            // An indexed book deleted afterwards is skipped, not a failure.
            if (!Storage.remove("/read-sibling/outside.epub")) fail("Cannot remove indexed fixture book");
            if (std::getenv("ORBITINK_READING_TEST_STATS_ENTRY")) {
              // Reading Stats asks first, closes, then Sync Reading Stats replaces the stack.
              activityManager.pushActivity(std::make_unique<StatsParentSmokeActivity>(renderer, mappedInputManager));
              inputScript.clear();
              scriptIndex = 0;
              inputCompletionStep = SmokeStep::StatsUploadEmptyDone;
              inputScript.push_back(render("Reading stats before Sync Reading Stats", 5));
              addTap(MappedInputManager::Button::Confirm);
              inputScript.push_back(render("Sync Reading Stats confirmation", 5));
              inputScript.push_back(assertActivity("Confirmation"));
              addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
              addTap(MappedInputManager::Button::Confirm);
              inputScript.push_back(render("Sync Reading Stats from Reading Stats", 100));
              inputScript.push_back(assertActivity("StatsUpload"));
              addTap(MappedInputManager::Button::Back);
              inputScript.push_back(assertActivity("Home"));
              step = SmokeStep::ReaderInput;
              break;
            }
            activityManager.replaceActivity(std::make_unique<StatsUploadActivity>(renderer, mappedInputManager));
          } else {
            // Bulk sync screens follow the reader orientation setting.
            if (std::getenv("ORBITINK_READING_TEST_LANDSCAPE"))
              SETTINGS.orientation = CrossPointSettings::LANDSCAPE_CCW;
            activityManager.replaceActivity(
                std::make_unique<StatsUploadActivity>(renderer, mappedInputManager, "/read"));
          }
          inputScript.clear();
          scriptIndex = 0;
          inputCompletionStep = SmokeStep::StatsUploadEmptyDone;
          if (currentBook) {
            inputScript.push_back(render("Current book combined sync", 40));
            step = SmokeStep::ReaderInput;
            break;
          }
          inputScript.push_back(render("Folder upload confirmation", 5));
          if (std::getenv("ORBITINK_READING_TEST_EXIT_HELD")) {
            // Smart sync with no prompts: holding Exit once the run starts stops it.
            addTap(MappedInputManager::Button::Confirm);
            inputScript.push_back(press(MappedInputManager::Button::Back));
            inputScript.push_back(render("Folder sync held Exit while running", 25));
            inputScript.push_back(release(MappedInputManager::Button::Back));
            inputScript.push_back(render("After held Exit", 5));
            inputScript.push_back(assertActivity("Home"));
            step = SmokeStep::ReaderInput;
            break;
          }
          if (!std::getenv("ORBITINK_READING_TEST_CANCEL")) {
            addTap(MappedInputManager::Button::Confirm);
            if (std::getenv("ORBITINK_READING_TEST_ASK")) {
              // Ask on conflicts: only first.epub's differing remote position asks, after
              // the run; second.EPUB has no remote position and uploads without asking.
              for (int book = 0; book < 1; ++book) {
                inputScript.push_back(render("Folder sync choice", 60));
                inputScript.push_back(assertActivity("KOReaderSync"));
                if (std::getenv("ORBITINK_READING_TEST_ASK_CANCEL")) break;
                if (std::getenv("ORBITINK_READING_TEST_ASK_SKIP")) {
                  // Skip book is one step up from the default.
                  addTap(MappedInputManager::Button::Up);
                  inputScript.push_back(render("Folder sync Skip book selected", 5));
                  addTap(MappedInputManager::Button::Confirm);
                  continue;
                }
                if (std::getenv("ORBITINK_READING_TEST_ASK_EXIT_HELD")) {
                  // Upload local while Exit is held: the upload checkpoint stops the batch.
                  addTap(MappedInputManager::Button::Down);
                  inputScript.push_back(press(MappedInputManager::Button::Back));
                  addTap(MappedInputManager::Button::Confirm);
                  inputScript.push_back(render("Folder sync held Exit", 25));
                  inputScript.push_back(release(MappedInputManager::Button::Back));
                  break;
                }
                addTap(MappedInputManager::Button::Confirm);
              }
            }
            inputScript.push_back(render("Folder upload result", 100));
            if (std::getenv("ORBITINK_READING_TEST_SKIP_FAILED") || std::getenv("ORBITINK_READING_TEST_ERROR")) {
              // Failed books never stop the run: it ends on the summary, which lists them.
              inputScript.push_back(assertActivity("StatsUpload"));
            }
          }
          if (std::getenv("ORBITINK_READING_TEST_DONE_TOUCH")) {
            if (!mappedInputManager.hasTouchHardware()) fail("Touch Back test requires a touch simulator");
            const auto area = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
            const int x = area.x + area.width / 2;
            const int y = area.y + area.height - 52;
            inputScript.push_back(touchDown(x, y));
            inputScript.push_back(touchRelease(x, y));
          } else {
            addTap(std::getenv("ORBITINK_READING_TEST_DONE_CONFIRM") ? MappedInputManager::Button::Confirm
                                                                     : MappedInputManager::Button::Back);
          }
          inputScript.push_back(assertActivity("Home"));
          step = SmokeStep::ReaderInput;
          break;
        }
        if (std::getenv("ORBITINK_STATS_TEST_EMPTY_LIBRARY")) {
          library::BuildStats stats;
          if (!Storage.mkdir("/empty-stats-library") || !library::buildLibraryIndex("/empty-stats-library", stats) ||
              stats.books || stats.folders)
            fail("Cannot build empty Library fixture");
          SETTINGS.trackReadingStats = 1;
          WiFi.mode(WIFI_STA);
          WiFi.begin("stats-smoke");
          activityManager.replaceActivity(std::make_unique<StatsUploadActivity>(
              renderer, mappedInputManager, std::string{}, StatsUploadActivity::Scope::ReadingStats));
          inputScript.clear();
          scriptIndex = 0;
          inputCompletionStep = SmokeStep::StatsUploadEmptyDone;
          inputScript.push_back(render("Empty Library stats upload confirmation", 5));
          addTap(MappedInputManager::Button::Confirm);
          inputScript.push_back(render("Empty Library stats upload result", 100));
          inputScript.push_back({ScriptActionType::CaptureMenuNavigation, MappedInputManager::Button::Down,
                                 "all-time-stats-result", 0, 0, 0});
          addTap(MappedInputManager::Button::Back);
          inputScript.push_back(assertActivity("Home"));
          step = SmokeStep::ReaderInput;
          break;
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_READER_FONT_LAYOUT")) {
          sdFontSystem.ensureRegistry();
          const char* family = std::getenv("ORBITINK_SIMULATOR_SMOKE_FONT_FAMILY");
          if (!family) fail("Reader Font layout requires a TTF family");
          std::snprintf(SETTINGS.sdFontFamilyName, sizeof(SETTINGS.sdFontFamilyName), "%s", family);
          RenderLock lock;
          if (!ReaderDrawerLayoutSmokeTest::verify(
                  lock, [&](const std::string& name) { captureStatusBarScreen(name.c_str()); }))
            fail("Reader Font rows overlapped navigation or became unreachable");
          LOG_INF("SMOKE", "Simulator smoke test passed: reader font layout");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_TEXT_DARKNESS")) {
          if (!ReaderDrawerLayoutSmokeTest::verifyTextDarkness(
                  [&](const std::string& name) { captureStatusBarScreen(name.c_str()); }))
            fail("Text darkness persistence, menu or glyph comparison failed");
          LOG_INF("SMOKE", "Simulator smoke test passed: text darkness");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_PUBLISHER_FONTS")) {
          verifyPublisherFonts();
          LOG_INF("SMOKE", "Simulator smoke test passed: publisher fonts");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_FONT_RECOVERY")) {
          // A catalog-only fixture: the detail allocation fails before the
          // deliberately invalid font bytes are opened.
          std::filesystem::create_directories("fs_/fonts/Recovery");
          if (!Storage.writeFile("/fonts/Recovery/Recovery_12.cpfont", "catalog fixture"))
            fail("Cannot create font recovery fixture");
          std::strcpy(SETTINGS.sdFontFamilyName, "Recovery");
          SETTINGS.legacySdFontSizeStep = UINT8_MAX;
          SETTINGS.readerFontPointSize = 12;
          int saves = 0;
          sdFontSystem.setSettingsPersistenceCallback([](void* ctx) { ++*static_cast<int*>(ctx); }, &saves);
          sdFontSystem.releaseForNetwork(renderer);
          // Model FontInstaller's direct catalog discovery and subsequent exit.
          sdFontSystem.registry().discover();
          sdFontSystem.releaseRegistry();
          if (sdFontSystem.registry().getFamilyCount() != 0) fail("Installer catalog survived release");
          sdFontSystem.ensureRegistry();
          const auto* summary = sdFontSystem.registry().findSummary("Recovery");
          if (!summary || !summary->files.empty()) fail("Recovery summary not lazy");
          const size_t available = ESP.getFreeHeap();
          if (available <= 4096) fail("Insufficient initial heap for recovery check");
          void* pressure = heap_caps_malloc(available - 4096, MALLOC_CAP_INTERNAL);
          if (!pressure) fail("Cannot inject font detail memory pressure");
          sdFontSystem.ensureLoaded(renderer);
          heap_caps_free(pressure);
          if (std::strcmp(SETTINGS.sdFontFamilyName, "Recovery") != 0 || saves != 0)
            fail("Temporary detail failure erased the reader selection");
          if (!summary->ensureDetails()) fail("Font details did not recover after memory pressure");
          sdFontSystem.ensureLoaded(renderer);
          if (std::strcmp(SETTINGS.sdFontFamilyName, "Recovery") != 0 || saves != 0)
            fail("Unreadable font file erased the reader selection");
          std::strcpy(SETTINGS.sdFontFamilyName, "Missing Recovery Family");
          sdFontSystem.ensureLoaded(renderer);
          if (SETTINGS.sdFontFamilyName[0] || saves != 1) fail("Truly missing family was not cleared");
          sdFontSystem.setSettingsPersistenceCallback(nullptr, nullptr);
          sdFontSystem.releaseRegistry();
          LOG_INF("SMOKE", "Simulator smoke test passed: font recovery");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_SETTINGS_BACK")) {
          RenderLock lock;
          const auto capture = [](const std::string& name) { captureStatusBarScreen(name.c_str()); };
          if (!ReaderDrawerLayoutSmokeTest::verifySettingsBackZones(lock, capture)) fail("Settings back zone failed");
          LOG_INF("SMOKE", "Simulator smoke test passed: settings back zones");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_INTERVAL_LAYOUT")) {
          verifyIntervalLayout();
          LOG_INF("SMOKE", "Simulator smoke test passed: interval layout");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_MENU_ORIENTATION")) {
          verifyMenuOrientation();
          LOG_INF("SMOKE", "Simulator smoke test passed: menu orientation");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_GESTURE_SHORTCUTS")) {
          verifyGestureShortcutChanges();
          verifyReaderControlsSettings();
          verifyMixedPageGestures();
          verifySideButtonMigrationAndInput();
          LOG_INF("SMOKE", "Simulator smoke test passed: gesture shortcuts");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_FONT_CACHE_IDENTITY")) {
          verifyFontCacheIdentity();
          LOG_INF("SMOKE", "Simulator smoke test passed: font cache identity");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_C3_FONT_SIZES")) {
          verifyBitmapFontSizes();
          LOG_INF("SMOKE", "Simulator smoke test passed: bitmap font sizes");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_DICTIONARY_PAGING")) {
          RenderLock lock;
          const auto capture = [&](const std::string& name) { captureStatusBarScreen(name.c_str()); };
          if (!DictionaryPagingSmokeTest::run(lock, capture)) fail("Dictionary power-button paging failed");
          LOG_INF("SMOKE", "Simulator smoke test passed: dictionary power-button paging");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_DICTIONARY")) verifyDictionaryElisions();
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_CHAPTER_PERCENTAGE")) {
          RenderLock lock;
          const auto capture = [&](const std::string& name) { captureStatusBarScreen(name.c_str()); };
          if (!StatusBarFeatureSmokeTest::chapterPercentage(lock, capture)) fail("Chapter percentage controls failed");
          LOG_INF("SMOKE", "Simulator smoke test passed: chapter percentage");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_CENTERED_STATUS_BAR")) {
          RenderLock lock;
          const auto capture = [&](const std::string& name) { captureStatusBarScreen(name.c_str()); };
          if (!StatusBarFeatureSmokeTest::centeredBar(lock, capture)) fail("Centered status bar settings failed");
          LOG_INF("SMOKE", "Simulator smoke test passed: centered status bar");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_FEATURE")) {
          verifyStatusBarFeature();
          LOG_INF("SMOKE", "Simulator smoke test passed: status bar feature");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_STATUS_BARS")) {
          verifyStatusBarSettings();
          SETTINGS.clockDateHasBeenSynced = true;
          SETTINGS.dateFormat = CrossPointSettings::DATE_FORMAT_YEAR_MONTH_DAY_NUMERIC;
          SETTINGS.dateSeparator = CrossPointSettings::DATE_SEPARATOR_HYPHEN;
          SETTINGS.displayStatusBar.slots = {ReaderStatusBarItem::Clock, ReaderStatusBarItem::Date,
                                             ReaderStatusBarItem::Battery};
          activityManager.replaceActivity(
              std::make_unique<StatusBarSettingsActivity>(renderer, mappedInputManager, false, false, true));
          queueStep("Display status bar editor", SmokeStep::StatusBarEditor, 4);
          break;
        }

        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_HOME_THEMES")) {
          if (!mappedInputManager.hasHomeKey() || !mappedInputManager.hasTouchHardware())
            fail("Home theme regression requires the X4 Pro simulator");
          for (const char* path : {"/books/theme-first.txt", "/books/theme-second.txt"}) {
            if (!Storage.writeFile(path, "Home theme fixture")) fail("Cannot create Home theme fixture");
            RECENT_BOOKS.addOrUpdateBook(path, path, {}, {}, RecentBook::CoverState::Missing);
          }
          setSmokeTheme(smoke_theme::LYRA);
          SETTINGS.uiScale = CrossPointSettings::UI_SCALE_SMALL;
          UITheme::getInstance().reload();
          homeThemeBookPath = "/books/theme-first.txt";
          activityManager.replaceActivity(std::make_unique<HomeActivity>(
              renderer, mappedInputManager, HomeMenuItem::NONE, HalDisplay::FAST_REFRESH, homeThemeBookPath));
          queueStep("Initial themed Home", SmokeStep::ThemeHome, 8);
          break;
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_FRONTLIGHT_LAYOUT")) {
          if (!mappedInputManager.hasHomeKey() || !mappedInputManager.hasTouchHardware())
            fail("Frontlight layout regression requires the X4 Pro simulator");
          activityManager.goToReader(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"), true);
          queueStep("Frontlight layout reader", SmokeStep::FrontlightLayout, 12);
          break;
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_WIFI_POWER")) {
          verifyWifiTransmitPowerSettings();
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_IMAGE_DISPLAY")) {
          if (!ReaderDrawerLayoutSmokeTest::verifyImageDisplay(captureStatusBarScreen))
            fail("Combined image display settings, reader choices or persistence failed");
          LOG_INF("SMOKE", "Simulator smoke test passed: combined image display settings and persistence");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_TILT_SETTINGS")) {
          verifyTiltPageTurnSettings();
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_ROTATE_SHORTCUTS")) {
          verifyRotateShortcutPickers();
          verifyUpDownShortcutAvailability();
          if (std::getenv("ORBITINK_SIMULATOR_SMOKE_ROTATE_WEB")) {
            // Serve the production page/API for an external browser round-trip check.
            WiFi.mode(WIFI_AP);
            auto server = std::make_unique<CrossPointWebServer>();
            server->begin();
            if (!server->isRunning()) fail("Shortcut web test server did not start");
            const auto started = millis();
            while (millis() - started < 240000) {
              server->handleClient();
              delay(5);
            }
            server->stop();
          }
          std::_Exit(0);
        }
        verifyStatusBarTextSizes();
        verifyLoadingPopupBackdrop();
        verifyCachedHomeProgressMigration();
        verifyBookOrbitCloudflareToken();
        if (!CrossPointSettings::verifySleepTimeoutMigrationContract()) {
          fail("Sleep timeout migration contract failed");
        }
        if (!CrossPointSettings::verifySleepScreenMigrationContract()) {
          fail("Sleep screen migration contract failed");
        }
        if (!CrossPointSettings::verifyBeta2DefaultsMigrationContract()) {
          fail("beta.2 defaults migration contract failed");
        }
        // The main smoke starts on a card without settings: loadFromFile() must have set the
        // per-build channel (Beta on this alpha/beta build), not the header's Stable.
        // Runs given a settings fixture (font modes) skip it; the plain main smoke never does.
        if (bootHadSettingsFile) {
          LOG_INF("SMOKE", "Fresh-card update channel check skipped: the card had settings");
        } else if (bootUpdateChannel != CrossPointSettings::defaultUpdateChannel() ||
                   bootUpdateChannel != CrossPointSettings::UPDATE_CHANNEL_BETA) {
          fail("Fresh card did not start on the Beta update channel");
        } else {
          LOG_INF("SMOKE", "Fresh card started on the Beta update channel");
        }
        if (!SimulatorHomeKeyInput::verifyTimingContract()) {
          fail("Simulator Home key timing contract failed");
        }
        verifyUpDownShortcutAvailability();
        verifySideButtonMigrationAndInput();
        verifyReaderControlsSettings();
        verifyStatusBarSettings();
        verifyMixedPageGestures();
        verifyBitterSdPack();
        verifyBlockFontSizes(sdFontSystem.ensureBuiltInReaderFont(renderer));
        if (const char* family = std::getenv("ORBITINK_SIMULATOR_SMOKE_FONT_FAMILY")) {
          // Exercise the production registry, adapter, size cache, and dictionary
          // handoff before the normal reader navigation smoke sequence.
          sdFontSystem.ensureRegistry();
          sdFontSystem.releaseRegistry();
          sdFontSystem.ensureRegistry();
          for (const auto& summary : sdFontSystem.registry().getFamilies()) {
            if (!summary.files.empty()) fail("Font names eagerly loaded detail paths");
          }
          const auto* info = sdFontSystem.registry().findFamily(family);
          if (!info || !info->isScalable()) fail("TTF family not discovered: %s", family);
          const auto picker = buildFontFamilySetting(&sdFontSystem.registry());
          const std::string expectedLabel = std::string(family) + " (8-22pt)";
          const auto item = std::find(picker.enumStringValues.begin(), picker.enumStringValues.end(), expectedLabel);
          if (item == picker.enumStringValues.end()) fail("TTF family missing from picker: %s", family);
          picker.valueSetter(static_cast<uint8_t>(item - picker.enumStringValues.begin()));
          if (std::strcmp(SETTINGS.sdFontFamilyName, family) != 0) fail("TTF picker selected the wrong family");
          SETTINGS.readerFontPointSize = 12;
          sdFontSystem.ensureLoaded(renderer);
          const int original = SETTINGS.getReaderFontId();
          verifyBlockFontSizes(original);
          const TtfRenderProfile initialProfile = TTF_RENDER_PROFILES.profileFor(family);
          TtfRenderProfile nativeProfile = initialProfile;
          nativeProfile.hinting = 1;  // TtfRenderProfile: Native
          nativeProfile.interpreter = 0;
          if (!TTF_RENDER_PROFILES.setProfile(family, nativeProfile)) fail("TTF native profile was not persisted");
          if (!sdFontSystem.reloadActiveScalableFamily(renderer, family)) fail("TTF native profile reload failed");
          const int nativeId = SETTINGS.getReaderFontId();
          if (nativeId == original || nativeId == SETTINGS.getBuiltInReaderFontId())
            fail("TTF native profile did not replace the resident font identity");
          if (!TTF_RENDER_PROFILES.setProfile(family, initialProfile)) fail("TTF initial profile was not restored");
          if (!sdFontSystem.reloadActiveScalableFamily(renderer, family)) fail("TTF initial profile reload failed");
          if (SETTINGS.getReaderFontId() != original) fail("TTF profile round trip changed font identity");
          if (ReaderUtils::shouldShowFontPreviewLoading(family)) {
            fail("Resident TTF family incorrectly requests loading feedback");
          }
          sdFontSystem.releaseLoadedFont(renderer);
          if (!ReaderUtils::shouldShowFontPreviewLoading(family)) {
            fail("Released TTF family suppressed loading feedback");
          }
          sdFontSystem.ensureLoaded(renderer);
          if (ReaderUtils::shouldShowFontPreviewLoading(family)) {
            fail("Reloaded TTF family incorrectly requests loading feedback");
          }
          sdFontSystem.releaseRegistry();
          if (!ReaderUtils::shouldShowFontPreviewLoading(family)) {
            fail("Released TTF catalog suppressed loading feedback");
          }
          sdFontSystem.ensureRegistry();
          if (ReaderUtils::shouldShowFontPreviewLoading(family)) {
            fail("Reloaded TTF catalog incorrectly requests loading feedback");
          }
          sdFontSystem.markRegistryDirty();
          if (!ReaderUtils::shouldShowFontPreviewLoading(family)) {
            fail("Dirty TTF family suppressed loading feedback");
          }
          sdFontSystem.ensureLoaded(renderer);
          if (ReaderUtils::shouldShowFontPreviewLoading(family)) {
            fail("Reloaded dirty TTF family incorrectly requests loading feedback");
          }
          SETTINGS.readerFontPointSize = 22;
          sdFontSystem.releaseRegistry();
          if (ReaderUtils::changeReaderFontSizeWithFeedback(renderer, true, FontSizeStepMode::Clamp) ||
              SETTINGS.readerFontPointSize != 22)
            fail("Cold resize at maximum size did not remain clamped");
          SETTINGS.readerFontPointSize = 12;
          sdFontSystem.releaseRegistry();
          if (!ReaderUtils::changeReaderFontSizeWithFeedback(renderer, true, FontSizeStepMode::Clamp) ||
              SETTINGS.readerFontPointSize != 13)
            fail("Resize did not lazily reload indexed SD sizes");
          sdFontSystem.ensureLoaded(renderer);
          if (!ReaderUtils::changeReaderFontSizeWithFeedback(renderer, false, FontSizeStepMode::Clamp) ||
              SETTINGS.readerFontPointSize != 12)
            fail("Reverse resize did not use indexed sizes");
          sdFontSystem.ensureLoaded(renderer);
          if (original == SETTINGS.getBuiltInReaderFontId()) fail("TTF activation fell back");
          for (uint8_t points : {uint8_t(14), uint8_t(12)}) {
            SETTINGS.readerFontPointSize = points;
            sdFontSystem.ensureLoaded(renderer);
            if (SETTINGS.getReaderFontId() == SETTINGS.getBuiltInReaderFontId()) fail("TTF size activation failed");
          }
          if (SETTINGS.getReaderFontId() != original) fail("TTF size identity changed on reuse");
          if (std::getenv("ORBITINK_SIMULATOR_SMOKE_ISOLATED_FONTS")) {
            // A clean resize must use resident metadata, even with the cache temporarily unavailable.
            namespace fs = std::filesystem;
            fs::rename("fs_" ORBITINK_DATA_DIR "/font-catalog.bin", "fs_" ORBITINK_DATA_DIR "/font-catalog.saved");
            if (!ReaderUtils::changeReaderFontSizeWithFeedback(renderer, true, FontSizeStepMode::Clamp))
              fail("Clean resize failed");
            sdFontSystem.ensureLoaded(renderer);
            if (fs::exists("fs_" ORBITINK_DATA_DIR "/font-catalog.bin")) fail("Clean resize reread/rebuilt the index");
            fs::rename("fs_" ORBITINK_DATA_DIR "/font-catalog.saved", "fs_" ORBITINK_DATA_DIR "/font-catalog.bin");
            if (!ReaderUtils::changeReaderFontSizeWithFeedback(renderer, false, FontSizeStepMode::Clamp))
              fail("Clean reverse resize failed");
            sdFontSystem.ensureLoaded(renderer);
          }
          const auto dictionary = sdFontSystem.activateDictionaryFont(renderer, family, 16);
          if (!dictionary.usingDictionaryFont) fail("TTF dictionary activation failed");
          if (sdFontSystem.restoreReaderFont(renderer) != original) fail("TTF reader restoration changed identity");
          // Cold dictionary activation has no persistent book-layout identity.
          // Restoring that same family must rebuild its normal reader identity.
          sdFontSystem.releaseLoadedFont(renderer);
          const auto temporaryDictionary = sdFontSystem.activateDictionaryFont(renderer, family, 12);
          if (!temporaryDictionary.usingDictionaryFont || temporaryDictionary.fontId == original)
            fail("Cold TTF dictionary did not use a temporary identity");
          const auto reusedDictionary = sdFontSystem.activateDictionaryFont(renderer, family, 12);
          if (reusedDictionary.fontId != temporaryDictionary.fontId)
            fail("Active TTF dictionary family was not reused");
          if (sdFontSystem.restoreReaderFont(renderer) != original)
            fail("Temporary dictionary identity escaped into reader restoration");
          sdFontSystem.releaseLoadedFont(renderer);
          if (!sdFontSystem.activateDictionaryFont(renderer, family, 12).usingDictionaryFont)
            fail("Cold TTF dictionary reload failed");
          sdFontSystem.ensureLoaded(renderer);
          if (SETTINGS.getReaderFontId() != original)
            fail("Reader ensureLoaded reused a temporary dictionary identity");
          sdFontSystem.releaseLoadedFont(renderer);
          sdFontSystem.ensureLoaded(renderer);
          if (SETTINGS.getReaderFontId() != original) fail("TTF reload changed identity");
          if (std::getenv("ORBITINK_SIMULATOR_SMOKE_ISOLATED_FONTS")) {
            namespace fs = std::filesystem;
            // The runner provides disposable copies; never mutate a user's SD tree.
            const auto* current = sdFontSystem.registry().findFamily(family);
            const std::string firstPath = "fs_" + current->files.front().path;
            fs::copy("fs_/fonts", "fs_/font-smoke-backup", fs::copy_options::recursive);
            sdFontSystem.releaseLoadedFont(renderer);
            // Budget failures must preserve selection, release partial faces,
            // and permit a subsequent valid load without stale renderer IDs.
            const auto originalBytes = fs::file_size(firstPath);
            fs::resize_file(firstPath, HalScalableFont::MaxFileBytes + 1);
            sdFontSystem.ensureLoaded(renderer);
            if (SETTINGS.getReaderFontId() != SETTINGS.getBuiltInReaderFontId() ||
                std::strcmp(SETTINGS.sdFontFamilyName, family) != 0)
              fail("Oversized TTF file did not preserve selection and fall back");
            fs::resize_file(firstPath, originalBytes);
            if (current->files.size() == 4) {
              for (const auto& face : current->files) fs::resize_file("fs_" + face.path, HalScalableFont::MaxFileBytes);
              sdFontSystem.ensureLoaded(renderer);
              if (SETTINGS.getReaderFontId() != SETTINGS.getBuiltInReaderFontId() ||
                  std::strcmp(SETTINGS.sdFontFamilyName, family) != 0)
                fail("Oversized TTF family did not preserve selection and fall back");
              for (const auto& face : current->files) {
                const fs::path target = "fs_" + face.path;
                const auto backup = fs::path("fs_/font-smoke-backup") / fs::relative(target, "fs_/fonts");
                fs::copy_file(backup, target, fs::copy_options::overwrite_existing);
              }
            }
            sdFontSystem.ensureLoaded(renderer);
            if (SETTINGS.getReaderFontId() != original) fail("TTF budget failure did not recover");
            sdFontSystem.releaseLoadedFont(renderer);
            {
              std::ofstream changed(firstPath, std::ios::binary | std::ios::app);
              changed.put('X');
            }
            sdFontSystem.markRegistryDirty();
            sdFontSystem.refreshIfDirty();  // A picker must not consume the active-font reload signal.
            sdFontSystem.ensureLoaded(renderer);
            if (SETTINGS.getReaderFontId() == original ||
                SETTINGS.getReaderFontId() == SETTINGS.getBuiltInReaderFontId())
              fail("TTF replacement did not change content identity");
            sdFontSystem.releaseLoadedFont(renderer);
            // Reproduce the source location without interpreting font metadata as a path.
            const fs::path sourceFolder = fs::path(firstPath).parent_path();
            const fs::path duplicateFolder = sourceFolder == fs::path("fs_/fonts")
                                                 ? fs::path("fs_/.fonts")
                                                 : fs::path("fs_/.fonts") / sourceFolder.filename();
            fs::create_directories(duplicateFolder);
            fs::copy_file(firstPath, duplicateFolder / "duplicate.ttf", fs::copy_options::overwrite_existing);
            constexpr const char* separateFamily = "TTF Smoke Separate Family";
            const fs::path separateFolder = fs::path("fs_/fonts") / separateFamily;
            fs::create_directories(separateFolder);
            fs::copy_file(firstPath, separateFolder / "same-metadata.ttf");
            sdFontSystem.markRegistryDirty();
            sdFontSystem.refreshIfDirty();
            if (!sdFontSystem.registry().findFamily(separateFamily)) fail("TTF folder name was ignored");
            FontInstaller installer(sdFontSystem.registry());
            if (installer.deleteFamily(family) != FontInstaller::Error::OK) fail("TTF family deletion failed");
            sdFontSystem.markRegistryDirty();
            sdFontSystem.ensureLoaded(renderer);
            sdFontSystem.refreshIfDirty();
            if (sdFontSystem.registry().findFamily(family) || SETTINGS.sdFontFamilyName[0])
              fail("Deleted TTF family reappeared from duplicate files");
            if (!sdFontSystem.registry().findFamily(separateFamily) ||
                !fs::exists(separateFolder / "same-metadata.ttf"))
              fail("Deleting TTF family removed a different folder with the same metadata");
            fs::remove_all("fs_/fonts");
            fs::rename("fs_/font-smoke-backup", "fs_/fonts");
            sdFontSystem.markRegistryDirty();
            std::snprintf(SETTINGS.sdFontFamilyName, sizeof(SETTINGS.sdFontFamilyName), "%s", family);
            sdFontSystem.ensureLoaded(renderer);
            if (SETTINGS.getReaderFontId() != original) fail("Restored TTF content changed identity");
            LOG_INF("SMOKE", "TTF replacement, duplicate deletion and restoration passed");
          }
          LOG_INF("SMOKE", "TTF discovery, size reuse, dictionary and reload passed");
        }
        applyRequestedTheme();
        homeReaderReaderKind = 0;
        homeReaderCancelledMask = 0;
        homeReaderConfirmationAccepted = false;
        activityManager.replaceActivity(std::make_unique<HomeReaderSmokeActivity>(
            homeReaderSmokeReaderName(homeReaderReaderKind), true, renderer, mappedInputManager, true));
        queueStep("Home/Reader reader owner", SmokeStep::HomeReaderReader);
        break;

      case SmokeStep::HomeReaderReader:
        homeReaderSmokeReader = activityManager.simulatorCurrentActivity();
        if (!homeReaderSmokeReader || !homeReaderSmokeReader->isBookReaderActivity()) {
          fail("Home/Reader smoke reader did not become current");
        }
        homeReaderCancelledMask = 0;
        homeReaderSmokeReader->startActivityForResult(
            std::make_unique<HomeReaderSmokeActivity>("ReaderMenu", true, renderer, mappedInputManager),
            [this](const ActivityResult& result) {
              if (!result.isCancelled) fail("Home/Reader confirmed the first nested menu");
              homeReaderCancelledMask |= 1;
            });
        queueStep("Home/Reader nested menu", SmokeStep::HomeReaderNested);
        break;

      case SmokeStep::HomeReaderNested:
        activityManager.simulatorCurrentActivity()->startActivityForResult(
            std::make_unique<HomeReaderSmokeActivity>("NestedSettings", false, renderer, mappedInputManager),
            [this](const ActivityResult& result) {
              if (!result.isCancelled) fail("Home/Reader confirmed nested settings");
              homeReaderCancelledMask |= 2;
            });
        queueStep("Home/Reader destructive confirmation", SmokeStep::HomeReaderConfirmation);
        break;

      case SmokeStep::HomeReaderConfirmation:
        activityManager.simulatorCurrentActivity()->startActivityForResult(
            std::make_unique<HomeReaderSmokeActivity>("Confirmation", false, renderer, mappedInputManager),
            [this](const ActivityResult& result) {
              homeReaderConfirmationAccepted = !result.isCancelled;
              homeReaderCancelledMask |= 4;
            });
        queueStep("Home/Reader trigger", SmokeStep::HomeReaderTrigger);
        break;

      case SmokeStep::HomeReaderTrigger:
        if (!activityManager.handleShortcutAction(CrossPointSettings::HOME_READER) ||
            !activityManager.handleShortcutAction(CrossPointSettings::HOME_READER)) {
          fail("Repeated Home/Reader press was not consumed");
        }
        queueStep("Home/Reader unwound to reader", SmokeStep::HomeReaderUnwound);
        break;

      case SmokeStep::HomeReaderUnwound:
        if (activityManager.simulatorCurrentActivity() != homeReaderSmokeReader || homeReaderCancelledMask != 7 ||
            homeReaderConfirmationAccepted) {
          fail("Home/Reader did not cancel every nested screen back to the existing reader");
        }
        if (!activityManager.handleShortcutAction(CrossPointSettings::HOME_READER)) {
          fail("Home/Reader from the reader was not consumed");
        }
        queueStep("Home/Reader reader to Home", SmokeStep::HomeReaderReturnedHome);
        break;

      case SmokeStep::HomeReaderReturnedHome: {
        if (!activityManager.isHomeActivity()) fail("Home/Reader from the reader did not return Home");
        Activity* const homeBeforeNoOp = activityManager.simulatorCurrentActivity();
        if (!activityManager.handleShortcutAction(CrossPointSettings::HOME_READER) ||
            activityManager.simulatorCurrentActivity() != homeBeforeNoOp) {
          fail("Home/Reader was not a no-op on Home");
        }
        if (++homeReaderReaderKind < 2) {
          activityManager.replaceActivity(std::make_unique<HomeReaderSmokeActivity>(
              homeReaderSmokeReaderName(homeReaderReaderKind), true, renderer, mappedInputManager, true));
          queueStep("Home/Reader next reader type", SmokeStep::HomeReaderReader);
        } else {
          activityManager.simulatorCurrentActivity()->startActivityForResult(
              std::make_unique<HomeReaderSmokeActivity>("Settings", false, renderer, mappedInputManager),
              [](const ActivityResult&) {});
          queueStep("Home/Reader non-reader parent", SmokeStep::HomeReaderNonReaderParent);
        }
        break;
      }

      case SmokeStep::HomeReaderNonReaderParent:
        activityManager.simulatorCurrentActivity()->startActivityForResult(
            std::make_unique<HomeReaderSmokeActivity>("Browser", false, renderer, mappedInputManager),
            [](const ActivityResult&) {});
        queueStep("Home/Reader non-reader nested", SmokeStep::HomeReaderNonReaderNested);
        break;

      case SmokeStep::HomeReaderNonReaderNested:
        if (!activityManager.handleShortcutAction(CrossPointSettings::HOME_READER) ||
            !activityManager.handleShortcutAction(CrossPointSettings::HOME_READER)) {
          fail("Home/Reader outside a reader was not consumed");
        }
        queueStep("Home/Reader non-reader to Home", SmokeStep::HomeReaderNonReaderHome);
        break;

      case SmokeStep::HomeReaderNonReaderHome:
        if (!activityManager.isHomeActivity()) fail("Home/Reader from non-reader menus did not return Home");
        activityManager.replaceActivity(
            std::make_unique<HomeReaderSmokeActivity>("EpubReader", true, renderer, mappedInputManager, true));
        queueStep("Back/Home regression reader", SmokeStep::BackHomeReader);
        break;

      case SmokeStep::BackHomeReader:
        backHomeChildCancelled = false;
        activityManager.simulatorCurrentActivity()->startActivityForResult(
            std::make_unique<HomeReaderSmokeActivity>("ReaderMenu", false, renderer, mappedInputManager),
            [this](const ActivityResult& result) { backHomeChildCancelled = result.isCancelled; });
        queueStep("Back/Home nested menu", SmokeStep::BackHomeNested);
        break;

      case SmokeStep::BackHomeNested:
        if (!activityManager.handleShortcutAction(CrossPointSettings::BACK_HOME))
          fail("Back/Home did not handle nested reader menu");
        queueStep("Back/Home returned one level", SmokeStep::BackHomeReturnedReader);
        break;

      case SmokeStep::BackHomeReturnedReader:
        if (!activityManager.simulatorCurrentActivity()->isReaderActivity() || !backHomeChildCancelled) {
          fail("Back/Home no longer pops exactly one canceled nested activity");
        }
        if (!activityManager.handleShortcutAction(CrossPointSettings::BACK_HOME))
          fail("Back/Home did not return from the reader");
        queueStep("Back/Home returned Home", SmokeStep::BackHomeReturnedHome);
        break;

      case SmokeStep::BackHomeReturnedHome:
        if (!activityManager.isHomeActivity()) fail("Back/Home from the reader did not return Home");
        savedNavigationMenu = SETTINGS.longPressMenuAction;
        savedNavigationBack = SETTINGS.longPressBackAction;
        navigationLongPass = 0;
        activityManager.goToReader(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"), true);
        queueStep("Navigation long-press reader", SmokeStep::NavigationLongReader, 8);
        break;

      case SmokeStep::NavigationLongReader: {
        if (!activityManager.isCurrentActivityNamed("EpubReader")) fail("Navigation long-press reader did not open");
        const bool back = navigationLongPass >= 2;
        const bool homeReader = navigationLongPass % 2 != 0;
        SETTINGS.longPressMenuAction = back         ? CrossPointSettings::LONG_MENU_OFF
                                       : homeReader ? CrossPointSettings::LONG_MENU_HOME_READER
                                                    : CrossPointSettings::LONG_MENU_BACK_HOME;
        SETTINGS.longPressBackAction =
            back ? homeReader ? CrossPointSettings::LONG_MENU_HOME_READER : CrossPointSettings::LONG_MENU_BACK_HOME
                 : CrossPointSettings::LONG_MENU_OFF;
        mappedInputManager.simulatorInjectPress(back ? MappedInputManager::Button::Back
                                                     : MappedInputManager::Button::Confirm);
        navigationPressAt = millis();
        step = SmokeStep::NavigationLongHeld;
        break;
      }

      case SmokeStep::NavigationLongHeld:
        if (millis() - navigationPressAt < 1400) break;
        if (!activityManager.isHomeActivity())
          fail("Navigation hold did not return Home (pass %u)", navigationLongPass);
        navigationExpected = activityManager.simulatorCurrentActivity();
        mappedInputManager.simulatorInjectRelease(navigationLongPass >= 2 ? MappedInputManager::Button::Back
                                                                          : MappedInputManager::Button::Confirm);
        queueStep("Navigation release consumed", SmokeStep::NavigationLongReleased);
        break;

      case SmokeStep::NavigationLongReleased: {
        if (activityManager.simulatorCurrentActivity() != navigationExpected)
          fail("Navigation release leaked into the destination screen (pass %u)", navigationLongPass);
        if (++navigationLongPass < 4) {
          activityManager.goToReader(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"), true);
          queueStep("Next navigation long-press", SmokeStep::NavigationLongReader, 8);
        } else {
          SETTINGS.longPressMenuAction = savedNavigationMenu;
          SETTINGS.longPressBackAction = savedNavigationBack;
          activityManager.replaceActivity(
              std::make_unique<NavigationPickerSmokeActivity>(renderer, mappedInputManager));
          queueStep("Navigation shortcut picker", SmokeStep::NavigationPicker);
        }
        break;
      }

      case SmokeStep::NavigationPicker:
        if (const char* path = std::getenv("ORBITINK_SIMULATOR_SMOKE_NAVIGATION_CAPTURE")) {
          FILE* image = std::fopen(path, "wb");
          if (!image) fail("Cannot create navigation picker capture");
          RenderLock lock;
          const int width = renderer.getScreenWidth();
          const int height = renderer.getScreenHeight();
          std::fprintf(image, "P5\n%d %d\n255\n", width, height);
          for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) std::fputc(renderer.isPixelBlack(x, y) ? 0 : 255, image);
          }
          std::fclose(image);
        }
        LOG_INF("SMOKE", "Navigation catalogs, persistence, nested menus, holds and releases passed");
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_NAVIGATION_ONLY")) {
          LOG_INF("SMOKE", "Simulator smoke test passed: navigation shortcuts");
          std::_Exit(0);
        }
        activityManager.goHome();
        queueStep("Home", SmokeStep::Home);
        break;

      case SmokeStep::Home:
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK_LOADING")) {
          RenderLock lock;
          BookLoadingFeedback feedback;
          feedback.start();
          if (!feedback.showIfPending(renderer)) fail("Book open omitted immediate loading feedback");
          captureStatusBarScreen("book-loading-immediate");
          if (feedback.showIfPending(renderer)) fail("Book loading feedback refreshed twice");
          const auto frameHash = []() {
            uint32_t hash = 2166136261U;
            for (int y = 0; y < renderer.getScreenHeight(); ++y) {
              for (int x = 0; x < renderer.getScreenWidth(); ++x) {
                hash = (hash ^ static_cast<uint32_t>(renderer.isPixelBlack(x, y))) * 16777619U;
              }
            }
            return hash;
          };
          const auto originalOrientation = renderer.getOrientation();
          for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise,
                                         GfxRenderer::PortraitInverted, GfxRenderer::LandscapeCounterClockwise}) {
            // Reproduce the old handoff: portrait Loading followed by rotated Indexing.
            renderer.setOrientation(GfxRenderer::Portrait);
            feedback.start();
            feedback.showIfPending(renderer);
            renderer.setOrientation(orientation);
            feedback.showIndexing(renderer);
            char capture[48];
            snprintf(capture, sizeof(capture), "book-indexing-orientation-%d", static_cast<int>(orientation));
            captureStatusBarScreen(capture);
            const uint32_t actualFrame = frameHash();
            renderer.clearScreen();
            GUI.drawPopup(renderer, tr(STR_INDEXING));
            if (actualFrame != frameHash()) fail("Indexing retained pixels from the previous notice");
            if (feedback.showIfPending(renderer)) fail("Loading replaced Indexing");
          }
          renderer.setOrientation(originalOrientation);
          LOG_INF("SMOKE", "Immediate book loading feedback passed");
        }
        activityManager.goToFileBrowser("/books");
        queueStep("File Browser", SmokeStep::FileBrowser);
        break;

      case SmokeStep::FileBrowser:
        if (mappedInputManager.hasTouchHardware()) {
          buildFileBrowserInputScript();
          step = SmokeStep::ReaderInput;
          break;
        }
        prepareRecentLibrary();
        activityManager.goToLibrary();
        queueStep("Recent Library", SmokeStep::RecentLibrary);
        break;

      case SmokeStep::FileBrowserSettings:
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_FRONTLIGHT_SYNC")) {
          if (!mappedInputManager.hasHomeKey()) fail("Frontlight sync regression requires X4 Pro simulator");
          LOG_INF("SMOKE", "Frontlight sync: stats on/off menu and dispatch checks passed");
          step = SmokeStep::Done;
          break;
        }
        prepareRecentLibrary();
        activityManager.goToLibrary();
        queueStep("Recent Library", SmokeStep::RecentLibrary);
        break;

      case SmokeStep::RecentLibrary: {
        RenderLock lock;
        auto* activity = static_cast<LibraryActivity*>(activityManager.simulatorCurrentActivity());
        if (Storage.exists(library::libraryIndexPath()) || !library::libraryIndexNeedsRefresh())
          fail("Recently Opened built the missing Library index");
        RecentBook book;
        if (activity->simulatorRowCount() != 18 || !activity->simulatorReadBook(0, book) ||
            book.path != "/books/recent-smoke-19.txt")
          fail("Recent Library did not show bounded history in newest-first order");
        activity->simulatorSetView(4, false);
        if (!activity->simulatorReadBook(0, book) || book.path != "/books/recent-smoke-2.txt")
          fail("Recent Library did not reverse history");
        activity->simulatorSetView(4, true, "Author 19");
        if (activity->simulatorRowCount() != 1 || !activity->simulatorReadBook(0, book) ||
            book.path != "/books/recent-smoke-19.txt")
          fail("Recent Library author search failed");
        SETTINGS.libraryShowTxt = 0;
        activity->simulatorSetView(4, true);
        if (activity->simulatorRowCount() != 0) fail("Recent Library file filter failed");
        SETTINGS.libraryShowTxt = 1;
        SETTINGS.libraryUseMetadata = 0;
        activity->simulatorSetView(4, true, "recent-smoke-19");
        if (activity->simulatorRowCount() != 1 || !activity->simulatorReadBook(0, book) ||
            book.title != "recent-smoke-19" || !book.author.empty())
          fail("Recent Library filename display/search failed");
        SETTINGS.libraryUseMetadata = 1;
        // An unreadable index must also be irrelevant to a history refresh.
        if (!Storage.writeFile(library::libraryIndexPath(), "broken")) fail("Cannot write broken index fixture");
        activity->simulatorSetView(4, true);
        activity->simulatorRefresh();
        FsFile broken;
        if (!Storage.openFileForRead("SMOKE", library::libraryIndexPath(), broken)) fail("Missing broken index");
        const auto brokenSize = broken.size();
        broken.close();
        if (brokenSize != 6 || !library::libraryIndexNeedsRefresh() || activity->simulatorRowCount() != 18)
          fail("Recent Library refreshed the full index");
        activity->simulatorSetView(1, false);
        activity->simulatorSetView(4, true);
        if (activity->simulatorRowCount() != 18 || !activity->simulatorReadBook(0, book))
          fail("Recent Library stayed unavailable after a failed full scan");
        const char* epubPath = std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK");
        if (epubPath) {
          const std::string cachePath = Epub(epubPath, ORBITINK_DATA_DIR).getCachePath();
          if (!Storage.exists(cachePath.c_str()) && !Storage.mkdir(cachePath.c_str()))
            fail("Cannot create completed-book cache");
          auto stats = BookReadingStats::load(cachePath);
          stats.isCompleted = true;
          if (!stats.save(cachePath)) fail("Cannot save completed-book fixture");
          RECENT_BOOKS.addOrUpdateBook(epubPath, "Completed smoke book", "", "");
          // Finished keeps only the finished EPUB; In progress keeps neither it nor the TXT
          // fixtures, whose format has no reading statistics (unknown, listed under All only).
          SETTINGS.libraryStatusFilter = CrossPointSettings::LIBRARY_STATUS_FINISHED;
          activity->simulatorSetView(4, true);
          if (activity->simulatorRowCount() != 1 || !activity->simulatorReadBook(0, book) || book.path != epubPath)
            fail("Recent Library Finished filter did not keep only the finished EPUB");
          SETTINGS.libraryStatusFilter = CrossPointSettings::LIBRARY_STATUS_IN_PROGRESS;
          activity->simulatorSetView(4, true);
          if (activity->simulatorRowCount() != 0) fail("Recent Library classified an unknown or finished book");
          SETTINGS.libraryStatusFilter = 0;
          activity->simulatorSetView(4, true);
          if (activity->simulatorRowCount() != 18 || !activity->simulatorReadBook(0, book) || book.path != epubPath)
            fail("Recent Library did not restore finished EPUB");
          RECENT_BOOKS.removeByPath(epubPath);
          stats.isCompleted = false;
          if (!stats.save(cachePath)) fail("Cannot restore completed-book fixture");
        }
        for (int i = 0; i < 20; ++i) {
          const std::string path = "/books/recent-smoke-" + std::to_string(i) + ".txt";
          if (!Storage.remove(path.c_str())) fail("Cannot remove recent fixture");
        }
        activity->simulatorRefresh();
        if (activity->simulatorRowCount() != 0) fail("Recent Library did not prune missing books");
        // The builder deliberately retains an unreadable previous index. Remove
        // that fixture before checking a deferred build from a missing index.
        if (!Storage.remove(library::libraryIndexPath())) fail("Cannot remove broken index fixture");
        // Switching to a full-library sort must still build the deferred index.
        activity->simulatorSetView(1, false);
        if (library::libraryIndexNeedsRefresh() || activity->simulatorRowCount() == 0)
          fail("Full Library did not build its deferred index");
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_SERIES_SEARCH")) {
          // beta.3 n° 3: neither title nor author of these two volumes names their series.
          constexpr char VOLUME_1[] = "/books/series-search-a.epub";
          constexpr char VOLUME_2[] = "/books/series-search-b.epub";
          constexpr char VOLUME_4[] = "/books/series-search-c.epub";
          constexpr char VOLUME_4_ANNEX[] = "/books/annex/series-search-d.epub";
          activity->simulatorSetView(1, false, "northern TIDES");
          RecentBook first;
          RecentBook second;
          if (activity->simulatorRowCount() != 4 || !activity->simulatorReadBook(0, first) ||
              !activity->simulatorReadBook(1, second) || first.path != VOLUME_1 || second.path != VOLUME_2)
            fail("Library search did not find the books of a series by its name");
          {
            // EOB-t: the end of volume 2 offers both editions of volume 4, names the missing
            // volume 3, and lists the edition beside volume 2 once, not again as a folder book.
            EndOfBookOptions end(renderer);
            end.loadOnce(VOLUME_2);
            size_t editions = 0;
            for (size_t i = 0; i < end.simulatorSuggestionCount(); ++i) {
              const std::string& path = end.simulatorSuggestionPath(i);
              const std::string& label = end.simulatorSuggestionLabel(i);
              for (size_t j = 0; j < i; ++j) {
                if (end.simulatorSuggestionPath(j) == path) fail("End of book offered %s twice", path.c_str());
              }
              if (path != VOLUME_4 && path != VOLUME_4_ANNEX) continue;
              ++editions;
              if (i >= 2 || label.find("Under Ice") == std::string::npos ||
                  label.find("volume 3 is not on the card") == std::string::npos)
                fail("End of book series row %zu is \"%s\"", i, label.c_str());
            }
            if (editions != 2) fail("End of book offered %zu editions of the next volume, not 2", editions);
          }
          activity->simulatorSetView(1, false, "Northern Tidal");
          if (activity->simulatorRowCount() != 0) fail("Library series search matched a different name");
          RECENT_BOOKS.addOrUpdateBook(VOLUME_2, "Quiet Water", "Ada Smoke", "");
          activity->simulatorSetView(4, true, "Northern");
          if (activity->simulatorRowCount() != 1 || !activity->simulatorReadBook(0, first) || first.path != VOLUME_2)
            fail("Recently opened search did not find a book by its series");
          RECENT_BOOKS.removeByPath(VOLUME_2);
          activity->simulatorSetView(1, false);
          LOG_INF("SMOKE", "Library search by series name passed (all books and Recently opened)");
        }
        SETTINGS.librarySortMethod = 1;
        SETTINGS.librarySortDescending = 0;
        LOG_INF("SMOKE",
                "Recent Library missing/corrupt index, 18-book limit, ordering, search, filters and completion passed");
        queueStep("Library", SmokeStep::Library);
        break;
      }

      case SmokeStep::Library: {
        // Rendering an error screen is not a successful Library smoke test.
        // The script supplies an isolated card with at least one EPUB.
        library::LibraryIndexFile shelf;
        const bool hasFixture = std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK") != nullptr;
        const bool readable = shelf.open(library::libraryIndexPath());
        const bool populated = readable && (!hasFixture || shelf.bookCount() > 0);
        const uint16_t books = shelf.bookCount();
        shelf.close();
        if (!populated) fail("Library did not publish a readable populated index");
        constexpr char REFRESH_FIXTURE[] = "/books/library-refresh-smoke.txt";
        if (library::libraryIndexNeedsRefresh()) fail("Successful Library scan stayed dirty");
        if (libraryRefreshPass == 0) {
          libraryBaselineBooks = books;
          auto* libraryActivity = static_cast<LibraryActivity*>(activityManager.simulatorCurrentActivity());
          const int beforeSelection = libraryActivity->simulatorSelection();
          {
            RenderLock busyRender;
            mappedInputManager.simulatorClearInputFrame();
            mappedInputManager.simulatorInjectRelease(MappedInputManager::Button::Down);
            libraryActivity->loop();
            mappedInputManager.simulatorClearInputFrame();
            mappedInputManager.simulatorInjectRelease(MappedInputManager::Button::Up);
            libraryActivity->loop();
            if (libraryActivity->simulatorPendingInputs() != 2 ||
                libraryActivity->simulatorSelection() != beforeSelection)
              fail("Library did not buffer navigation while rendering");
            mappedInputManager.simulatorClearInputFrame();
            mappedInputManager.simulatorInjectTouchDown(200, 300);
            libraryActivity->loop();
            mappedInputManager.simulatorClearInputFrame();
            mappedInputManager.simulatorInjectTouchMove(200, 100);
            libraryActivity->loop();
            mappedInputManager.simulatorClearInputFrame();
            mappedInputManager.simulatorInjectTouchRelease(200, 100);
            libraryActivity->loop();
            if (libraryActivity->simulatorPendingInputs() != 5)
              fail("Library did not buffer touch press, cancellation and scroll");
          }
          mappedInputManager.simulatorClearInputFrame();
          while (libraryActivity->simulatorPendingInputs()) libraryActivity->loop();
          const int selectionBeforeOverflow = libraryActivity->simulatorSelection();
          {
            RenderLock busyRender;
            for (size_t i = 0; i <= LibraryInputBuffer::CAPACITY; ++i) {
              mappedInputManager.simulatorClearInputFrame();
              mappedInputManager.simulatorInjectRelease(MappedInputManager::Button::Down);
              libraryActivity->loop();
            }
            if (libraryActivity->simulatorPendingInputs() != 1)
              fail("Library overflow did not cancel the partial input sequence");
          }
          mappedInputManager.simulatorClearInputFrame();
          libraryActivity->loop();
          if (libraryActivity->simulatorSelection() != selectionBeforeOverflow)
            fail("Library replayed navigation after input overflow");
          LOG_INF("SMOKE", "Library input buffering during rendering and overflow passed");
          // Deliberately bypass invalidation to prove that a normal return visit
          // reuses the index instead of walking the card again.
          if (!Storage.writeFile(REFRESH_FIXTURE, "Library refresh smoke fixture"))
            fail("Cannot create Library fixture");
        } else if (libraryRefreshPass == 1) {
          if (books != libraryBaselineBooks) fail("Library rescanned an unchanged session");
          library::invalidateLibraryIndex();
        } else if (libraryRefreshPass == 2) {
          if (books != libraryBaselineBooks + 1) fail("Library missed an invalidated addition");
          if (!Storage.remove(REFRESH_FIXTURE)) fail("Cannot delete Library fixture");
          library::invalidateLibraryIndex();
        } else if (books != libraryBaselineBooks) {
          fail("Library missed an invalidated deletion");
        }
        if (libraryRefreshPass++ < 3) {
          activityManager.goToLibrary();
          queueStep("Library cache reuse and invalidation", SmokeStep::Library);
          break;
        }
        LOG_INF("SMOKE", "Library reuse, addition and deletion refresh passed");
        if (mappedInputManager.hasHomeKey()) {
          renderer.setOrientation(GfxRenderer::Orientation::LandscapeCounterClockwise);
        }
        KOREADER_STORE.setCredentials("smoke", "smoke-password");
        activityManager.replaceActivity(std::make_unique<KOReaderSettingsActivity>(renderer, mappedInputManager));
        queueStep("Sync Settings", SmokeStep::StatsUploadEntry);
        break;
      }

      case SmokeStep::StatsUploadEntry:
        inputScript.clear();
        scriptIndex = 0;
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_SYNC_SERVER_CAPTURES")) {
          // Capture-only pass: top of the list, the scrolled sync groups, then a KOSync-only server.
          {
            RenderLock lock;
            captureStatusBarScreen("sync-server-1-top");
          }
          inputCompletionStep = SmokeStep::SyncServerCaptureBottom;
          for (int i = 0; i < 6; ++i) addTap(MappedInputManager::Button::Down);
          inputScript.push_back(render("Sync Server scrolled", 6));
          step = SmokeStep::ReaderInput;
          break;
        }
        inputCompletionStep = SmokeStep::StatsUploadReturn;
        // Sync actions live in File Transfer. With stats and clippings sync off,
        // Sync Books is the last Sync Server row, just above the Nearby rows that
        // end the list.
        activityManager.goToFileTransfer();
        inputScript.push_back(render("File Transfer", 10));
        inputScript.push_back(assertActivity("NetworkModeSelection"));
        for (int i = 0; i < nearbyFileTransferRows() + 1; ++i) {
          addTap(MappedInputManager::Button::Up);
          inputScript.push_back(render("File Transfer row up", 5));
        }
        inputScript.push_back(render("Sync Books selected", 5));
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(assertActivity("StatsUpload"));
        inputScript.push_back(render("Sync Books confirmation", 10));
        addTap(MappedInputManager::Button::Back);  // Opening does not upload.
        inputScript.push_back(assertActivity("Home"));
        step = SmokeStep::ReaderInput;
        break;

      case SmokeStep::SyncServerCaptureBottom: {
        {
          RenderLock lock;
          captureStatusBarScreen("sync-server-2-what-to-sync");
        }
        KOREADER_STORE.setServerUrl("http://kosync.invalid");
        KOREADER_STORE.setServerSupport(SyncServerSupport::UNSUPPORTED);
        activityManager.requestUpdate();
        queueStep("Sync Server progress-only", SmokeStep::SyncServerCaptureUnsupported, 6);
        break;
      }

      case SmokeStep::SyncServerCaptureUnsupported: {
        {
          RenderLock lock;
          captureStatusBarScreen("sync-server-3-progress-only");
        }
        // Reading Stats "This Device" page offers Sync Reading Stats once the server accepts stats.
        GlobalReadingStats device;
        device.totalSessions = 12;
        device.totalReadingSeconds = 3456;
        activityManager.replaceActivity(std::make_unique<BookStatsActivity>(
            renderer, mappedInputManager, "Fixture", std::string{}, BookReadingStats{}, -1.0f, false, 0, device));
        queueStep("Reading stats sync action", SmokeStep::SyncServerCaptureStats, 6);
        break;
      }

      case SmokeStep::SyncServerCaptureStats: {
        {
          RenderLock lock;
          captureStatusBarScreen("sync-server-4-stats-page");
        }
        // File Transfer's Sync Server rows, with stats and clippings sync on.
        KOREADER_STORE.setServerUrl("");
        KOREADER_STORE.setSyncStats(true);
        KOREADER_STORE.setSyncClippings(true);
        SETTINGS.trackReadingStats = 1;
        activityManager.goToFileTransfer();
        inputScript.clear();
        scriptIndex = 0;
        inputCompletionStep = SmokeStep::SyncServerCaptureFileTransfer;
        inputScript.push_back(render("File Transfer", 10));
        // Sync Clippings sits just above the Nearby rows that end the list.
        for (int i = 0; i < nearbyFileTransferRows() + 1; ++i) {
          addTap(MappedInputManager::Button::Up);
          inputScript.push_back(render("File Transfer row up", 5));
        }
        inputScript.push_back(render("File Transfer Sync Server rows", 6));
        step = SmokeStep::ReaderInput;
        break;
      }

      case SmokeStep::SyncServerCaptureFileTransfer: {
        {
          RenderLock lock;
          captureStatusBarScreen("sync-server-5-file-transfer");
        }
        LOG_INF("SMOKE", "Simulator smoke test passed: Sync Server captures");
        std::_Exit(0);
      }

      case SmokeStep::StatsUploadEmptyDone:
        if (std::getenv("ORBITINK_READING_TEST_TWICE") && !secondSyncStarted) {
          // A later sync of the same card: the catch-up is done, so only books
          // changed since (marked pending) are sent.
          secondSyncStarted = true;
          LOG_INF("SMOKE", "Starting second sync");
          if (std::getenv("ORBITINK_READING_TEST_FEED")) {
            // Incremental Sync Folder: the first walk prepared /read, so this run
            // pulls the change feed and pushes only the book marked pending.
            if (std::getenv("ORBITINK_READING_TEST_PROGRESS_SNAPSHOT") &&
                !writeProgressSnapshot("/read/first.epub", "/progress-before-pull.json"))
              fail("Cannot read the progress slot before change-feed pull");
            if (!Storage.writeFile("/second-sync-started", "1")) fail("Cannot mark second sync");
            if (!SyncPending::mark("/read/sub/second.EPUB", SyncPending::PROGRESS_BIT))
              fail("Cannot mark book progress pending");
            // first.epub also gets a pulled change: its pending stats must survive the apply.
            if (!SyncPending::mark("/read/first.epub", SyncPending::STATS_BIT)) fail("Cannot mark book stats pending");
            if (std::getenv("ORBITINK_READING_TEST_PARKED")) {
              // A remote position parked for second.EPUB (further ahead): the push
              // must compare with it (Smart applies it) instead of uploading.
              if (!parkRemoteFixture("/read/sub/second.EPUB")) fail("Cannot park a remote position");
            }
            activityManager.replaceActivity(std::make_unique<StatsUploadActivity>(
                renderer, mappedInputManager, "/read", StatsUploadActivity::Scope::Folder, true));
            inputScript.clear();
            scriptIndex = 0;
            inputCompletionStep = SmokeStep::StatsUploadEmptyDone;
            inputScript.push_back(render("Incremental sync result", 100));
            inputScript.push_back(assertActivity("StatsUpload"));
            step = SmokeStep::ReaderInput;
            break;
          }
          const bool clippingsOnly = std::getenv("ORBITINK_READING_TEST_CLIPPINGS_ONLY");
          if (clippingsOnly) {
            // Save a clipping the way the reader does; the store queues the book itself.
            if (!CLIPPINGS.loadForBook("/read/first.epub", "Fixture", "Writer", "epub") ||
                CLIPPINGS.addClipping(0, 3, 3, 10, 1, 3, 4, "Chapter", UINT16_MAX, "A later clipping", UINT16_MAX,
                                      1234) != ClippingStore::AddResult::Added)
              fail("Cannot add a clipping between syncs");
            CLIPPINGS.unload();
          } else if (const char* changed = std::getenv("ORBITINK_READING_TEST_MARK_PENDING")) {
            if (!SyncPending::mark(changed, SyncPending::STATS_BIT)) fail("Cannot mark book pending");
          }
          const auto scope =
              clippingsOnly ? StatsUploadActivity::Scope::Clippings : StatsUploadActivity::Scope::ReadingStats;
          activityManager.replaceActivity(
              std::make_unique<StatsUploadActivity>(renderer, mappedInputManager, std::string{}, scope, true));
          inputScript.clear();
          scriptIndex = 0;
          inputCompletionStep = SmokeStep::StatsUploadEmptyDone;
          inputScript.push_back(render("Second sync result", 100));
          inputScript.push_back(assertActivity("StatsUpload"));
          step = SmokeStep::ReaderInput;
          break;
        }
        if (std::getenv("ORBITINK_READING_TEST_STATS_ENTRY") && !statsParentHandlerRan)
          fail("Reading Stats parent handler did not run before the sync replaced the stack");
        if (std::getenv("ORBITINK_READING_TEST_PROGRESS_SNAPSHOT") && !writeProgressSnapshot("/read/first.epub"))
          fail("Cannot read the winning saved progress slot");
        LOG_INF("SMOKE", "Stats upload transport smoke passed");
        std::_Exit(0);

      case SmokeStep::KeptPositionDone: {
        if (std::getenv("ORBITINK_READING_TEST_PROGRESS_SNAPSHOT") && !writeProgressSnapshot("/read/first.epub"))
          fail("Cannot read the winning saved progress slot");
        const bool prepared = std::strcmp(std::getenv("ORBITINK_READING_TEST_OPEN_KEPT"), "unprepared") != 0;
        // Offered (and settled either way) only inside a prepared scope.
        if (SyncParked::empty() != prepared) fail("Kept position not settled as expected");
        const char* kept = std::getenv("ORBITINK_READING_TEST_OPEN_KEPT");
        if (std::strcmp(kept, "accept") == 0) {
          auto* reader = dynamic_cast<EpubReaderActivity*>(activityManager.simulatorCurrentActivity());
          if (!reader || !EpubReaderCompletionSmokeTest::logKeptPageShown(*reader))
            fail("Cannot read the page shown after accepting the kept position");
        }
        if (std::strcmp(kept, "decline") == 0 || std::strcmp(kept, "behind") == 0) {
          // Staying here, or being further along already, queues this reader's
          // position for the next sync.
          SyncPending::Cursor cursor;
          std::string path;
          uint8_t mask = 0;
          bool queued = false;
          if (!cursor.begin()) fail("Cannot read pending books");
          while (cursor.next(path, mask) == SyncPending::Cursor::Step::Entry)
            queued |= path == "/read/first.epub" && (mask & SyncPending::PROGRESS_BIT);
          if (!queued) fail("Declined kept position did not queue local progress");
        }
        LOG_INF("SMOKE", "Stats upload transport smoke passed");
        std::_Exit(0);
      }

      case SmokeStep::MatchingChangeDone: {
        const bool changed = std::strcmp(std::getenv("ORBITINK_READING_TEST_MATCHING"), "cancel") != 0;
        SyncScope scope;
        const bool prepared = SyncState::findScope("/read", scope) && scope.prepared && scope.cursor == 5;
        if ((KOREADER_STORE.getMatchMethod() == DocumentMatchMethod::BINARY) != changed)
          fail("Document Matching was not saved as chosen");
        // Changed: ids, kept positions and scope progress start over. Cancelled: untouched.
        if (SyncParked::empty() != changed || (SyncIds::generation() == 0) != changed || prepared == changed)
          fail("Sync state does not match the Document Matching choice");
        LOG_INF("SMOKE", "Stats upload transport smoke passed");
        std::_Exit(0);
      }

      case SmokeStep::StatsUploadReturn:
        KOREADER_STORE.setCredentials("", "");
        LOG_INF("SMOKE", "Sync Books entry and cancellation passed");
        activityManager.goToSettings();
        queueStep(mappedInputManager.hasHomeKey() ? "Settings landscape" : "Settings", SmokeStep::Settings);
        break;

      case SmokeStep::StatusBarEditor: {
        {
          RenderLock lock;
          captureStatusBarScreen("display-editor");
        }
        inputScript = {press(MappedInputManager::Button::Confirm), release(MappedInputManager::Button::Confirm),
                       render("Display status bar picker", 4)};
        scriptIndex = 0;
        inputCompletionStep = SmokeStep::StatusBarPicker;
        step = SmokeStep::ReaderInput;
        break;
      }
      case SmokeStep::StatusBarPicker: {
        RenderLock lock;
        captureStatusBarScreen("display-picker");
        for (const uint8_t theme :
             {smoke_theme::CLASSIC, smoke_theme::MINIMAL, smoke_theme::LYRA, smoke_theme::BOOKORBIT}) {
          setSmokeTheme(theme);
          UITheme::getInstance().reload();
          const auto& metrics = UITheme::getInstance().getMetrics();
          for (unsigned format = 0; format < CrossPointSettings::DATE_FORMAT_COUNT; ++format) {
            SETTINGS.dateFormat = format;
            renderer.clearScreen();
            GUI.drawHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight},
                           tr(STR_SETTINGS_TITLE));
            const auto name = "header-" + std::to_string(theme) + "-date-" + std::to_string(format);
            captureStatusBarScreen(name.c_str());
          }
        }
        LOG_INF("SMOKE", "Simulator smoke test passed: status bar editor, picker and themed date headers");
        std::_Exit(0);
      }

      case SmokeStep::Settings:
        renderer.setOrientation(GfxRenderer::Orientation::Portrait);
        if (!mappedInputManager.hasTouchHardware()) {
          inputScript.clear();
          scriptIndex = 0;
          inputCompletionStep = SmokeStep::SideButtons;
          const auto down = mappedInputManager.menuButton(MappedInputManager::Button::Down);
          const auto up = mappedInputManager.menuButton(MappedInputManager::Button::Up);
          const auto left = mappedInputManager.menuButton(MappedInputManager::Button::Left);
          const auto right = mappedInputManager.menuButton(MappedInputManager::Button::Right);
          addTap(right);
          inputScript.push_back(render("Settings Right selects Reader tab", 3));
          inputScript.push_back(assertSettingsNavigation(1, 0));
          addTap(down);
          inputScript.push_back(render("Settings Down selects first row", 3));
          inputScript.push_back(assertSettingsNavigation(1, 1));
          addTap(left);
          inputScript.push_back(render("Settings Left switches tabs while a row is focused", 3));
          inputScript.push_back(assertSettingsNavigation(0, 1));
          addTap(up);
          inputScript.push_back(render("Settings Up returns to tab band", 3));
          inputScript.push_back(assertSettingsNavigation(0, 0));
          addTap(right);  // Reader tab
          addTap(right);  // Controls tab
          const int controlsCount = static_cast<int>(buildControlsSettingsParentList(getSettingsList()).size());
          for (int i = 0; i < controlsCount; ++i) addTap(down);
          inputScript.push_back(render("Menu navigation last in Controls", 3));
          inputScript.push_back({ScriptActionType::CaptureMenuNavigation, down, "menu-navigation-controls", 0, 0, 0});
          addTap(MappedInputManager::Button::Confirm);
          inputScript.push_back(render("Menu navigation picker", 3));
          inputScript.push_back({ScriptActionType::CaptureMenuNavigation, down, "menu-navigation-picker", 0, 0, 0});
          addTap(MappedInputManager::Button::Right);
          inputScript.push_back(render("Legacy navigation note", 3));
          inputScript.push_back(
              {ScriptActionType::CaptureMenuNavigation, down, "menu-navigation-picker-legacy", 0, 0, 0});
          addTap(MappedInputManager::Button::Confirm);
          inputScript.push_back(render("Classic selected without moving the row", 3));
          inputScript.push_back(
              {ScriptActionType::AssertMenuNavigation, down, nullptr, 0, CrossPointSettings::MENU_NAV_CLASSIC, 0});
          inputScript.push_back(assertSettingsNavigation(2, controlsCount));
          addTap(MappedInputManager::Button::Right);
          inputScript.push_back(assertSettingsNavigation(2, 0));
          addTap(MappedInputManager::Button::Left);
          inputScript.push_back(assertSettingsNavigation(2, controlsCount));
          addTap(MappedInputManager::Button::Down);
          inputScript.push_back(assertSettingsNavigation(2, 0));
          addTap(MappedInputManager::Button::Up);
          inputScript.push_back(assertSettingsNavigation(2, controlsCount));
          addTap(MappedInputManager::Button::Right);
          inputScript.push_back(assertSettingsNavigation(2, 0));
          addTap(MappedInputManager::Button::Right);
          inputScript.push_back(assertSettingsNavigation(2, 1));
          inputScript.push_back(press(MappedInputManager::Button::Right));
          inputScript.push_back({ScriptActionType::WaitForSettingsCategory, down, nullptr, 0, 3, 0});
          inputScript.push_back(release(MappedInputManager::Button::Right));
          inputScript.push_back(assertSettingsNavigation(3, 1));
          inputScript.push_back(press(MappedInputManager::Button::Left));
          inputScript.push_back({ScriptActionType::WaitForSettingsCategory, down, nullptr, 0, 2, 0});
          inputScript.push_back(release(MappedInputManager::Button::Left));
          inputScript.push_back(assertSettingsNavigation(2, 1));
          addTap(MappedInputManager::Button::Left);  // Tab band.
          addTap(MappedInputManager::Button::Left);  // Wrap to Menu navigation.
          addTap(MappedInputManager::Button::Confirm);
          addTap(MappedInputManager::Button::Left);
          addTap(MappedInputManager::Button::Confirm);
          inputScript.push_back(render("Directional restored without moving the row", 3));
          inputScript.push_back(
              {ScriptActionType::AssertMenuNavigation, down, nullptr, 0, CrossPointSettings::MENU_NAV_DIRECTIONAL, 0});
          inputScript.push_back(assertSettingsNavigation(2, controlsCount));
          // Return to the Side Buttons submenu from the last row.
          const auto controls = buildControlsSettingsParentList(getSettingsList());
          const auto sideButtons = std::find_if(controls.begin(), controls.end(), [](const SettingInfo& setting) {
            return setting.action == SettingAction::ControlsSideButtons;
          });
          const int sideButtonsIndex = static_cast<int>(std::distance(controls.begin(), sideButtons));
          for (int i = sideButtonsIndex + 1; i < controlsCount; ++i) addTap(up);
          addTap(MappedInputManager::Button::Confirm);
          inputScript.push_back(render("Side Button Settings", 250));
          step = SmokeStep::ReaderInput;
          break;
        }
        [[fallthrough]];
      case SmokeStep::SideButtons:
        activityManager.replaceActivity(std::make_unique<EpubReaderDrawerActivity>(
            renderer, mappedInputManager, std::shared_ptr<Epub>{}, nullptr, 0.0f, 0, 0, false, false, false, false,
            false, false, false, false, true, true, 0, 0, 5, false));
        queueStep("Reader Menu", SmokeStep::ReaderMenu);
        break;

      case SmokeStep::ReaderMenu:
        activityManager.goToSleep();
        queueStep("Sleep", SmokeStep::Sleep);
        break;

      case SmokeStep::Sleep: {
        const char* bookPath = std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK");
        if (bookPath == nullptr || bookPath[0] == '\0') {
          LOG_INF("SMOKE", "Skipping Reader step; ORBITINK_SIMULATOR_SMOKE_BOOK is not set");
          step = SmokeStep::Reader;
          break;
        }
        if (!Storage.exists(bookPath)) {
          fail("Smoke test book is missing: %s", bookPath);
        }
        if (landscapeReaderRequested()) {
          SETTINGS.orientation = CrossPointSettings::LANDSCAPE_CCW;
          LOG_INF("SMOKE", "Opening smoke reader in landscape");
        }
        activityManager.goToReader(bookPath, true);
        queueStep("Reader", SmokeStep::Reader, 8);
        break;
      }

      case SmokeStep::Reader:
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_READER_TOP_DRAWER")) {
          buildReaderTopDrawerScript();
          step = SmokeStep::ReaderInput;
          break;
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_CLIPPING_SELECTION")) {
          if (ClippingSelectionSmokeTest::tick()) {
            LOG_INF("SMOKE", "Simulator smoke test passed: touch clipping actions");
            std::_Exit(0);
          }
          break;
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_RULED_LINES")) {
          auto* reader = activityManager.simulatorCurrentActivity();
          if (!reader || !reader->isReaderActivity()) fail("Expected a reader page for ruled lines");
          static std::vector<uint8_t> rulePixels;
          static size_t clippingsBefore;
          if (!rulePixels.empty()) {
            RenderLock lock;
            if (CLIPPINGS.clippingCount() != clippingsBefore + 1) fail("Ruled page clipping was not saved");
            const auto* frame = renderer.getFrameBuffer();
            for (size_t i = 0; i < rulePixels.size(); ++i)
              if (frame[i] & rulePixels[i]) fail("Saved clipping erased ruled line pixels");
            captureStatusBarScreen("ruled-lines-after-clipping");
            LOG_INF("SMOKE", "Simulator smoke test passed: ruled lines after clipping");
            std::_Exit(0);
          }
          const auto fontRows = buildReaderFontSettingsList(getSettingsList());
          auto ruled = std::find_if(fontRows.begin(), fontRows.end(),
                                    [](const auto& row) { return row.nameId == StrId::STR_RULED_LINES; });
          if (ruled == fontRows.end() || ruled - fontRows.begin() < 2 ||
              (ruled - 1)->nameId != StrId::STR_GUIDE_READING || (ruled - 2)->nameId != StrId::STR_FOCUS_READING)
            fail("Expected Focus Reading, Guide Dots and Ruled Lines together in Font Options");
          if (!reopenedRuledLayout) {
            {
              RenderLock lock;
              captureStatusBarScreen("ruled-lines-0");
            }
            reopenedRuledLayout = true;
            activityManager.goHome();
            queueStep("Home before enabling ruled lines", SmokeStep::Start, 8);
            break;
          }
          size_t previousInk = 0;
          const auto position = reader->getScreenshotInfo();
          for (uint8_t level = 1; level <= 3; ++level) {
            {
              RenderLock lock;
              SETTINGS.ruledLines = level;
              if (!SETTINGS.saveToFile()) fail("Cannot save ruled lines");
              SETTINGS.ruledLines = 255;
              smokeLoadSettings();
              if (SETTINGS.ruledLines != level) fail("Ruled line setting did not persist");
            }
            if (reader->requestUpdateAndWait() != RequestUpdateResult::Rendered) fail("Reader redraw was rejected");
            RenderLock lock;
            const auto current = reader->getScreenshotInfo();
            if (current.currentPage != position.currentPage || current.totalPages != position.totalPages)
              fail("Changing ruled line shade changed pagination");
            size_t ink = 0;
            for (int y = 0; y < renderer.getScreenHeight(); ++y)
              for (int x = 0; x < renderer.getScreenWidth(); ++x) ink += renderer.isPixelBlack(x, y);
            if (ink <= previousInk) fail("Ruled line shade %u did not add ink", level);
            if (reader->isEpubReaderActivity()) {
              const auto* frame = renderer.getFrameBuffer();
              if (level == 1) rulePixels.assign(frame, frame + renderer.getBufferSize());
              if (level == 3) {
                // Track the extra dots between the light and dark shades on the same layout.
                for (size_t i = 0; i < rulePixels.size(); ++i) rulePixels[i] &= ~frame[i];
              }
            }
            previousInk = ink;
            captureStatusBarScreen(("ruled-lines-" + std::to_string(level)).c_str());
          }
          if (reader->isEpubReaderActivity()) {
            clippingsBefore = CLIPPINGS.clippingCount();
            if (!reader->handleShortcutAction(CrossPointSettings::CREATE_CLIPPING)) fail("Cannot start clipping");
            inputScript = {render("Select text on ruled page", 5), assertActivity("ClipSelection")};
            scriptIndex = 0;
            addTap(MappedInputManager::Button::Confirm);
            addTap(MappedInputManager::Button::Right);
            addTap(MappedInputManager::Button::Confirm);
            // Inspect the normal return from clipping without forcing an extra reader redraw.
            inputScript.push_back(assertActivity("EpubReader"));
            inputCompletionStep = SmokeStep::Reader;
            step = SmokeStep::ReaderInput;
            break;
          }
          LOG_INF("SMOKE", "Simulator smoke test passed: ruled lines");
          std::_Exit(0);
        }
        if (!activityManager.isCurrentActivityNamed("EpubReader")) fail("Completion test requires EPUB reader");
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_READER_STATUS_BARS")) {
          if (!EpubReaderCompletionSmokeTest::statusBarCharacterization(
                  *static_cast<EpubReaderActivity*>(activityManager.simulatorCurrentActivity()),
                  captureStatusBarScreen))
            fail("Reader status bar characterization failed");
          LOG_INF("SMOKE", "Simulator smoke test passed: reader status bars");
          std::_Exit(0);
        }
        if (const char* dump = std::getenv("ORBITINK_SIMULATOR_SMOKE_READER_OPENING")) {
          if (!EpubReaderCompletionSmokeTest::openingCharacterization(
                  *static_cast<EpubReaderActivity*>(activityManager.simulatorCurrentActivity()), captureStatusBarScreen,
                  dump))
            fail("Reader opening characterization failed");
          LOG_INF("SMOKE", "Simulator smoke test passed: reader opening");
          std::_Exit(0);
        }
        if (const char* dump = std::getenv("ORBITINK_SIMULATOR_SMOKE_READER_PRERENDER")) {
          if (!EpubReaderCompletionSmokeTest::prerenderEquivalence(
                  *static_cast<EpubReaderActivity*>(activityManager.simulatorCurrentActivity()), dump))
            fail("Reader prerender equivalence failed");
          LOG_INF("SMOKE", "Simulator smoke test passed: reader prerender");
          std::_Exit(0);
        }
        if (const char* dump = std::getenv("ORBITINK_SIMULATOR_SMOKE_READER_ANCHORS")) {
          if (!EpubReaderCompletionSmokeTest::anchorCharacterization(
                  *static_cast<EpubReaderActivity*>(activityManager.simulatorCurrentActivity()), captureStatusBarScreen,
                  dump))
            fail("Reader anchor characterization failed");
          LOG_INF("SMOKE", "Simulator smoke test passed: reader anchors");
          std::_Exit(0);
        }
        if (const char* dump = std::getenv("ORBITINK_SIMULATOR_SMOKE_READER_POSITIONS")) {
          if (!EpubReaderCompletionSmokeTest::positionCharacterization(
                  *static_cast<EpubReaderActivity*>(activityManager.simulatorCurrentActivity()), captureStatusBarScreen,
                  dump))
            fail("Reader position characterization failed");
          LOG_INF("SMOKE", "Simulator smoke test passed: reader positions");
          std::_Exit(0);
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_UNICODE_SPACES")) {
          RenderLock lock;
          captureStatusBarScreen("unicode-spaces-reader");
          LOG_INF("SMOKE", "Simulator smoke test passed: Unicode spaces and EPUB rendering");
          std::_Exit(0);
        }
        if (!EpubReaderCompletionSmokeTest::run(
                *static_cast<EpubReaderActivity*>(activityManager.simulatorCurrentActivity()),
                captureStatusBarScreen)) {
          fail("EPUB completion shortcut regression");
        }
        queueStep("Completion shortcut returned Home", SmokeStep::CompletionReturnedHome);
        break;

      case SmokeStep::CompletionReturnedHome:
        if (!activityManager.isCurrentActivityNamed("Home")) fail("End-screen forward shortcut did not return Home");
        activityManager.goToReader(std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK"), true);
        queueStep("Reader after completion shortcuts", SmokeStep::CompletionReaderRestored, 8);
        break;

      case SmokeStep::CompletionReaderRestored:
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_LIFECYCLE")) {
          if (!EpubReaderCompletionSmokeTest::openStatusSettings(
                  *static_cast<EpubReaderActivity*>(activityManager.simulatorCurrentActivity())))
            fail("Global status size repaginated reader or missing initial chapter");
          queueStep("Reader status settings", SmokeStep::StatusBarReaderSettings, 4);
          break;
        }
        verifyWakePowerReaderShortcut();
        buildReaderInputScript();
        step = SmokeStep::ReaderInput;
        break;

      case SmokeStep::StatusBarReaderSettings: {
        if (!activityManager.isCurrentActivityNamed("StatusBarSettings")) fail("Reader status settings did not open");
        static constexpr unsigned masks[] = {3, 1, 2, 0, 3, 0};
        {
          RenderLock lock;
          auto top = SETTINGS.topReaderStatusBar;
          auto bottom = SETTINGS.bottomReaderStatusBar;
          top.hidden = masks[statusBarReaderPass] & 1;
          bottom.hidden = masks[statusBarReaderPass] & 2;
          SETTINGS.setReaderStatusBar(ReaderStatusBarPosition::Top, top);
          SETTINGS.setReaderStatusBar(ReaderStatusBarPosition::Bottom, bottom);
          SETTINGS.saveToFile();
        }
        inputScript.clear();
        scriptIndex = 0;
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("Reader after status edit", 16));
        inputScript.push_back(assertActivity("EpubReader"));
        inputCompletionStep = SmokeStep::StatusBarReaderReturned;
        step = SmokeStep::ReaderInput;
        break;
      }
      case SmokeStep::StatusBarReaderReturned: {
        auto& reader = *static_cast<EpubReaderActivity*>(activityManager.simulatorCurrentActivity());
        if (!EpubReaderCompletionSmokeTest::statusSettingsReturned(reader)) fail("EPUB status reflow lost text anchor");
        {
          RenderLock lock;
          captureStatusBarScreen(("epub-status-return-" + std::to_string(statusBarReaderPass)).c_str());
        }
        if (++statusBarReaderPass < 6) {
          if (!EpubReaderCompletionSmokeTest::openStatusSettings(reader)) fail("Repeated reader status edit failed");
          queueStep("Repeated reader status settings", SmokeStep::StatusBarReaderSettings, 4);
        } else {
          LOG_INF("SMOKE", "EPUB repeated hide/show, actual Settings return and text-anchor reflow passed");
          buildReaderInputScript();
          step = SmokeStep::ReaderInput;
        }
        break;
      }

      case SmokeStep::ReaderInput:
        runReaderInputScript();
        break;

      case SmokeStep::FrontlightLayout: {
        // Both scales, all four orientations, and all eight themes, with and
        // without the reader progress row. Exercise both handle swipes and taps.
        if (frontlightLayoutPass == 256) {
          LOG_INF("SMOKE", "Frontlight layout: 256 layout and dismissal combinations passed");
          FrontlightPanelContext context;
          context.activeReaderBook = true;
          activityManager.pushActivity(
              std::make_unique<FrontlightPanelActivity>(renderer, mappedInputManager, std::move(context)));
          inputScript = {render("Frontlight before explicit Home", 4), homeTap(), waitForHomeTapWindow(),
                         render("Frontlight explicit Home", 8), assertActivity("Home")};
          scriptIndex = 0;
          inputCompletionStep = SmokeStep::Done;
          step = SmokeStep::ReaderInput;
          break;
        }
        const unsigned layoutCase = frontlightLayoutPass % 128;
        {
          RenderLock lock;
          SETTINGS.uiScale =
              (layoutCase / 64) ? CrossPointSettings::UI_SCALE_LARGE : CrossPointSettings::UI_SCALE_SMALL;
          setSmokeTheme((layoutCase / 8) % 8);
          renderer.setOrientation(static_cast<GfxRenderer::Orientation>((layoutCase / 2) % 4));
          UITheme::getInstance().reload();
        }
        FrontlightPanelContext context;
        context.activeReaderBook = frontlightLayoutPass % 2;
        if (context.activeReaderBook) {
          context.bookTitle = "Layout fixture";
          context.bookDetails.title = context.bookTitle;
          context.bookDetails.chapter = "Chapter Three: The Storm That Swallowed the Northern Coastline";
          context.bookDetails.chapterPage = 1;
          context.bookDetails.chapterPageCount = 10;
        }
        activityManager.pushActivity(
            std::make_unique<FrontlightPanelActivity>(renderer, mappedInputManager, std::move(context)));
        queueStep("Frontlight layout matrix", SmokeStep::FrontlightLayoutRendered, 4);
        break;
      }

      case SmokeStep::FrontlightLayoutRendered: {
        auto* panel = dynamic_cast<FrontlightPanelActivity*>(activityManager.simulatorCurrentActivity());
        if (!panel) fail("Layout matrix expected frontlight drawer");
        const auto handle = panel->simulatorHandleRect();
        int top, right, bottom, left;
        renderer.getOrientedViewableTRBL(&top, &right, &bottom, &left);
        if (handle.y < top || handle.bottom() > renderer.getScreenHeight() - bottom || handle.x < left ||
            handle.right() > renderer.getScreenWidth() - right || handle.height <= 0 ||
            panel->simulatorContentBottom > panel->simulatorActionBarTop) {
          fail("Frontlight controls overflow in layout matrix case %u", frontlightLayoutPass);
        }
        const bool portrait = !(renderer.getOrientation() == GfxRenderer::Orientation::LandscapeClockwise ||
                                renderer.getOrientation() == GfxRenderer::Orientation::LandscapeCounterClockwise);
        if (frontlightLayoutPass % 2 && portrait && !panel->simulatorShowsChapterLine()) {
          fail("Frontlight chapter line dropped in portrait layout matrix case %u", frontlightLayoutPass);
        }
        if (const char* outputDir = std::getenv("ORBITINK_SIMULATOR_SMOKE_FRONTLIGHT_CAPTURES")) {
          const auto path = std::filesystem::path(outputDir) / (std::to_string(frontlightLayoutPass) + ".pgm");
          FILE* image = std::fopen(path.c_str(), "wb");
          if (!image) fail("Cannot create frontlight layout capture");
          RenderLock lock;
          const int width = renderer.getScreenWidth();
          const int height = renderer.getScreenHeight();
          std::fprintf(image, "P5\n%d %d\n255\n", width, height);
          for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) std::fputc(renderer.isPixelBlack(x, y) ? 0 : 255, image);
          }
          std::fclose(image);
        }
        const int x = handle.x + handle.width / 2;
        const int y = handle.y + handle.height / 2;
        if (frontlightLayoutPass < 128) {
          const int endY = std::max(0, y - renderer.getScreenHeight() / 3);
          inputScript = {touchDown(x, y), touchMove(x, endY), touchRelease(x, endY),
                         render("Frontlight closed by handle swipe", 4), assertActivity("EpubReader")};
        } else {
          inputScript = {touchFrontlightClose(), render("Frontlight closed by its button or handle", 4),
                         assertActivity("EpubReader")};
        }
        scriptIndex = 0;
        ++frontlightLayoutPass;
        inputCompletionStep = SmokeStep::FrontlightLayout;
        step = SmokeStep::ReaderInput;
        break;
      }

      case SmokeStep::ThemeHome: {
        if (activityManager.getCurrentBookPath() != homeThemeBookPath) fail("Theme switch lost the selected book");
        const int width = renderer.getScreenWidth();
        const int height = renderer.getScreenHeight();
        inputScript = {touchDown(width / 2, 8),
                       touchMove(width / 2, height / 4),
                       touchRelease(width / 2, height / 4),
                       render("Home frontlight drawer", 4),
                       assertActivity("FrontlightPanel"),
                       {ScriptActionType::OpenFrontlightSettings, MappedInputManager::Button::Back, nullptr, 0, 0, 0},
                       render("Home drawer Settings", 4),
                       assertActivity("Settings")};
        scriptIndex = 0;
        inputCompletionStep = SmokeStep::ThemeSettings;
        step = SmokeStep::ReaderInput;
        break;
      }

      case SmokeStep::ThemeSettings: {
        // Removed themes' passes now use the remaining ones; passes 8 and 9 still
        // change the UI scale and the status size.
        static constexpr uint8_t themes[] = {smoke_theme::MINIMAL, smoke_theme::BOOKORBIT, smoke_theme::MINIMAL,
                                             smoke_theme::LYRA,    smoke_theme::CLASSIC,   smoke_theme::LYRA,
                                             smoke_theme::MINIMAL, smoke_theme::LYRA,      smoke_theme::LYRA,
                                             smoke_theme::LYRA,    smoke_theme::BOOKORBIT};
        // Change the global values while the real Settings child is open, then
        // return through its real drawer callback. Compare with a fresh Home.
        // Both Home renders show the clock: pin it until ThemeFresh has compared them.
        SimulatorWallClock::freeze();
        {
          RenderLock lock;
          setSmokeTheme(themes[homeThemePass]);
          if (homeThemePass == 8) SETTINGS.uiScale = CrossPointSettings::UI_SCALE_LARGE;
          if (homeThemePass == 9) SETTINGS.displayStatusBarTextSize = 2;
          UITheme::getInstance().reload();
        }
        inputScript = {press(MappedInputManager::Button::Back), release(MappedInputManager::Button::Back),
                       render("Home after drawer Settings", 8), assertActivity("Home")};
        scriptIndex = 0;
        inputCompletionStep = SmokeStep::ThemeReturned;
        step = SmokeStep::ReaderInput;
        break;
      }

      case SmokeStep::ThemeReturned: {
        if (activityManager.getCurrentBookPath() != homeThemeBookPath) fail("Theme switch lost the selected book");
        {
          RenderLock lock;
          homeThemeScreenHash = hashBytes(renderer.getFrameBuffer(), renderer.getBufferSize());
          homeThemeScreen.assign(renderer.getFrameBuffer(), renderer.getFrameBuffer() + renderer.getBufferSize());
          captureStatusBarScreen(("home-theme-size-pass-" + std::to_string(homeThemePass)).c_str());
        }
        activityManager.replaceActivity(std::make_unique<HomeActivity>(renderer, mappedInputManager, HomeMenuItem::NONE,
                                                                       HalDisplay::FAST_REFRESH, homeThemeBookPath));
        queueStep("Fresh Home reference", SmokeStep::ThemeFresh, 8);
        break;
      }

      case SmokeStep::ThemeFresh: {
        {
          RenderLock lock;
          if (hashBytes(renderer.getFrameBuffer(), renderer.getBufferSize()) != homeThemeScreenHash) {
            // Say where the two frames differ (panel bytes, before rotation), and keep the fresh one.
            const uint8_t* frame = renderer.getFrameBuffer();
            const int rowBytes = renderer.getDisplayWidthBytes();
            int minRow = INT32_MAX, maxRow = -1, minCol = INT32_MAX, maxCol = -1;
            for (size_t i = 0; i < homeThemeScreen.size() && i < renderer.getBufferSize(); i++) {
              if (frame[i] == homeThemeScreen[i]) continue;
              const int row = static_cast<int>(i) / rowBytes;
              const int col = static_cast<int>(i) % rowBytes;
              minRow = std::min(minRow, row);
              maxRow = std::max(maxRow, row);
              minCol = std::min(minCol, col * 8);
              maxCol = std::max(maxCol, col * 8 + 7);
            }
            LOG_ERR("SMOKE", "Home frames differ in panel rows %d-%d, columns %d-%d", minRow, maxRow, minCol, maxCol);
            captureStatusBarScreen(("home-theme-fresh-pass-" + std::to_string(homeThemePass)).c_str());
            fail("Home after drawer theme change differs from fresh Home (pass %u)", homeThemePass);
          }
        }
        SimulatorWallClock::thaw();
        LOG_INF("SMOKE", "Home theme/scale/status-size return matches fresh render (pass %u)", homeThemePass);
        if (++homeThemePass == 11) {
          LOG_INF("SMOKE", "Simulator smoke test passed");
          std::_Exit(0);
        }
        step = SmokeStep::ThemeHome;
        break;
      }

      case SmokeStep::Done:
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_APP_NOTES")) {
          RenderLock lock;
          captureStatusBarScreen("short-note-popup");
        }
        LOG_INF("SMOKE", "Simulator smoke test passed");
        std::_Exit(0);
    }
  }

  static ScriptAction assertReaderMenu(const ReaderDrawerTab tab, const ReaderDrawerPane pane, const int selected) {
    return {ScriptActionType::AssertReaderMenu,
            MappedInputManager::Button::Back,
            nullptr,
            selected,
            static_cast<int>(tab),
            static_cast<int>(pane)};
  }

  static ScriptAction assertSettingsNavigation(const int category, const int selected) {
    return {
        ScriptActionType::AssertSettingsNavigation, MappedInputManager::Button::Back, nullptr, 0, category, selected};
  }

  static ScriptAction press(MappedInputManager::Button button) {
    return {ScriptActionType::Press, button, nullptr, 0, 0, 0};
  }

  static ScriptAction release(MappedInputManager::Button button) {
    return {ScriptActionType::Release, button, nullptr, 0, 0, 0};
  }

  static ScriptAction homeTap() {
    return {ScriptActionType::HomeTap, MappedInputManager::Button::Back, nullptr, 0, 0, 0};
  }

  // main.cpp holds a Home tap for 300 ms to tell it from a double tap: a
  // second tap inside that window is a double tap, and a single-tap action only
  // runs once the window has passed. Wait it out before the next tap or check.
  static ScriptAction waitForHomeTapWindow() {
    return {ScriptActionType::WaitForHomeTapWindow, MappedInputManager::Button::Back, nullptr, 0, 0, 0};
  }

  static ScriptAction homeLongPress() {
    return {ScriptActionType::HomeLongPress, MappedInputManager::Button::Back, nullptr, 0, 0, 0};
  }

  static ScriptAction configureHomeButtonPowerLock() {
    return {ScriptActionType::ConfigureHomeButtonPowerLock, MappedInputManager::Button::Power, nullptr, 0, 0, 0};
  }

  static ScriptAction waitForPowerLongPress() {
    return {ScriptActionType::WaitForPowerLongPress, MappedInputManager::Button::Power, nullptr, 0, 0, 0};
  }

  static ScriptAction assertHomeButtonDisabled() {
    return {ScriptActionType::AssertHomeButtonDisabled, MappedInputManager::Button::Power, nullptr, 0, 0, 0};
  }

  static ScriptAction assertHomeButtonEnabled() {
    return {ScriptActionType::AssertHomeButtonEnabled, MappedInputManager::Button::Power, nullptr, 0, 0, 0};
  }

  static ScriptAction assertTouchscreenDisabled() {
    return {ScriptActionType::AssertTouchscreenDisabled, MappedInputManager::Button::Back, nullptr, 0, 0, 0};
  }

  static ScriptAction assertTouchscreenEnabled() {
    return {ScriptActionType::AssertTouchscreenEnabled, MappedInputManager::Button::Back, nullptr, 0, 0, 0};
  }

  static ScriptAction assertTtfProfileNative() {
    return {ScriptActionType::AssertTtfProfileNative, MappedInputManager::Button::Back, nullptr, 0, 0, 0};
  }

  static ScriptAction openSmokeBook() {
    return {ScriptActionType::OpenSmokeBook, MappedInputManager::Button::Back, nullptr, 0, 0, 0};
  }

  static ScriptAction disableReaderTouch() {
    return {ScriptActionType::DisableReaderTouch, MappedInputManager::Button::Back, nullptr, 0, 0, 0};
  }

  static ScriptAction enableReaderTouch() {
    return {ScriptActionType::EnableReaderTouch, MappedInputManager::Button::Back, nullptr, 0, 0, 0};
  }

  static ScriptAction render(const char* label, int framesToSettle = 3) {
    return {ScriptActionType::Render, MappedInputManager::Button::Back, label, framesToSettle, 0, 0};
  }

  static ScriptAction assertActivity(const char* name) {
    return {ScriptActionType::AssertActivity, MappedInputManager::Button::Back, name, 0, 0, 0};
  }

  static ScriptAction touchDown(const int x, const int y) {
    return {ScriptActionType::TouchDown, MappedInputManager::Button::Back, nullptr, 0, x, y};
  }
  // Taps a reader drawer row where the device actually drew it (row pitch differs per device).
  static ScriptAction touchDrawerRowDown(const ReaderDrawerCatalogItem row) {
    return {
        ScriptActionType::TouchDrawerRowDown, MappedInputManager::Button::Back, nullptr, 0, static_cast<int>(row), 0};
  }
  static ScriptAction assertReaderMenuPane(const ReaderDrawerPane pane) {
    return {ScriptActionType::AssertReaderMenuPane,
            MappedInputManager::Button::Back,
            nullptr,
            0,
            static_cast<int>(pane),
            0};
  }
  static ScriptAction touchDrawerRowRelease() {
    return {ScriptActionType::TouchDrawerRowRelease, MappedInputManager::Button::Back, nullptr, 0, 0, 0};
  }
  static ScriptAction touchDrawerHandle() {
    return {ScriptActionType::TouchDrawerHandle, MappedInputManager::Button::Back, nullptr, 0, 0, 0};
  }
  static ScriptAction touchFrontlightClose() {
    return {ScriptActionType::TouchFrontlightClose, MappedInputManager::Button::Back, nullptr, 0, 0, 0};
  }
  static ScriptAction touchFrontlightQuickAction(const int index) {
    return {ScriptActionType::TouchFrontlightQuickAction, MappedInputManager::Button::Back, nullptr, 0, index, 0};
  }
  static ScriptAction touchMove(const int x, const int y) {
    return {ScriptActionType::TouchMove, MappedInputManager::Button::Back, nullptr, 0, x, y};
  }
  static ScriptAction touchRelease(const int x, const int y) {
    return {ScriptActionType::TouchRelease, MappedInputManager::Button::Back, nullptr, 0, x, y};
  }
  // A finger held on the current list's row `row` (File Browser entry or Library book row)
  // past the long-press threshold, then lifted; the row's menu must open without a focus ring.
  void addListRowLongPress(const int row) {
    inputScript.push_back({ScriptActionType::TouchListRowDown, MappedInputManager::Button::Back, nullptr, 0, row, 0});
    inputScript.push_back({ScriptActionType::WaitForListRowHold, MappedInputManager::Button::Back, nullptr, 0, 700, 0});
    inputScript.push_back({ScriptActionType::TouchListRowRelease, MappedInputManager::Button::Back, nullptr, 0, 0, 0});
  }
  static ScriptAction assertListLongPressMenu() {
    return {ScriptActionType::AssertListLongPressMenu, MappedInputManager::Button::Back, nullptr, 0, 0, 0};
  }

  void addTap(MappedInputManager::Button button) {
    inputScript.push_back(press(button));
    inputScript.push_back(release(button));
  }

  // File Transfer ends with Receive Nearby Book, plus Nearby Stats Sync when reading stats are tracked.
  static int nearbyFileTransferRows() { return SETTINGS.shouldTrackReadingStats() ? 2 : 1; }

  unsigned statusBarReaderPass = 0;

  void buildReaderTopDrawerScript() {
    if (!mappedInputManager.hasTouchHardware()) fail("Reader drawers require touch hardware");
    inputScript.clear();
    scriptIndex = 0;
    inputCompletionStep = SmokeStep::Done;
    const int width = renderer.getScreenWidth();
    const int height = renderer.getScreenHeight();
    const auto swipe = [&](const int startY, const int endY) {
      inputScript.push_back(touchDown(width / 2, startY));
      inputScript.push_back(touchMove(width / 2, endY));
      inputScript.push_back(touchRelease(width / 2, endY));
      inputScript.push_back(render("Reader drawer swipe", 4));
    };
    inputScript.push_back(assertActivity("EpubReader"));
    swipe(height / 3, height * 2 / 3);
    inputScript.push_back(assertActivity("FrontlightPanel"));
    inputScript.push_back(
        {ScriptActionType::CaptureMenuNavigation, MappedInputManager::Button::Down, "reader-top-drawer", 0, 0, 0});
    inputScript.push_back(touchDown(width / 2, height - 40));
    inputScript.push_back(touchRelease(width / 2, height - 40));
    inputScript.push_back(render("Reader after top drawer dismissal", 4));
    inputScript.push_back(assertActivity("EpubReader"));
    swipe(height * 2 / 3, height / 3);
    inputScript.push_back(assertActivity("EpubReaderDrawer"));
    addTap(MappedInputManager::Button::Back);
    inputScript.push_back(render("Reader after bottom drawer dismissal", 4));
    inputScript.push_back(assertActivity("EpubReader"));
    swipe(height / 3, height * 2 / 3);
    inputScript.push_back(assertActivity("FrontlightPanel"));
    inputScript.push_back(
        {ScriptActionType::TouchReaderTopDrawerHome, MappedInputManager::Button::Back, nullptr, 0, 0, 0});
    inputScript.push_back(render("Home from top drawer header", 8));
    inputScript.push_back(assertActivity("Home"));
  }

  void buildHomeSwipeScript() {
    if (!mappedInputManager.hasTouchHardware()) fail("Home swipe checks require a touch simulator");
    inputScript.clear();
    scriptIndex = 0;
    inputCompletionStep = SmokeStep::Done;
    const int width = renderer.getScreenWidth();
    const int height = renderer.getScreenHeight();
    const auto swipe = [&](int startY, int endY) {
      inputScript.push_back(touchDown(width / 2, startY));
      inputScript.push_back(touchMove(width / 2, endY));
      inputScript.push_back(touchRelease(width / 2, endY));
      inputScript.push_back(render("Home swipe result", 4));
    };
    // Back must win over row-reveal gestures, including in empty folders and pickers.
    if (!Storage.mkdir("/books/back-swipe/empty", true)) fail("Failed to create browser Back swipe fixture");
    const auto openBrowser = [&](const char* path, FileBrowserActivity::Mode mode) {
      inputScript.push_back({ScriptActionType::OpenBackSwipeBrowser, MappedInputManager::Button::Back, path, 0,
                             static_cast<int>(mode), 0});
      inputScript.push_back(render("Browser before back swipe", 4));
    };
    const auto checkBrowser = [&](const char* path, bool revealed = false) {
      inputScript.push_back(
          {ScriptActionType::AssertBackSwipeBrowser, MappedInputManager::Button::Back, path, 0, revealed ? 1 : 0, 0});
    };
    const auto horizontalSwipe = [&](int startX, int endX, int y) {
      inputScript.push_back(touchDown(startX, y));
      inputScript.push_back(touchMove(endX, y));
      inputScript.push_back(touchRelease(endX, y));
      inputScript.push_back(render("Browser after horizontal swipe", 4));
    };
    for (const auto mode : {FileBrowserActivity::Mode::Books, FileBrowserActivity::Mode::PickFirmware,
                            FileBrowserActivity::Mode::PickDirectory}) {
      openBrowser("/books/back-swipe/empty", mode);
      horizontalSwipe(8, width / 2, height / 2);
      checkBrowser("/books/back-swipe");
      horizontalSwipe(8, width / 2, height / 2);
      checkBrowser("/books");
      openBrowser("/", mode);
      horizontalSwipe(8, width / 2, height / 2);
      inputScript.push_back(assertActivity("Home"));
    }
    openBrowser("/books/back-swipe", FileBrowserActivity::Mode::Books);
    const int rowY = TouchHeaderBackButton::contentTop(renderer, mappedInputManager) +
                     UITheme::getInstance().getMetrics().verticalSpacing + 24;
    horizontalSwipe(width / 3, width * 3 / 4, rowY);
    checkBrowser("/books/back-swipe");  // Ordinary right swipe only closes a reveal.
    horizontalSwipe(width * 3 / 4, width / 3, rowY);
    checkBrowser("/books/back-swipe", true);
    horizontalSwipe(width / 3, width * 3 / 4, rowY);
    checkBrowser("/books/back-swipe");
    horizontalSwipe(width * 3 / 4, width / 3, rowY);
    checkBrowser("/books/back-swipe", true);
    horizontalSwipe(width / 8, width / 2, rowY);
    checkBrowser("/books");  // Edge Back navigates even while a delete action is revealed.
    const char* screens[] = {"Settings",     "FileBrowser",       "About",
                             "ReleaseNotes", "StatusBarSettings", "FileBrowserSettings"};
    for (int screen = 0; screen < 6; ++screen) {
      if (screen >= 4) {
        inputScript.push_back(
            {ScriptActionType::OpenHomeSwipeScreen, MappedInputManager::Button::Back, nullptr, 0, screen - 4, 0});
        inputScript.push_back(render("Nested settings parent", 4));
      }
      inputScript.push_back(
          {ScriptActionType::OpenHomeSwipeScreen, MappedInputManager::Button::Back, nullptr, 0, screen, 0});
      inputScript.push_back(render("Non-reader Home swipe screen", 4));
      inputScript.push_back(assertActivity(screens[screen]));
      swipe(height * 3 / 4, height / 3);
      inputScript.push_back(assertActivity(screens[screen]));
      swipe(height / 3, height * 3 / 4);
      inputScript.push_back(assertActivity(screens[screen]));
      swipe(height - 8, height * 2 / 3);
      // Release Notes reserves vertical swipes for paging, including its bottom actions.
      inputScript.push_back(assertActivity(screen == 3 ? "ReleaseNotes" : "Home"));
    }
    if (!Storage.writeFile("/books/home-swipe.txt", "TXT bottom-edge Home swipe regression.\n"))
      fail("Failed to write TXT Home swipe fixture");
    inputScript.push_back({ScriptActionType::OpenHomeSwipeScreen, MappedInputManager::Button::Back, nullptr, 0, 6, 0});
    inputScript.push_back(render("TXT before Home swipe regression", 12));
    inputScript.push_back(assertActivity("TxtReader"));
    addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(render("TXT without sharing popup", 4));
    inputScript.push_back(assertActivity("TxtReader"));
    swipe(height * 3 / 4, height / 3);
    inputScript.push_back(assertActivity("TxtReader"));
    swipe(height - 8, height * 2 / 3);
    inputScript.push_back(assertActivity("Home"));
    inputScript.push_back(openSmokeBook());
    inputScript.push_back(render("Reader before Home swipe regression", 12));
    inputScript.push_back(assertActivity("EpubReader"));
    swipe(height - 8, height * 2 / 3);
    inputScript.push_back(assertActivity("EpubReaderDrawer"));
  }

  void buildReaderInputScript() {
    inputScript.clear();
    scriptIndex = 0;
    inputCompletionStep = SmokeStep::Done;

    int currentFontIndex = SETTINGS.fontFamily;
    std::vector<uint8_t> currentFontSizes(std::begin(BUILTIN_READER_FONT_SIZES), std::end(BUILTIN_READER_FONT_SIZES));
    if (SETTINGS.sdFontFamilyName[0] != '\0') {
      sdFontSystem.ensureRegistry();
      const auto& families = sdFontSystem.registry().getFamilies();
      for (size_t i = 0; i < families.size(); ++i) {
        if (families[i].name != SETTINGS.sdFontFamilyName) continue;
        currentFontIndex = CrossPointSettings::BUILTIN_FONT_COUNT + static_cast<int>(i);
        currentFontSizes = families[i].availableSizes();
        break;
      }
    }
    const auto sizeIt = std::find(currentFontSizes.begin(), currentFontSizes.end(), SETTINGS.readerFontPointSize);
    const int currentSizeIndex = sizeIt == currentFontSizes.end() ? 0 : std::distance(currentFontSizes.begin(), sizeIt);
    inputScript.push_back(
        {ScriptActionType::ConfigureChapterShortcuts, MappedInputManager::Button::Power, nullptr, 0, 0, 0});
    addTap(MappedInputManager::Button::Power);
    inputScript.push_back(render("Select Chapter from short Power", 4));
    inputScript.push_back(
        {ScriptActionType::AssertActivity, MappedInputManager::Button::Back, "EpubReaderChapterSelection", 0, 0, 0});
    addTap(MappedInputManager::Button::Back);
    inputScript.push_back(render("Reader after cancelling chapter selection", 4));
    inputScript.push_back(press(MappedInputManager::Button::Power));
    inputScript.push_back(waitForPowerLongPress());
    inputScript.push_back(render("Select Chapter from long Power", 4));
    inputScript.push_back(release(MappedInputManager::Button::Power));
    inputScript.push_back(render("Chapter selection after Power release", 4));
    inputScript.push_back(
        {ScriptActionType::AssertActivity, MappedInputManager::Button::Back, "EpubReaderChapterSelection", 0, 0, 0});
    addTap(MappedInputManager::Button::Back);
    inputScript.push_back(render("Reader after long Power chapter shortcut", 4));
    inputScript.push_back(press(MappedInputManager::Button::Confirm));
    inputScript.push_back(
        {ScriptActionType::WaitForMenuLongPress, MappedInputManager::Button::Confirm, nullptr, 0, 0, 0});
    inputScript.push_back(render("Select Chapter from long Menu", 4));
    inputScript.push_back(release(MappedInputManager::Button::Confirm));
    inputScript.push_back(render("Chapter selection after Menu release", 4));
    inputScript.push_back(
        {ScriptActionType::AssertActivity, MappedInputManager::Button::Back, "EpubReaderChapterSelection", 0, 0, 0});
    addTap(MappedInputManager::Button::Back);
    inputScript.push_back(render("Reader after long Menu chapter shortcut", 4));
    if (mappedInputManager.hasHomeKey()) {
      for (const auto action : {ScriptActionType::HomeTap, ScriptActionType::HomeLongPress}) {
        inputScript.push_back({action, MappedInputManager::Button::Power, nullptr, 0, 0, 0});
        // The double tap is set to Ignore here: a tap acts before the 300 ms a second one has.
        const int limitMs = action == ScriptActionType::HomeTap ? 300 : 0;
        inputScript.push_back(
            {ScriptActionType::WaitForChapterSelection, MappedInputManager::Button::Power, nullptr, limitMs, 0, 0});
        inputScript.push_back(render("Select Chapter from Home key", 8));
        inputScript.push_back(assertActivity("EpubReaderChapterSelection"));
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("Reader after Home chapter shortcut", 4));
        inputScript.push_back(assertActivity("EpubReader"));
      }
      inputScript.push_back(
          {ScriptActionType::ConfigureChapterHomeDoubleTap, MappedInputManager::Button::Power, nullptr, 0, 0, 0});
      inputScript.push_back({ScriptActionType::HomeTap, MappedInputManager::Button::Power, nullptr, 0, 0, 0});
      inputScript.push_back({ScriptActionType::HomeTap, MappedInputManager::Button::Power, nullptr, 0, 0, 0});
      inputScript.push_back(
          {ScriptActionType::WaitForChapterSelection, MappedInputManager::Button::Power, nullptr, 0, 0, 0});
      inputScript.push_back(render("Select Chapter from Home double tap", 4));
      inputScript.push_back(assertActivity("EpubReaderChapterSelection"));
      addTap(MappedInputManager::Button::Back);
      inputScript.push_back(render("Reader after Home double tap chapter shortcut", 4));
      inputScript.push_back(assertActivity("EpubReader"));
    }
    inputScript.push_back(
        {ScriptActionType::RestoreChapterShortcuts, MappedInputManager::Button::Power, nullptr, 0, 0, 0});

    const int turns = pageTurnCount();
    if (mappedInputManager.hasTouch()) {
      const int width = renderer.getScreenWidth();
      const int height = renderer.getScreenHeight();
      if (width <= 0 || height <= 0) fail("Touch smoke test has invalid screen dimensions");
      LOG_INF("SMOKE", "Running touch reader input script with %d page turn(s)", turns);
      const int tabY = height - 28;
      for (int i = 0; i < turns; ++i) {
        inputScript.push_back(touchDown(width * 5 / 6, height / 2));
        inputScript.push_back(touchRelease(width * 5 / 6, height / 2));
        inputScript.push_back(render("Reader after touch page forward", 4));
      }

      // Exercise the TTF edit path that replaces the active scalable font IDs:
      // Auto -> Native, switch tabs, then return to the current page.
      if (SETTINGS.sdFontFamilyName[0] != '\0' && sdFontSystem.isScalableFamily(SETTINGS.sdFontFamilyName)) {
        inputScript.push_back(touchDown(width / 2, height - 8));
        inputScript.push_back(touchMove(width / 2, height * 3 / 4));
        inputScript.push_back(touchRelease(width / 2, height * 3 / 4));
        inputScript.push_back(render("Reader Menu opened for TTF Native transition", 4));
        inputScript.push_back(assertActivity("EpubReaderDrawer"));
        inputScript.push_back(touchDown(width / (static_cast<int>(READER_DRAWER_TAB_COUNT) * 2), tabY));
        inputScript.push_back(touchRelease(width / (static_cast<int>(READER_DRAWER_TAB_COUNT) * 2), tabY));
        addTap(MappedInputManager::Button::Confirm);
        addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("TTF Rendering opened in reader drawer", 4));
        inputScript.push_back(assertActivity("EpubReaderDrawer"));
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("TTF Hinting choices opened in reader drawer", 3));
        const int currentHinting = TTF_RENDER_PROFILES.profileFor(SETTINGS.sdFontFamilyName).hinting;
        inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Font, ReaderDrawerPane::EnumOptions, currentHinting));
        const auto hintingDirection = mappedInputManager.menuButton(
            currentHinting > 1 ? MappedInputManager::Button::Up : MappedInputManager::Button::Down);
        for (int i = 0; i < std::abs(currentHinting - 1); ++i) addTap(hintingDirection);
        addTap(MappedInputManager::Button::Confirm);
        inputScript.push_back(render("TTF Native hinting selected", 4));
        inputScript.push_back(assertTtfProfileNative());
        inputScript.push_back(touchDown(width / 2, tabY));
        inputScript.push_back(touchRelease(width / 2, tabY));
        inputScript.push_back(render("Reader Menu tab changed after TTF Native selection", 5));
        inputScript.push_back(assertActivity("EpubReaderDrawer"));
        addTap(MappedInputManager::Button::Back);
        inputScript.push_back(render("Reader restored after TTF Native selection", 10));
        inputScript.push_back(assertActivity("EpubReader"));
        addTap(MappedInputManager::Button::PageForward);
        inputScript.push_back(render("Reader page turn after TTF Native selection", 5));
      }

      if (mappedInputManager.hasHomeKey()) {
        // Reader long-Power actions fire at the hold threshold. Their release
        // must not reach main.cpp's global shortcut route and run the same
        // action again. Repeat the gesture to verify the consumed release does
        // not leave the next one latched.
        inputScript.push_back(configureHomeButtonPowerLock());
        inputScript.push_back(press(MappedInputManager::Button::Power));
        inputScript.push_back(waitForPowerLongPress());
        inputScript.push_back(assertHomeButtonDisabled());
        inputScript.push_back(release(MappedInputManager::Button::Power));
        inputScript.push_back(assertHomeButtonDisabled());
        inputScript.push_back(press(MappedInputManager::Button::Power));
        inputScript.push_back(waitForPowerLongPress());
        inputScript.push_back(assertHomeButtonEnabled());
        inputScript.push_back(release(MappedInputManager::Button::Power));
        inputScript.push_back(assertHomeButtonEnabled());

        // X4 Pro reserves the top-edge swipe for its frontlight overlay and
        // moves the reader menu to the bottom edge.
        inputScript.push_back(touchDown(width / 2, 8));
        inputScript.push_back(touchMove(width / 2, height / 4));
        inputScript.push_back(touchRelease(width / 2, height / 4));
        inputScript.push_back(render("Frontlight Panel opened from touch gesture", 4));
        inputScript.push_back(assertActivity("FrontlightPanel"));
        const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInputManager);
        inputScript.push_back(touchDown(header.x + header.width - 32, header.y + header.height / 2));
        inputScript.push_back(touchRelease(header.x + header.width - 32, header.y + header.height / 2));
        inputScript.push_back(render("Home opened by Frontlight Panel Home button", 4));
        inputScript.push_back(assertActivity("Home"));
        inputScript.push_back(openSmokeBook());
        inputScript.push_back(render("Reader reopened after Frontlight Panel Home button", 8));
        inputScript.push_back(assertActivity("EpubReader"));
        inputScript.push_back(touchDown(width / 2, 8));
        inputScript.push_back(touchMove(width / 2, height / 4));
        inputScript.push_back(touchRelease(width / 2, height / 4));
        inputScript.push_back(render("Frontlight Panel reopened after Home button", 4));
        inputScript.push_back(assertActivity("FrontlightPanel"));
        inputScript.push_back(touchDown(20, height / 3));
        inputScript.push_back(touchMove(20, 8));
        inputScript.push_back(touchRelease(20, 8));
        inputScript.push_back(render("Frontlight Panel remains open after in-drawer swipe up", 4));
        inputScript.push_back(assertActivity("FrontlightPanel"));
        // Use the rendered handle: its position follows the global status text size.
        inputScript.push_back(touchDrawerHandle());
        inputScript.push_back(touchMove(width / 2, 8));
        inputScript.push_back(touchRelease(width / 2, 8));
        inputScript.push_back(render("Reader restored after Frontlight Panel handle drag up", 4));
        inputScript.push_back(assertActivity("EpubReader"));
        inputScript.push_back(touchDown(width / 2, 8));
        inputScript.push_back(touchMove(width / 2, height / 4));
        inputScript.push_back(touchRelease(width / 2, height / 4));
        inputScript.push_back(render("Frontlight Panel reopened from touch gesture", 4));
        inputScript.push_back(assertActivity("FrontlightPanel"));
        // The fourth action-bar slot opens Global Settings through the real
        // FrontlightPanelActivity callback path.
        inputScript.push_back(touchFrontlightQuickAction(3));
        inputScript.push_back(render("Global Settings opened from Frontlight Panel", 4));
        inputScript.push_back(assertActivity("Settings"));
        inputScript.push_back(touchDown(width / 2, height * 3 / 4));
        inputScript.push_back(touchMove(width / 2, height / 2));
        inputScript.push_back(touchRelease(width / 2, height / 2));
        inputScript.push_back(render("Global Settings remains open after interior swipe up", 4));
        inputScript.push_back(assertActivity("Settings"));
        inputScript.push_back(touchDown(width / 2, height - 8));
        inputScript.push_back(touchMove(width / 2, height * 3 / 4));
        inputScript.push_back(touchRelease(width / 2, height * 3 / 4));
        inputScript.push_back(render("Reader restored after Settings bottom-edge swipe", 4));
        inputScript.push_back(assertActivity("EpubReader"));
        inputScript.push_back(touchDown(width / 2, 8));
        inputScript.push_back(touchMove(width / 2, height / 4));
        inputScript.push_back(touchRelease(width / 2, height / 4));
        inputScript.push_back(render("Frontlight Panel reopened after Global Settings", 4));
        inputScript.push_back(assertActivity("FrontlightPanel"));
        inputScript.push_back(touchFrontlightQuickAction(1));
        inputScript.push_back(render("Sync dialog opened from Frontlight Panel", 4));
        inputScript.push_back(assertActivity("FrontlightPanel"));
        inputScript.push_back(touchDown(width / 2, height - 60));
        inputScript.push_back(touchRelease(width / 2, height - 60));
        inputScript.push_back(render("Reader restored after dismissing Frontlight sync dialog", 4));
        inputScript.push_back(assertActivity("EpubReader"));
        inputScript.push_back(homeLongPress());
        inputScript.push_back(render("Reader Menu opened from simulated Home key hold", 4));
        inputScript.push_back(assertActivity("EpubReaderDrawer"));
        inputScript.push_back(touchDown(width / 2, height / 2 + 24));
        inputScript.push_back(touchRelease(width / 2, height / 2 + 24));
        inputScript.push_back(render("Reader Font opened from touch reader menu", 4));
        inputScript.push_back(assertActivity("EpubReaderDrawer"));
        inputScript.push_back(homeTap());
        inputScript.push_back(waitForHomeTapWindow());
        inputScript.push_back(render("Reader Menu root restored by simulated Home key tap", 8));
        inputScript.push_back(assertActivity("EpubReaderDrawer"));
        inputScript.push_back(homeTap());
        inputScript.push_back(waitForHomeTapWindow());
        inputScript.push_back(render("Reader restored by simulated Home key tap at drawer root", 8));
        inputScript.push_back(assertActivity("EpubReader"));
        inputScript.push_back(homeLongPress());
        inputScript.push_back(render("Reader Menu reopened from simulated Home key hold", 4));
        inputScript.push_back(assertActivity("EpubReaderDrawer"));
        inputScript.push_back(touchDown(width / 2, height * 3 / 4));
        inputScript.push_back(touchMove(width / 2, height - 8));
        inputScript.push_back(touchRelease(width / 2, height - 8));
        inputScript.push_back(render("Reader Menu remains open after in-drawer swipe down", 4));
        inputScript.push_back(assertActivity("EpubReaderDrawer"));
        inputScript.push_back(touchDrawerHandle());
        inputScript.push_back(touchMove(width / 2, height - 8));
        inputScript.push_back(touchRelease(width / 2, height - 8));
        inputScript.push_back(render("Reader restored after Reader Menu handle drag down", 4));
        inputScript.push_back(assertActivity("EpubReader"));
        inputScript.push_back(disableReaderTouch());
        inputScript.push_back(homeLongPress());
        inputScript.push_back(render("Reader Menu opened from Home key hold with touch disabled", 4));
        inputScript.push_back(assertActivity("EpubReaderDrawer"));
        inputScript.push_back(touchDown(width / 2, height / 4));
        inputScript.push_back(touchRelease(width / 2, height / 4));
        inputScript.push_back(render("Reader restored after Home key menu with touch disabled", 4));
        inputScript.push_back(assertActivity("EpubReader"));
        inputScript.push_back(homeTap());
        inputScript.push_back(waitForHomeTapWindow());
        inputScript.push_back(render("Home opened from simulated Home key tap", 8));
        inputScript.push_back(assertActivity("Home"));
        inputScript.push_back(enableReaderTouch());
        inputScript.push_back(openSmokeBook());
        inputScript.push_back(render("Reader reopened after simulated Home key tap", 8));
        inputScript.push_back(assertActivity("EpubReader"));
        inputScript.push_back(touchDown(width / 2, height - 8));
        inputScript.push_back(touchMove(width / 2, height * 3 / 4));
        inputScript.push_back(touchRelease(width / 2, height * 3 / 4));
      } else {
        // Touch readers without a Home key use the same vertical gesture split:
        // swipe down opens reader details/actions and swipe up opens the bottom menu.
        inputScript.push_back(touchDown(width / 2, 8));
        inputScript.push_back(touchMove(width / 2, height / 4));
        inputScript.push_back(touchRelease(width / 2, height / 4));
        inputScript.push_back(render("Reader details opened from touch gesture", 4));
        inputScript.push_back(assertActivity("FrontlightPanel"));
        inputScript.push_back({ScriptActionType::CaptureMenuNavigation, MappedInputManager::Button::Down,
                               "reader-details-drawer", 0, 0, 0});
        inputScript.push_back(touchDown(20, height / 3));
        inputScript.push_back(touchMove(20, 8));
        inputScript.push_back(touchRelease(20, 8));
        inputScript.push_back(render("Sticky Reader Details remains open after in-drawer swipe up", 4));
        inputScript.push_back(assertActivity("FrontlightPanel"));
        inputScript.push_back(touchDown(width / 2, height * 3 / 4));
        inputScript.push_back(touchRelease(width / 2, height * 3 / 4));
        inputScript.push_back(render("Reader restored after Sticky details outside tap", 4));
        inputScript.push_back(assertActivity("EpubReader"));
        inputScript.push_back(touchDown(width / 2, height - 8));
        inputScript.push_back(touchMove(width / 2, height * 3 / 4));
        inputScript.push_back(touchRelease(width / 2, height * 3 / 4));
      }
      inputScript.push_back(render("Reader Menu opened from touch gesture", 4));
      inputScript.push_back(assertActivity("EpubReaderDrawer"));

      const int fontTabX = width / (static_cast<int>(READER_DRAWER_TAB_COUNT) * 2);
      inputScript.push_back(touchDown(fontTabX, tabY));
      inputScript.push_back(touchRelease(fontTabX, tabY));
      addTap(MappedInputManager::Button::Confirm);
      inputScript.push_back(render("Touch Reader Font choices", 3));
      addTap(MappedInputManager::Button::Confirm);
      inputScript.push_back(render("Touch Font Family opens on current choice", 4));
      inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Font, ReaderDrawerPane::FontFamily, currentFontIndex));
      addTap(MappedInputManager::Button::Back);
      addTap(mappedInputManager.menuButton(MappedInputManager::Button::Down));
      addTap(MappedInputManager::Button::Confirm);
      inputScript.push_back(render("Touch Font Size opens on current choice", 4));
      inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Font, ReaderDrawerPane::EnumOptions, currentSizeIndex));
      addTap(MappedInputManager::Button::Back);
      addTap(MappedInputManager::Button::Back);

      // Touch every bottom-drawer tab slot, then dismiss from its handle.
      for (int tab = 0; tab < static_cast<int>(READER_DRAWER_TAB_COUNT); ++tab) {
        const int tabX = width * (tab * 2 + 1) / (static_cast<int>(READER_DRAWER_TAB_COUNT) * 2);
        inputScript.push_back(touchDown(tabX, tabY));
        inputScript.push_back(touchRelease(tabX, tabY));
        inputScript.push_back(render("Touch Reader Menu tab", 3));
        inputScript.push_back(assertActivity("EpubReaderDrawer"));
      }

      const int moreTabX = width / 2;
      const int drawerTop = height / 2;
      inputScript.push_back(touchDown(moreTabX, tabY));
      inputScript.push_back(touchRelease(moreTabX, tabY));
      inputScript.push_back(render("Touch Reader Menu More tab", 3));
      // Rows are tapped where they were drawn: a dictionary adds Look Up and Lookup
      // history before Go to %, and the Metalio's rows are taller than the A4's.
      inputScript.push_back(touchDrawerRowDown(ReaderDrawerCatalogItem::GoToPercent));
      inputScript.push_back(touchDrawerRowRelease());
      inputScript.push_back(render("Touch Reader Go to Percent pane", 4));
      inputScript.push_back(assertActivity("EpubReaderDrawer"));
      inputScript.push_back(assertReaderMenuPane(ReaderDrawerPane::Percent));
      inputScript.push_back(touchDown(20, drawerTop + 26));
      inputScript.push_back(touchRelease(20, drawerTop + 26));
      inputScript.push_back(render("Touch Reader More tab restored", 3));
      inputScript.push_back(touchDrawerRowDown(ReaderDrawerCatalogItem::AutoPageTurn));
      inputScript.push_back(touchDrawerRowRelease());
      inputScript.push_back(render("Touch Reader Auto Page Turn pane", 4));
      inputScript.push_back(assertActivity("EpubReaderDrawer"));
      inputScript.push_back(assertReaderMenuPane(ReaderDrawerPane::AutoPageTurn));
      inputScript.push_back(touchDown(20, drawerTop + 26));
      inputScript.push_back(touchRelease(20, drawerTop + 26));
      inputScript.push_back(render("Touch Reader More tab restored", 3));
      inputScript.push_back(touchDown(width / 2, height * 3 / 4));
      inputScript.push_back(touchMove(width / 2, height - 8));
      inputScript.push_back(touchRelease(width / 2, height - 8));
      inputScript.push_back(render("Reader Menu remains open after in-drawer swipe down", 4));
      inputScript.push_back(assertActivity("EpubReaderDrawer"));
      inputScript.push_back(touchDown(width / 2, drawerTop - 14));
      inputScript.push_back(touchRelease(width / 2, drawerTop - 14));
      inputScript.push_back(render("Reader restored after drawer handle tap", 4));
      inputScript.push_back(assertActivity("EpubReader"));

      inputScript.push_back(touchDown(width / 2, height - 8));
      inputScript.push_back(touchMove(width / 2, height * 3 / 4));
      inputScript.push_back(touchRelease(width / 2, height * 3 / 4));
      inputScript.push_back(render("Reader Menu reopened for bottom-edge Home gesture", 4));
      inputScript.push_back(assertActivity("EpubReaderDrawer"));
      inputScript.push_back(touchDown(width / 2, height * 3 / 4));
      inputScript.push_back(touchMove(width / 2, height / 2 + 8));
      inputScript.push_back(touchRelease(width / 2, height / 2 + 8));
      inputScript.push_back(render("Reader Menu remains open after interior swipe up", 4));
      inputScript.push_back(assertActivity("EpubReaderDrawer"));
      inputScript.push_back(touchDown(width / 2, height - 8));
      inputScript.push_back(touchMove(width / 2, height * 3 / 4));
      inputScript.push_back(touchRelease(width / 2, height * 3 / 4));
      inputScript.push_back(render("Home opened from Reader Menu bottom-edge swipe", 6));
      inputScript.push_back(assertActivity("Home"));
      return;
    }
    const auto menuDown = mappedInputManager.menuButton(MappedInputManager::Button::Down);
    const auto menuLeft = mappedInputManager.menuButton(MappedInputManager::Button::Left);
    const auto menuRight = mappedInputManager.menuButton(MappedInputManager::Button::Right);
    for (int i = 0; i < turns; i++) {
      addTap(MappedInputManager::Button::PageForward);
      inputScript.push_back(render("Reader after page forward", 4));
    }

    addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(render("Reader Menu opened from EPUB", 4));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::More, ReaderDrawerPane::Root, 0));
    // Change the shared setting through the real in-reader Controls screen.
    addTap(MappedInputManager::Button::Confirm);  // Location
    addTap(MappedInputManager::Button::Confirm);  // Settings
    addTap(menuDown);                             // Status Bar
    addTap(menuDown);                             // Controls
    addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(render("In-reader Controls opened", 5));
    inputScript.push_back(assertActivity("ControlsOptions"));
    const int controlsCount = static_cast<int>(buildControlsSettingsParentList(getSettingsList()).size());
    for (int i = 1; i < controlsCount; ++i) addTap(menuDown);
    inputScript.push_back(
        {ScriptActionType::CaptureMenuNavigation, menuDown, "menu-navigation-reader-controls", 0, 0, 0});
    addTap(MappedInputManager::Button::Confirm);
    addTap(MappedInputManager::Button::Right);
    addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(
        {ScriptActionType::AssertMenuNavigation, menuDown, nullptr, 0, CrossPointSettings::MENU_NAV_CLASSIC, 0});
    addTap(MappedInputManager::Button::Back);
    inputScript.push_back(render("Reader menu after changing Controls", 5));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Settings, ReaderDrawerPane::Root, 1));
    for (int i = 0; i < 3; ++i) addTap(MappedInputManager::Button::Confirm);
    addTap(MappedInputManager::Button::Right);
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::More, ReaderDrawerPane::Root, 0));
    addTap(MappedInputManager::Button::Down);
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::More, ReaderDrawerPane::Root, 1));
    addTap(MappedInputManager::Button::Left);
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::More, ReaderDrawerPane::Root, 0));
    inputScript.push_back(render("Classic reader menu row navigation", 3));
    inputScript.push_back(
        {ScriptActionType::CaptureMenuNavigation, menuDown, "menu-navigation-reader-classic", 0, 0, 0});
    addTap(MappedInputManager::Button::Back);
    addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Location, ReaderDrawerPane::Root, 0));
    // Restore the starting tab via Select, the classic tab-band control.
    for (int i = 0; i < 4; ++i) addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::More, ReaderDrawerPane::Root, 0));
    addTap(MappedInputManager::Button::Confirm);  // Location
    addTap(MappedInputManager::Button::Confirm);  // Settings
    addTap(MappedInputManager::Button::Down);
    addTap(MappedInputManager::Button::Down);
    addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(render("In-reader Controls reopened in Classic", 5));
    inputScript.push_back(assertActivity("ControlsOptions"));
    for (int i = 1; i < controlsCount; ++i) addTap(MappedInputManager::Button::Down);
    addTap(MappedInputManager::Button::Confirm);
    addTap(MappedInputManager::Button::Left);
    addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(
        {ScriptActionType::AssertMenuNavigation, menuDown, nullptr, 0, CrossPointSettings::MENU_NAV_DIRECTIONAL, 0});
    addTap(MappedInputManager::Button::Back);
    inputScript.push_back(render("Reader menu after restoring Directional", 5));
    for (int i = 0; i < 3; ++i) addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::More, ReaderDrawerPane::Root, 0));
    // Select retains its original tab-band behavior, including wraparound.
    for (const auto tab : {ReaderDrawerTab::Location, ReaderDrawerTab::Settings, ReaderDrawerTab::Font,
                           ReaderDrawerTab::Layout, ReaderDrawerTab::More}) {
      addTap(MappedInputManager::Button::Confirm);
      inputScript.push_back(render("Reader Menu Select advances tab", 3));
      inputScript.push_back(assertReaderMenu(tab, ReaderDrawerPane::Root, 0));
    }
    addTap(menuLeft);
    addTap(menuLeft);
    inputScript.push_back(render("Reader Menu Font tab reached with Left", 3));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Font, ReaderDrawerPane::Root, 0));
    addTap(menuLeft);
    inputScript.push_back(render("Reader Menu wraps left to Settings", 3));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Settings, ReaderDrawerPane::Root, 0));
    addTap(menuRight);
    inputScript.push_back(render("Reader Menu wraps right to Font", 3));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Font, ReaderDrawerPane::Root, 0));

    addTap(menuDown);
    inputScript.push_back(render("Reader Menu first row focused", 3));
    addTap(menuDown);
    inputScript.push_back(render("Reader Menu Down moves row focus", 3));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Font, ReaderDrawerPane::Root, 1));
    const int lastFontRow = makeReaderDrawerCatalog({})[static_cast<size_t>(ReaderDrawerTab::Font)].count - 1;
    for (int row = 2; row <= lastFontRow; ++row) addTap(menuDown);
    inputScript.push_back(render("Reading aids in Font", 3));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Font, ReaderDrawerPane::Root, lastFontRow));
    inputScript.push_back({ScriptActionType::CaptureMenuNavigation, menuDown, "reader-font-reading-aids", 0, 0, 0});
    addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(render("Ruled Lines choices", 3));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Font, ReaderDrawerPane::EnumOptions, 0));
    addTap(MappedInputManager::Button::Back);
    addTap(menuRight);
    inputScript.push_back(render("Reader Menu Right switches tab while a row is focused", 3));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Layout, ReaderDrawerPane::Root, 0));
    addTap(menuLeft);
    addTap(menuDown);
    inputScript.push_back(render("Reader Menu first Font row focused again", 3));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Font, ReaderDrawerPane::Root, 0));

    addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(render("Reader Font opened from Reader Menu", 4));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Font, ReaderDrawerPane::ReaderFont, 0));

    addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(render("Font Family opens on current choice", 4));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Font, ReaderDrawerPane::FontFamily, currentFontIndex));
    addTap(MappedInputManager::Button::Back);
    inputScript.push_back(render("Reader Font after closing Font Family", 3));

    addTap(menuDown);
    inputScript.push_back(render("Font Size selected", 3));

    addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(render("Font Size choices opened", 3));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Font, ReaderDrawerPane::EnumOptions, currentSizeIndex));

    addTap(MappedInputManager::Button::Back);
    inputScript.push_back(render("Reader Font after closing Font Size", 4));

    addTap(MappedInputManager::Button::Back);
    inputScript.push_back(render("Reader Menu tab focus restored", 4));

    addTap(menuRight);
    inputScript.push_back(render("Reader Menu advanced to next tab", 4));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::Layout, ReaderDrawerPane::Root, 0));

    addTap(MappedInputManager::Button::Back);
    inputScript.push_back(render("Reader after closing Reader Menu", 4));
    inputScript.push_back(assertActivity("EpubReader"));
    addTap(MappedInputManager::Button::Confirm);
    inputScript.push_back(render("Reader Menu reopened on More", 4));
    inputScript.push_back(assertReaderMenu(ReaderDrawerTab::More, ReaderDrawerPane::Root, 0));
    addTap(MappedInputManager::Button::Back);
    inputScript.push_back(render("Reader restored after checking default tab", 4));

    LOG_INF("SMOKE", "Running reader input script with %d page turn(s)", turns);
  }

  void buildFileBrowserInputScript() {
    inputScript.clear();
    scriptIndex = 0;
    inputCompletionStep = SmokeStep::FileBrowserSettings;

    if (mappedInputManager.hasHomeKey()) {
      const int width = renderer.getScreenWidth();
      const int height = renderer.getScreenHeight();
      inputScript.push_back(touchDown(width / 2, 8));
      inputScript.push_back(touchMove(width / 2, height / 4));
      inputScript.push_back(touchRelease(width / 2, height / 4));
      inputScript.push_back(render("Frontlight Panel opened outside Reader", 4));
      inputScript.push_back(assertActivity("FrontlightPanel"));
      // The touchscreen toggle is the last quick action; tap where the panel published it, since the panel's
      // height depends on the screen and UI density.
      inputScript.push_back(touchFrontlightQuickAction(4));
      inputScript.push_back(render("Reader touchscreen disabled from Frontlight Panel outside Reader", 4));
      inputScript.push_back(assertActivity("FrontlightPanel"));
      inputScript.push_back(touchFrontlightClose());
      inputScript.push_back(render("File Browser restored after disabling reader touchscreen", 4));
      inputScript.push_back(assertActivity("FileBrowser"));
      inputScript.push_back(assertTouchscreenDisabled());
      inputScript.push_back(touchDown(width / 2, 8));
      inputScript.push_back(touchMove(width / 2, height / 4));
      inputScript.push_back(touchRelease(width / 2, height / 4));
      inputScript.push_back(render("Frontlight Panel reopened outside Reader", 4));
      inputScript.push_back(assertActivity("FrontlightPanel"));
      inputScript.push_back(touchFrontlightQuickAction(4));
      inputScript.push_back(render("Reader touchscreen enabled from Frontlight Panel outside Reader", 4));
      inputScript.push_back(assertActivity("FrontlightPanel"));
      inputScript.push_back(touchFrontlightClose());
      inputScript.push_back(render("File Browser restored after enabling reader touchscreen", 4));
      inputScript.push_back(assertActivity("FileBrowser"));
      inputScript.push_back(assertTouchscreenEnabled());
      inputScript.push_back(
          {ScriptActionType::ClearFrontlightSyncBook, MappedInputManager::Button::Back, nullptr, 0, 0, 0});
      inputScript.push_back(touchDown(width / 2, 8));
      inputScript.push_back(touchMove(width / 2, height / 4));
      inputScript.push_back(touchRelease(width / 2, height / 4));
      inputScript.push_back(render("Frontlight without last-read book", 4));
      inputScript.push_back({ScriptActionType::OpenFrontlightSync, MappedInputManager::Button::Back, nullptr, 0, 0, 0});
      inputScript.push_back(render("Unavailable transfer actions rendered", 4));
      inputScript.push_back(
          {ScriptActionType::CheckFrontlightSync, MappedInputManager::Button::Back, nullptr, 0, 1, 0});
      inputScript.push_back(press(MappedInputManager::Button::Confirm));
      inputScript.push_back(release(MappedInputManager::Button::Confirm));
      inputScript.push_back(render("Unavailable transfer action cannot activate", 4));
      inputScript.push_back(assertActivity("FrontlightPanel"));
      inputScript.push_back(press(MappedInputManager::Button::Back));
      inputScript.push_back(release(MappedInputManager::Button::Back));
      inputScript.push_back(render("File Browser restored after unavailable transfer", 4));
      inputScript.push_back(assertActivity("FileBrowser"));
      inputScript.push_back(
          {ScriptActionType::PrepareFrontlightSync, MappedInputManager::Button::Back, nullptr, 0, 0, 0});
      for (const bool statsEnabled : {true, false}) {
        inputScript.push_back(
            {statsEnabled ? ScriptActionType::EnableReadingStats : ScriptActionType::DisableReadingStats,
             MappedInputManager::Button::Back, nullptr, 0, 0, 0});
        inputScript.push_back(touchDown(width / 2, 8));
        inputScript.push_back(touchMove(width / 2, height / 4));
        inputScript.push_back(touchRelease(width / 2, height / 4));
        inputScript.push_back(render("Frontlight sync from File Browser", 4));
        inputScript.push_back(
            {ScriptActionType::OpenFrontlightSync, MappedInputManager::Button::Back, nullptr, 0, 0, 0});
        inputScript.push_back(render("Frontlight sync menu rendered", 4));
        inputScript.push_back(
            {ScriptActionType::CheckFrontlightSync, MappedInputManager::Button::Back, nullptr, 0, 0, 0});
        inputScript.push_back(press(MappedInputManager::Button::Confirm));
        inputScript.push_back(release(MappedInputManager::Button::Confirm));
        inputScript.push_back(render("Frontlight sync opens account settings", 4));
        // This fork lists BookOrbit Sync first: its account screen is the one an unset sync opens.
        inputScript.push_back(assertActivity("BookOrbitSettings"));
        inputScript.push_back(press(MappedInputManager::Button::Back));
        inputScript.push_back(release(MappedInputManager::Button::Back));
        inputScript.push_back(render("File Browser restored after sync settings", 4));
        inputScript.push_back(assertActivity("FileBrowser"));
      }
      inputScript.push_back({ScriptActionType::EnableReadingStats, MappedInputManager::Button::Back, nullptr, 0, 0, 0});
    }

    const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInputManager);
    const auto backLayout = TouchHeaderBackButton::layout(header);
    const int x = header.x + header.width - backLayout.iconRect.width / 2;
    const int y = backLayout.iconRect.y + backLayout.iconRect.height / 2;
    inputScript.push_back(touchDown(x, y));
    inputScript.push_back(touchRelease(x, y));
    inputScript.push_back(render("File Browser Settings opened from header shortcut", 4));
    inputScript.push_back(assertActivity("FileBrowserSettings"));
    const int rowY = header.y + header.height + 32;
    inputScript.push_back(touchDown(renderer.getScreenWidth() / 2, rowY));
    inputScript.push_back(touchRelease(renderer.getScreenWidth() / 2, rowY));
    inputScript.push_back(render("File Browser Settings toggle without row highlight", 4));
    inputScript.push_back(assertActivity("FileBrowserSettings"));
  }

  void runReaderInputScript() {
    if (scriptIndex >= inputScript.size()) {
      step = inputCompletionStep;
      return;
    }

    const auto& action = inputScript[scriptIndex++];
    switch (action.type) {
      case ScriptActionType::ClearFrontlightSyncBook:
        APP_STATE.openEpubPath.clear();
        break;
      case ScriptActionType::PrepareFrontlightSync: {
        const char* bookPath = std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK");
        if (!bookPath || !Storage.exists(bookPath)) fail("Frontlight sync fixture is missing");
        APP_STATE.openEpubPath = bookPath;
        break;
      }
      case ScriptActionType::DisableReadingStats:
        SETTINGS.trackReadingStats = 0;
        break;
      case ScriptActionType::EnableReadingStats:
        SETTINGS.trackReadingStats = 1;
        break;
      case ScriptActionType::OpenFrontlightSync: {
        auto* panel = dynamic_cast<FrontlightPanelActivity*>(activityManager.simulatorCurrentActivity());
        if (!panel) fail("Expected frontlight drawer before opening sync menu");
        panel->simulatorActivateQuickAction(1);
        break;
      }
      case ScriptActionType::CheckFrontlightSync: {
        auto* panel = dynamic_cast<FrontlightPanelActivity*>(activityManager.simulatorCurrentActivity());
        if (!panel) fail("Expected frontlight sync menu");
        const bool unavailable = action.x != 0;
        for (int index = 0; index < 3; ++index) {
          if (panel->simulatorSyncOptionDisabled(index) != unavailable)
            fail("Unexpected transfer availability outside reader");
          const auto row = panel->simulatorSyncOptionRect(index);
          // Sample inside the row background, away from its centered label and rounded corners.
          if (unavailable || index > 0) {
            for (int offset = 0; offset < 8; ++offset)
              if (renderer.isPixelBlack(row.x + row.width / 2 + offset, row.y + 4))
                fail("Unselected sync option is highlighted");
          }
        }
        if (const char* outputDir = std::getenv("ORBITINK_SIMULATOR_SMOKE_FRONTLIGHT_CAPTURES")) {
          const auto path = std::filesystem::path(outputDir) / (unavailable                  ? "sync-no-book.pgm"
                                                                : SETTINGS.trackReadingStats ? "sync-stats-on.pgm"
                                                                                             : "sync-stats-off.pgm");
          FILE* image = std::fopen(path.c_str(), "wb");
          if (!image) fail("Cannot create sync menu capture");
          RenderLock lock;
          const int width = renderer.getScreenWidth();
          const int height = renderer.getScreenHeight();
          std::fprintf(image, "P5\n%d %d\n255\n", width, height);
          for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x) std::fputc(renderer.isPixelBlack(x, y) ? 0 : 255, image);
          std::fclose(image);
        }
        break;
      }
      case ScriptActionType::OpenFrontlightSettings: {
        auto* panel = dynamic_cast<FrontlightPanelActivity*>(activityManager.simulatorCurrentActivity());
        if (!panel) fail("Expected frontlight drawer before opening Settings");
        panel->simulatorActivateQuickAction(3);
        break;
      }
      case ScriptActionType::Press:
        mappedInputManager.simulatorInjectPress(action.button);
        break;
      case ScriptActionType::Release:
        mappedInputManager.simulatorInjectRelease(action.button);
        break;
      case ScriptActionType::HomeTap:
        lastInjectedHomeAt = millis();
        simulatorHomeKeyInput.injectTap();
        break;
      case ScriptActionType::HomeLongPress:
        lastInjectedHomeAt = millis();
        simulatorHomeKeyInput.injectLongPress();
        break;
      case ScriptActionType::WaitForHomeTapWindow:
        if (millis() - lastInjectedHomeAt <= kHomeDoubleTapWindowMs) --scriptIndex;
        break;
      case ScriptActionType::WaitForChapterSelection:
        if (!activityManager.isCurrentActivityNamed("EpubReaderChapterSelection")) {
          if (millis() - lastInjectedHomeAt > 1000) fail("Home shortcut did not open chapter selection");
          --scriptIndex;
        } else if (action.x > 0 && millis() - lastInjectedHomeAt >= static_cast<uint32_t>(action.x)) {
          fail("Home tap waited for a double tap that is ignored");
        }
        break;
      case ScriptActionType::ConfigureChapterShortcuts:
        savedChapterShortcuts[0] = SETTINGS.shortPwrBtn;
        savedChapterShortcuts[1] = SETTINGS.longPwrBtn;
        savedChapterShortcuts[2] = SETTINGS.longPressMenuAction;
        savedChapterShortcuts[3] = SETTINGS.longPressBackAction;
        savedChapterShortcuts[4] = SETTINGS.homeButtonTapAction;
        savedChapterShortcuts[5] = SETTINGS.homeButtonLongPressAction;
        savedChapterShortcuts[6] = SETTINGS.homeButtonDoubleTapAction;
        SETTINGS.shortPwrBtn = CrossPointSettings::SELECT_CHAPTER;
        SETTINGS.longPwrBtn = CrossPointSettings::SELECT_CHAPTER;
        SETTINGS.longPressMenuAction = CrossPointSettings::LONG_MENU_SELECT_CHAPTER;
        SETTINGS.longPressBackAction = CrossPointSettings::LONG_MENU_OFF;
        SETTINGS.homeButtonTapAction = CrossPointSettings::SELECT_CHAPTER;
        SETTINGS.homeButtonLongPressAction = CrossPointSettings::SELECT_CHAPTER;
        SETTINGS.homeButtonDoubleTapAction = CrossPointSettings::IGNORE;
        break;
      case ScriptActionType::ConfigureChapterHomeDoubleTap:
        SETTINGS.homeButtonTapAction = CrossPointSettings::IGNORE;
        SETTINGS.homeButtonDoubleTapAction = CrossPointSettings::SELECT_CHAPTER;
        break;
      case ScriptActionType::RestoreChapterShortcuts:
        SETTINGS.shortPwrBtn = savedChapterShortcuts[0];
        SETTINGS.longPwrBtn = savedChapterShortcuts[1];
        SETTINGS.longPressMenuAction = savedChapterShortcuts[2];
        SETTINGS.longPressBackAction = savedChapterShortcuts[3];
        SETTINGS.homeButtonTapAction = savedChapterShortcuts[4];
        SETTINGS.homeButtonLongPressAction = savedChapterShortcuts[5];
        SETTINGS.homeButtonDoubleTapAction = savedChapterShortcuts[6];
        break;
      case ScriptActionType::WaitForMenuLongPress:
        if (mappedInputManager.getHeldTime() < 650) --scriptIndex;
        break;
      case ScriptActionType::ConfigureHomeButtonPowerLock:
        SETTINGS.homeButtonInReaderEnabled = 1;
        SETTINGS.shortPwrBtn = CrossPointSettings::SHORT_PWRBTN::TOGGLE_HOME_BUTTON_IN_READER;
        SETTINGS.longPwrBtn = CrossPointSettings::SHORT_PWRBTN::TOGGLE_HOME_BUTTON_IN_READER;
        break;
      case ScriptActionType::WaitForPowerLongPress:
        if (mappedInputManager.getHeldTime() < SETTINGS.getPowerButtonLongPressDuration()) {
          --scriptIndex;
        }
        break;
      case ScriptActionType::AssertHomeButtonDisabled:
        if (SETTINGS.homeButtonInReaderEnabled) fail("Long Power did not disable the Home button");
        break;
      case ScriptActionType::AssertHomeButtonEnabled:
        if (!SETTINGS.homeButtonInReaderEnabled) fail("Long Power did not enable the Home button");
        break;
      case ScriptActionType::AssertTouchscreenDisabled:
        if (!SETTINGS.disableReaderTouchscreen) fail("Expected reader touchscreen to be disabled");
        break;
      case ScriptActionType::AssertTouchscreenEnabled:
        if (SETTINGS.disableReaderTouchscreen) fail("Expected reader touchscreen to be enabled");
        break;
      case ScriptActionType::AssertTtfProfileNative:
        if (TTF_RENDER_PROFILES.profileFor(SETTINGS.sdFontFamilyName).hinting != 1) {
          fail("Expected active TTF profile to use native hinting");
        }
        break;
      case ScriptActionType::OpenBackSwipeBrowser:
        activityManager.replaceActivity(std::make_unique<FileBrowserActivity>(
            renderer, mappedInputManager, action.label, static_cast<FileBrowserActivity::Mode>(action.x)));
        break;
      case ScriptActionType::AssertBackSwipeBrowser: {
        const auto* browser = dynamic_cast<FileBrowserActivity*>(activityManager.simulatorCurrentActivity());
        if (!browser || browser->simulatorFolderPath() != action.label ||
            browser->simulatorDeleteRevealed() != (action.x != 0) || browser->simulatorTouchActive())
          fail("Browser Back/reveal/press mismatch: expected %s, revealed=%d", action.label, action.x);
        RenderLock lock;
        captureStatusBarScreen(action.x ? "browser-delete-revealed" : "browser-back-restored");
        break;
      }
      case ScriptActionType::OpenHomeSwipeScreen:
        switch (action.x) {
          case 0:
            activityManager.replaceActivity(std::make_unique<SettingsActivity>(renderer, mappedInputManager));
            break;
          case 1:
            activityManager.replaceActivity(
                std::make_unique<FileBrowserActivity>(renderer, mappedInputManager, "/books"));
            break;
          case 2:
            activityManager.replaceActivity(std::make_unique<AboutActivity>(renderer, mappedInputManager));
            break;
          case 3:
            activityManager.replaceActivity(std::make_unique<ReleaseNotesActivity>(
                renderer, mappedInputManager, ReleaseNotesActivity::Mode::FromSettings));
            break;
          case 4:
            activityManager.pushActivity(std::make_unique<StatusBarSettingsActivity>(renderer, mappedInputManager));
            break;
          case 5:
            activityManager.pushActivity(std::make_unique<SettingsActivity>(renderer, mappedInputManager, false, true,
                                                                            SettingsActivity::View::FileBrowser));
            break;
          case 6:
            activityManager.goToReader("/books/home-swipe.txt", true);
            break;
        }
        break;
      case ScriptActionType::OpenSmokeBook: {
        const char* bookPath = std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK");
        if (bookPath == nullptr || bookPath[0] == '\0') fail("Smoke test book path is missing");
        activityManager.goToReader(bookPath, true);
        break;
      }
      case ScriptActionType::DisableReaderTouch:
        SETTINGS.disableReaderTouchscreen = true;
        break;
      case ScriptActionType::EnableReaderTouch:
        SETTINGS.disableReaderTouchscreen = false;
        break;
      case ScriptActionType::TouchDown:
        mappedInputManager.simulatorInjectTouchDown(action.x, action.y);
        break;
      case ScriptActionType::TouchDrawerRowDown: {
        auto* drawer = dynamic_cast<EpubReaderDrawerActivity*>(activityManager.simulatorCurrentActivity());
        if (!drawer) fail("Expected reader menu for a row tap");
        RenderLock lock;
        if (!drawer->simulatorRowCenter(static_cast<ReaderDrawerCatalogItem>(action.x), drawerRowTapX, drawerRowTapY))
          fail("Reader menu row %d is not on screen", action.x);
        mappedInputManager.simulatorInjectTouchDown(drawerRowTapX, drawerRowTapY);
        break;
      }
      case ScriptActionType::TouchDrawerRowRelease:
        mappedInputManager.simulatorInjectTouchRelease(drawerRowTapX, drawerRowTapY);
        break;
      case ScriptActionType::AssertReaderMenuPane: {
        auto* drawer = dynamic_cast<EpubReaderDrawerActivity*>(activityManager.simulatorCurrentActivity());
        if (!drawer) fail("Expected reader menu for a pane assertion");
        if (static_cast<int>(drawer->simulatorState().pane) != action.x)
          fail("Reader menu pane %d, expected %d", static_cast<int>(drawer->simulatorState().pane), action.x);
        break;
      }
      case ScriptActionType::TouchDrawerHandle:
        if (auto* panel = dynamic_cast<FrontlightPanelActivity*>(activityManager.simulatorCurrentActivity())) {
          const auto handle = panel->simulatorHandleRect();
          mappedInputManager.simulatorInjectTouchDown(handle.x + handle.width / 2, handle.y + handle.height / 2);
        } else if (auto* drawer = dynamic_cast<EpubReaderDrawerActivity*>(activityManager.simulatorCurrentActivity())) {
          const auto handle = drawer->simulatorHandleRect();
          mappedInputManager.simulatorInjectTouchDown(handle.x + handle.width / 2, handle.y + handle.height / 2);
        } else {
          fail("No visible drawer handle for touch gesture");
        }
        break;
      case ScriptActionType::TouchReaderTopDrawerHome:
        if (auto* panel = dynamic_cast<FrontlightPanelActivity*>(activityManager.simulatorCurrentActivity())) {
          const auto hit = panel->simulatorHomeButtonRect();
          mappedInputManager.simulatorInjectTouchDown(hit.x + hit.width / 2, hit.y + hit.height / 2);
          inputScript.insert(inputScript.begin() + scriptIndex,
                             touchRelease(hit.x + hit.width / 2, hit.y + hit.height / 2));
        } else {
          fail("No reader top drawer for Home action");
        }
        break;
      case ScriptActionType::TouchFrontlightClose:
        if (auto* panel = dynamic_cast<FrontlightPanelActivity*>(activityManager.simulatorCurrentActivity())) {
          const Rect hit = panel->simulatorCloseRect();
          mappedInputManager.simulatorInjectTouchDown(hit.x + hit.width / 2, hit.y + hit.height / 2);
          inputScript.insert(inputScript.begin() + scriptIndex,
                             touchRelease(hit.x + hit.width / 2, hit.y + hit.height / 2));
        } else {
          fail("No Frontlight Panel to close");
        }
        break;
      case ScriptActionType::TouchFrontlightQuickAction:
        if (auto* panel = dynamic_cast<FrontlightPanelActivity*>(activityManager.simulatorCurrentActivity())) {
          const auto hit = panel->simulatorQuickActionRect(action.x);
          if (hit.width <= 0 || hit.height <= 0) fail("Frontlight quick action has no published target");
          mappedInputManager.simulatorInjectTouchDown(hit.x + hit.width / 2, hit.y + hit.height / 2);
          // Queue the matching release before the next existing render step.
          inputScript.insert(inputScript.begin() + scriptIndex,
                             touchRelease(hit.x + hit.width / 2, hit.y + hit.height / 2));
        } else {
          fail("No Frontlight Panel for quick action");
        }
        break;
      case ScriptActionType::TouchMove:
        mappedInputManager.simulatorInjectTouchMove(action.x, action.y);
        break;
      case ScriptActionType::TouchRelease:
        mappedInputManager.simulatorInjectTouchRelease(action.x, action.y);
        break;
      case ScriptActionType::TouchListRowDown: {
        Activity* current = activityManager.simulatorCurrentActivity();
        bool onScreen = false;
        RenderLock lock;
        if (auto* browser = dynamic_cast<FileBrowserActivity*>(current)) {
          onScreen = browser->simulatorRowCenter(action.x, listRowTapX, listRowTapY);
          listRowExpected = static_cast<int>(browser->simulatorSelectedIndex());
        } else if (auto* library = dynamic_cast<LibraryActivity*>(current)) {
          onScreen = library->simulatorRowCenter(action.x, listRowTapX, listRowTapY);
          listRowExpected = library->simulatorSelection();
        } else {
          fail("Expected the File Browser or the Library for a row long press");
        }
        if (!onScreen) fail("List row %d is not drawn on screen", action.x);
        listRowOwner = current;
        listRowPressedAt = millis();
        mappedInputManager.simulatorInjectTouchDown(listRowTapX, listRowTapY);
        break;
      }
      case ScriptActionType::WaitForListRowHold:
        if (millis() - listRowPressedAt < static_cast<uint32_t>(action.x)) --scriptIndex;
        break;
      case ScriptActionType::TouchListRowRelease:
        mappedInputManager.simulatorInjectTouchRelease(listRowTapX, listRowTapY);
        break;
      case ScriptActionType::AssertListLongPressMenu: {
        if (!activityManager.isCurrentActivityNamed("FileBrowserAction"))
          fail("A long press on a list row did not open its menu");
        // The finger hides the focus ring that the earlier buttons showed.
        if (InputFocus::buttonsInUse()) fail("A long press left the button focus ring shown");
        int selected = -1;
        if (auto* browser = dynamic_cast<FileBrowserActivity*>(listRowOwner))
          selected = static_cast<int>(browser->simulatorSelectedIndex());
        else if (auto* library = dynamic_cast<LibraryActivity*>(listRowOwner))
          selected = library->simulatorSelection();
        if (selected != listRowExpected)
          fail("The long press landed on another row: selection %d, expected %d", selected, listRowExpected);
        break;
      }
      case ScriptActionType::AssertReaderMenu: {
        if (!activityManager.isCurrentActivityNamed("EpubReaderDrawer"))
          fail("Expected reader menu for navigation assertion");
        const auto* drawer = static_cast<EpubReaderDrawerActivity*>(activityManager.simulatorCurrentActivity());
        const auto& state = drawer->simulatorState();
        if ((state.pane == ReaderDrawerPane::FontFamily || state.pane == ReaderDrawerPane::EnumOptions) &&
            !drawer->simulatorFocusedRowVisible())
          fail("Reader picker current choice is not highlighted and visible");
        if (static_cast<int>(state.tab) != action.x || static_cast<int>(state.pane) != action.y ||
            state.selectedIndex != action.settleFrames)
          fail("Reader menu navigation mismatch: tab=%d pane=%d row=%d, expected %d/%d/%d", static_cast<int>(state.tab),
               static_cast<int>(state.pane), state.selectedIndex, action.x, action.y, action.settleFrames);
        break;
      }
      case ScriptActionType::AssertSettingsNavigation: {
        if (!activityManager.isCurrentActivityNamed("Settings")) fail("Expected settings for navigation assertion");
        const auto* settings = static_cast<SettingsActivity*>(activityManager.simulatorCurrentActivity());
        if (settings->simulatorCategoryIndex() != action.x || settings->simulatorSelectedIndex() != action.y)
          fail("Settings navigation mismatch: category=%d row=%d, expected %d/%d", settings->simulatorCategoryIndex(),
               settings->simulatorSelectedIndex(), action.x, action.y);
        break;
      }
      case ScriptActionType::AssertMenuNavigation: {
        RenderLock lock;
        if (SETTINGS.menuNavigation != action.x) fail("Menu navigation selection failed");
        SETTINGS.menuNavigation = 255;
        if (!smokeLoadSettings() || SETTINGS.menuNavigation != action.x)
          fail("Menu navigation did not survive reloading saved settings");
        break;
      }
      case ScriptActionType::WaitForSettingsCategory: {
        const auto* settings = dynamic_cast<SettingsActivity*>(activityManager.simulatorCurrentActivity());
        if (!settings) fail("Expected Settings during classic hold");
        if (settings->simulatorCategoryIndex() != action.x) --scriptIndex;
        break;
      }
      case ScriptActionType::CaptureMenuNavigation: {
        RenderLock lock;
        captureStatusBarScreen(action.label);
        break;
      }
      case ScriptActionType::WaitForNavigationHold:
        if (mappedInputManager.getHeldTime() < 650) --scriptIndex;
        break;
      case ScriptActionType::AssertAboutTopIndex: {
        const auto* about = dynamic_cast<AboutActivity*>(activityManager.simulatorCurrentActivity());
        if (!about || about->simulatorTopIndex() != action.x)
          fail("About button moved to row %d, expected %d", about ? about->simulatorTopIndex() : -1, action.x);
        break;
      }
      case ScriptActionType::AssertActivity:
        if (!activityManager.isCurrentActivityNamed(action.label)) fail("Expected current activity: %s", action.label);
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_READER_TOP_DRAWER")) {
          if (auto* panel = dynamic_cast<FrontlightPanelActivity*>(activityManager.simulatorCurrentActivity())) {
            if (panel->simulatorShowsReaderDetails() == Frontlight.present())
              fail("Reader top drawer did not match frontlight capability");
          }
        }
        if (std::getenv("ORBITINK_SIMULATOR_SMOKE_HOME_SWIPE")) {
          RenderLock lock;
          captureStatusBarScreen(action.label);
        }
        break;
      case ScriptActionType::Render:
        queueStep(action.label, SmokeStep::ReaderInput, action.settleFrames);
        break;
    }
  }
};

SimulatorSmokeTest smokeTest;

}  // namespace

void runSimulatorSmokeTestTick() { smokeTest.tick(); }

bool simulatorInterceptNetworkRestart(const uint32_t target, const uint32_t payload) {
  if (!capturedNetworkRestart.armed) return false;
  ++capturedNetworkRestart.count;
  capturedNetworkRestart.target = target;
  capturedNetworkRestart.payload = payload;
  LOG_INF("SMOKE", "Captured network restart target=%u payload=%u", target, payload);
  return true;
}

// Every scenario except the release notes one starts with What's New already dismissed so it cannot cover Home.
void prepareSimulatorSmokeState() {
  bootUpdateChannel = SETTINGS.otaIncludePrereleases;
  bootHadSettingsFile =
      Storage.exists(ORBITINK_DATA_DIR "/crossink-settings.json") || Storage.exists(ORBITINK_DATA_DIR "/settings.json");
  // Smoke tests and scripted-input harnesses (scripts/test_*.py) expect to drive Home directly.
  const bool harness = std::getenv("ORBITINK_SIMULATOR_SMOKE_TEST") || std::getenv("CROSSPOINT_SIM_INPUT_SCRIPT");
  if (harness && !std::getenv("ORBITINK_SIMULATOR_SMOKE_RELEASE_NOTES"))
    APP_STATE.releaseNotesSeen = RELEASE_NOTES_REVISION;
}

#endif
