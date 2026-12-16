#include "HomeActivity.h"

#include <Bitmap.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Memory.h>
#include <MemoryBudget.h>
#include <Serialization.h>
#include <StoragePaths.h>
#include <Utf8.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "../reader/BookReadingStats.h"
#include "../reader/BookStatsActivity.h"
#include "../reader/BookStatsTracking.h"
#include "../reader/EpubReaderUtils.h"
#include "BookOrbitCredentialStore.h"
#include "BookOrbitDownloadIndex.h"
#include "BookOrbitHomeStore.h"
#include "BookmarkStore.h"
#include "ClippingStore.h"
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "FilenameFontSystem.h"
#include "GlobalActions.h"
#include "MappedInputManager.h"
#include "RecentBookProgress.h"
#include "RecentBooksStore.h"
#include "SavedItemsHomeActivity.h"
#include "SilentRestart.h"
#include "StatisticsActivity.h"
#include "activities/browser/bookorbit/BookOrbitCatalogLink.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/UITheme.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/minimal/MinimalTheme.h"
#include "fontIds.h"
#include "network/BookOrbitHomePagesApi.h"
#include "util/RecentBookData.h"

namespace {
constexpr unsigned long HOME_BOOK_SWAP_LONG_PRESS_MS = 1000;
constexpr int HOME_BOOK_SWAP_RECENT_COUNT = 2;

enum class HomeMenuAction {
  BrowseFiles,
  ContinueReading,
  Library,
  BookOrbitCatalog,
  Plugins,
  ReadingStats,
  Bookmarks,
  FileTransfer,
  Settings,
  CustomizeHome,  // the BookOrbit Home's pages
};

struct HomeMenuEntry {
  const char* label;
  UIIcon icon;
  HomeMenuAction action;
};

struct HomeMenuEntries {
  // Room for every entry the fullest menu can hold, with headroom. That menu is the
  // selectable one: Continue Reading, Browse Files, Recent Books, OPDS, BookOrbit, Reading
  // Stats, Bookmarks/Clippings, File Transfer and Settings — nine. It was exactly eight
  // before BookOrbit was added, so the ninth was dropped, and since Settings is pushed last
  // it was Settings that vanished from the home menu. Overflow is logged rather than silent
  // so the next entry added here cannot repeat that.
  static constexpr int kCapacity = 12;
  std::array<HomeMenuEntry, kCapacity> entries{};
  int count = 0;

  void push(const HomeMenuEntry& entry) {
    if (count >= kCapacity) {
      LOG_ERR("HOME", "Home menu is full (%d); dropping entry '%s'", kCapacity, entry.label ? entry.label : "");
      return;
    }
    entries[count++] = entry;
  }

  int size() const { return count; }

  const HomeMenuEntry& operator[](int index) const { return entries[index]; }
};

bool containsPoint(const Rect& rect, const int x, const int y) {
  return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

bool hasAnyBookStats(const BookReadingStats& stats) {
  return stats.sessionCount > 0 || stats.totalReadingSeconds > 0 || stats.totalPagesTurned > 0 || stats.isCompleted ||
         stats.startDate.isValid() || stats.finishedDate.isValid();
}

bool hasAnyGlobalStats(const GlobalReadingStats& stats) {
  return stats.totalSessions > 0 || stats.totalReadingSeconds > 0 || stats.totalPagesTurned > 0 ||
         stats.completedBooks > 0 || stats.displayLongestReadingStreak() > 0;
}

void updateRecentBookCover(const RecentBook& book) {
  if (!RECENT_BOOKS.updateBook(book.path, book.title, book.author, book.coverBmpPath, book.coverState)) {
    LOG_ERR("HOME", "failed to update recent book metadata: %s", book.path.c_str());
  }
}

void markCoverMissing(RecentBook& book) {
  book.coverBmpPath.clear();
  book.coverState = RecentBook::CoverState::Missing;
  updateRecentBookCover(book);
}

bool hasThumbnailPlaceholder(const std::string& coverBmpPath) {
  return coverBmpPath.find("[WIDTH]") != std::string::npos || coverBmpPath.find("[HEIGHT]") != std::string::npos;
}

std::string getReusableCoverPath(const RecentBook& book) {
  if (FsHelpers::hasEpubExtension(book.path)) {
    return book.cachePath.empty() ? Epub(book.path, ORBITINK_DATA_DIR).getThumbBmpPath()
                                  : Epub(book.path, Epub::ResolvedCachePath{book.cachePath}).getThumbBmpPath();
  }
  return book.coverBmpPath;
}

bool ensureReusableCoverPath(RecentBook& book) {
  if (book.coverState == RecentBook::CoverState::Missing || hasThumbnailPlaceholder(book.coverBmpPath)) {
    return false;
  }

  const std::string reusablePath = getReusableCoverPath(book);
  if (reusablePath.empty() || reusablePath == book.coverBmpPath) {
    return false;
  }

  book.coverBmpPath = reusablePath;
  updateRecentBookCover(book);
  return true;
}

const char* savedItemsLabel(bool hasBookmarks, bool hasClippings) {
  if (hasBookmarks && hasClippings) return tr(STR_BOOKMARKS_AND_CLIPPINGS);
  if (hasClippings) return tr(STR_CLIPPINGS);
  return tr(STR_BOOKMARKS);
}

void appendHomeMenuItems(HomeMenuEntries& items, bool hasPlugins, bool hasReadingStats, bool hasBookmarks,
                         bool hasClippings) {
  items.push({tr(STR_BROWSE_FILES), Folder, HomeMenuAction::BrowseFiles});
  items.push({tr(STR_LIBRARY), Library, HomeMenuAction::Library});

  if (hasPlugins) {
    items.push({tr(STR_PLUGINS), UIIcon::Plugins, HomeMenuAction::Plugins});
  }
  if (BOOKORBIT_STORE.hasCredentials()) {
    items.push({tr(STR_BOOKORBIT), Library, HomeMenuAction::BookOrbitCatalog});
  }
  if (hasReadingStats) {
    items.push({tr(STR_READING_STATS), Chart, HomeMenuAction::ReadingStats});
  }
  if (hasBookmarks || hasClippings) {
    items.push({savedItemsLabel(hasBookmarks, hasClippings), BookmarkIcon, HomeMenuAction::Bookmarks});
  }

  items.push({tr(STR_FILE_TRANSFER), Transfer, HomeMenuAction::FileTransfer});
  items.push({tr(STR_SETTINGS_TITLE), Settings, HomeMenuAction::Settings});
}

HomeMenuEntries buildHomeMenuItems(bool hasPlugins, bool hasReadingStats, bool hasBookmarks, bool hasClippings) {
  HomeMenuEntries items;
  appendHomeMenuItems(items, hasPlugins, hasReadingStats, hasBookmarks, hasClippings);
  return items;
}

HomeMenuEntries buildMinimalMenuItems(bool hasPlugins, bool hasReadingStats, bool hasBookmarks, bool hasClippings) {
  HomeMenuEntries items;
  // The BookOrbit theme has no Browse or Settings hint to reach the rest, so its menu holds them too.
  const bool fullMenu = UITheme::hasBookOrbitHome();
  // Under the OrbitInk chrome the navigation bar already holds Library, BookOrbit and
  // Settings: the Menu lists only what the bar does not reach (0.1.0-beta.1 report).
  if (OrbitInkUi::chromeApplies()) {
    // Swap Library/Files puts the file browser on the bar's Library tab: the Menu then
    // holds the Library instead.
    if (SETTINGS.isLibraryFileBrowserSwapped()) {
      items.push({tr(STR_LIBRARY), Library, HomeMenuAction::Library});
    } else {
      items.push({tr(STR_BROWSE_FILES), Folder, HomeMenuAction::BrowseFiles});
    }
    if (hasPlugins) items.push({tr(STR_PLUGINS), UIIcon::Plugins, HomeMenuAction::Plugins});
    // The Statistics page has its own empty state: offer it whenever stats are tracked.
    if (SETTINGS.shouldTrackReadingStats()) items.push({tr(STR_HOME_STATS), Chart, HomeMenuAction::ReadingStats});
    if (hasBookmarks || hasClippings) {
      items.push({savedItemsLabel(hasBookmarks, hasClippings), BookmarkIcon, HomeMenuAction::Bookmarks});
    }
    items.push({tr(STR_FILE_TRANSFER), Transfer, HomeMenuAction::FileTransfer});
    items.push({tr(STR_HOME_CUSTOMIZE), UIIcon::HomeLayout, HomeMenuAction::CustomizeHome});
    return items;
  }
  if (SETTINGS.isLibraryFileBrowserSwapped()) {
    items.push({tr(STR_BROWSE_FILES), Folder, HomeMenuAction::BrowseFiles});
  } else {
    items.push({tr(STR_LIBRARY), Library, HomeMenuAction::Library});
    if (fullMenu) items.push({tr(STR_BROWSE_FILES), Folder, HomeMenuAction::BrowseFiles});
  }

  if (hasPlugins) {
    items.push({tr(STR_PLUGINS), UIIcon::Plugins, HomeMenuAction::Plugins});
  }
  if (BOOKORBIT_STORE.hasCredentials()) {
    // Its own icon: the menu's tiles show icons, and Library already has this one.
    items.push({tr(STR_BOOKORBIT), UIIcon::BookOrbit, HomeMenuAction::BookOrbitCatalog});
  }
  if (hasBookmarks || hasClippings) {
    items.push({savedItemsLabel(hasBookmarks, hasClippings), BookmarkIcon, HomeMenuAction::Bookmarks});
  }
  if (hasReadingStats) {
    items.push({tr(STR_READING_STATS), Chart, HomeMenuAction::ReadingStats});
  }

  items.push({tr(STR_FILE_TRANSFER), Transfer, HomeMenuAction::FileTransfer});
  if (fullMenu) {
    items.push({tr(STR_HOME_CUSTOMIZE), UIIcon::HomeLayout, HomeMenuAction::CustomizeHome});
    items.push({tr(STR_SETTINGS_TITLE), Settings, HomeMenuAction::Settings});
  }
  return items;
}

HomeMenuEntries buildSelectableHomeMenuItems(bool hasPlugins, bool hasReadingStats, bool hasBookmarks,
                                             bool hasClippings, bool includeContinueReading) {
  HomeMenuEntries items;
  if (includeContinueReading) {
    items.push({tr(STR_CONTINUE_READING), Book, HomeMenuAction::ContinueReading});
  }
  appendHomeMenuItems(items, hasPlugins, hasReadingStats, hasBookmarks, hasClippings);
  return items;
}

HomeMenuAction homeActionForInitialMenuItem(HomeMenuItem item) {
  switch (item) {
    case HomeMenuItem::FILE_BROWSER:
      return HomeMenuAction::BrowseFiles;
    case HomeMenuItem::LIBRARY:
      return HomeMenuAction::Library;
    case HomeMenuItem::BOOKORBIT_BROWSER:
      return HomeMenuAction::BookOrbitCatalog;
    case HomeMenuItem::PLUGINS:
      return HomeMenuAction::Plugins;
    case HomeMenuItem::FILE_TRANSFER:
      return HomeMenuAction::FileTransfer;
    case HomeMenuItem::SETTINGS_MENU:
      return HomeMenuAction::Settings;
    case HomeMenuItem::NONE:
    default:
      return HomeMenuAction::ContinueReading;
  }
}

int findMenuActionIndex(const HomeMenuEntries& items, HomeMenuAction action) {
  for (int i = 0; i < items.size(); ++i) {
    if (items[i].action == action) {
      return i;
    }
  }
  return -1;
}

// The Minimal and BookOrbit menu reopens on the entry last opened from it, in RAM only: a
// restart, such as the C3's into the BookOrbit catalog, starts it over on the first entry.
// That menu never holds Continue Reading, which stands for "none yet".
HomeMenuAction lastMinimalMenuAction = HomeMenuAction::ContinueReading;

// The BookOrbit theme draws its own Home; should that UI fail to allocate, it is Minimal.
bool isMinimalTheme() {
  return static_cast<CrossPointSettings::UI_THEME>(SETTINGS.uiTheme) == CrossPointSettings::UI_THEME::MINIMAL ||
         UITheme::hasBookOrbitHome();
}

bool showMinimalHomeButtonHints(const MappedInputManager& mappedInput) { return !mappedInput.hasTouch(); }

bool isAnyFrontButtonPressed(const MappedInputManager& mappedInput) {
  return mappedInput.isFrontButtonPressed(HalGPIO::BTN_BACK) ||
         mappedInput.isFrontButtonPressed(HalGPIO::BTN_CONFIRM) ||
         mappedInput.isFrontButtonPressed(HalGPIO::BTN_LEFT) || mappedInput.isFrontButtonPressed(HalGPIO::BTN_RIGHT);
}

int minimalHomeNavCount(const bool hasCurrentBook) { return hasCurrentBook ? 4 : 3; }

std::string exactHomeCoverPath(const RecentBook& book, const Rect& coverRect) {
  if (book.coverBmpPath.empty()) {
    return {};
  }
  if (FsHelpers::hasEpubExtension(book.path)) {
    return Epub(book.path, ORBITINK_DATA_DIR).getAdaptiveThumbBmpPath(coverRect.width, coverRect.height);
  }
  return UITheme::getCoverThumbPath(book.coverBmpPath, coverRect.width, coverRect.height, false);
}

int getVisibleRecentBookCount(const std::vector<RecentBook>& recentBooks) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  return std::min(static_cast<int>(recentBooks.size()), metrics.homeRecentBooksCount);
}

int getHomeMenuSelectionOffset(const std::vector<RecentBook>& recentBooks) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  return metrics.homeContinueReadingInMenu ? 0 : getVisibleRecentBookCount(recentBooks);
}

}  // namespace

int HomeActivity::getMenuItemCount() const {
  // How many positions the selector can occupy: the selectable book rows, when the theme
  // shows them separately, plus the menu itself.
  //
  // Counted from the very list that gets drawn rather than tallied by hand
  const auto& metrics = UITheme::getInstance().getMetrics();
  const bool includeContinueReading = metrics.homeContinueReadingInMenu && !recentBooks.empty();
  const int bookRows = !metrics.homeContinueReadingInMenu && !recentBooks.empty() ? getVisibleRecentBookCount() : 0;
  const HomeMenuEntries menuItems =
      buildSelectableHomeMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings, includeContinueReading);
  return bookRows + menuItems.size();
}

void HomeActivity::loadRecentBooks(int maxBooks) {
  recentBooks.clear();
  const auto& books = RECENT_BOOKS.getBooks();
  recentBooks.reserve(std::min(static_cast<int>(books.size()), maxBooks));

  for (const RecentBook& storedBook : books) {
    // Limit to maximum number of recent books
    if (recentBooks.size() >= maxBooks) {
      break;
    }

    RecentBook book = storedBook;
    if (RecentBooksStore::isMissing(book)) {
      continue;
    }

    // Once per entry: every helper below and the BookOrbit Home's tiles reuse it instead of
    // probing /.orbitink for the new and legacy cache directories again.
    book.cachePath = RecentBookData::cachePath(book);
    ensureReusableCoverPath(book);
    recentBooks.push_back(book);
  }
}

void HomeActivity::loadRecentCovers(int coverHeight) {
  recentsLoading = true;
  bool showingLoading = false;
  Rect popupRect;
  // Every thumbnail generation path shows progress before its ZIP/image work.
  auto showLoadingProgress = [&](const int value) {
    if (!showingLoading) {
      showingLoading = true;
      // Thumbnail generation may need a 32 KB contiguous inflate buffer. The
      // Home cover snapshot is only a redraw cache, so release it before ZIP
      // work. Keep it when every thumbnail already exists: navigation can then
      // restore the cover from RAM instead of decoding it from SD again.
      if (coverBuffer) {
        freeCoverBuffer();
        coverRendered = false;
      }
      popupRect = GUI.drawPopup(renderer, tr(STR_LOADING));
    }
    GUI.fillPopupProgress(renderer, popupRect, std::clamp(value, 0, 100));  // refreshes the panel itself
  };

  const bool isMinimal = isMinimalTheme();
  const Rect homeCover = isMinimal ? MinimalTheme::getHomeCoverRect(renderer) : Rect{};
  const size_t recentBookCount = recentBooks.size();
  const int progressIncrement = 90 / static_cast<int>(std::max<size_t>(1, recentBookCount));

  int progress = 0;
  for (size_t bookIdx = 0; bookIdx < recentBooks.size(); ++bookIdx) {
    RecentBook& book = recentBooks[bookIdx];
    if (!Storage.exists(book.path.c_str())) {
      progress++;
      continue;
    }
    ensureReusableCoverPath(book);
    if (!book.coverBmpPath.empty()) {
      // Generate the active theme's thumbnail size.
      const bool supportsExactHomeThumb = FsHelpers::hasEpubExtension(book.path);
      const bool useExactHomeThumb = isMinimal && supportsExactHomeThumb;
      // Never pass fully clipped bounds to converters: zero dimensions select
      // their default thumbnail size instead of the layout's image size.
      if (useExactHomeThumb && (homeCover.width <= 0 || homeCover.height <= 0)) continue;
      const std::string coverPath = useExactHomeThumb ? exactHomeCoverPath(book, homeCover)
                                                      : UITheme::getCoverThumbPath(book.coverBmpPath, coverHeight);
      if (coverPath.empty() || !Storage.exists(coverPath.c_str())) {
        if (FsHelpers::hasEpubExtension(book.path) && !Storage.exists(Epub::thumbFailurePath(coverPath).c_str())) {
          Epub epub(book.path, ORBITINK_DATA_DIR);
          showLoadingProgress(10 + progress * progressIncrement);
          if (!epub.load(true, true, Epub::XLocationLoadMode::Skip)) {
            LOG_ERR("HOME", "failed to load EPUB cache for thumb generation: %s", book.path.c_str());
            coverRendered = false;
            requestUpdate();
            progress++;
            continue;
          }
          const bool success = useExactHomeThumb
                                   ? epub.generateAdaptiveThumbBmp(homeCover.width, homeCover.height, &renderer,
                                                                   SETTINGS.getReaderFontId())
                                   : epub.generateThumbBmp(0, coverHeight, &renderer, SETTINGS.getReaderFontId());
          if (!success && !epub.hasCoverImage()) markCoverMissing(book);
          coverRendered = false;
          requestUpdate();
        }
      }
    }
    progress++;
  }

  recentsLoaded = true;
  recentsLoading = false;
}

void HomeActivity::onEnter() {
  {
    RenderLock lock(*this);
    filenameFontSystem.ensureLoaded(renderer);
  }

  Activity::onEnter();

  hasPlugins = SETTINGS.pluginsEnabled != 0;
  if (UITheme::hasBookOrbitHome()) {
    bookOrbitUi = makeUniqueNoThrow<BookOrbitHomeUi>(renderer, mappedInput);
    if (!bookOrbitUi) LOG_ERR("HOME", "Cannot allocate BookOrbit Home; using Minimal");
  }
  // Two directory listings that only the menus' Saved Items row needs. The BookOrbit
  // Home's pages never show it, only its fallback menu, so there they wait for that menu.
  savedItemsFlagsKnown = false;
  if (!bookOrbitUi) ensureSavedItemsFlags();

  selectorIndex = 0;
  lastHighlightedBookIndex = 0;
  minimalMenuOpen = false;
  minimalSuppressInitialFrontRelease = isMinimalTheme();
  backPressSeen = false;
  minimalMenuIndex = 0;
  minimalHomeNavIndex = -1;

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int recentBooksToLoad =
      bookOrbitUi ? BookOrbitHomeUi::MAX_BOOKS
                  : std::min(kMaxCachedBooks, std::max(metrics.homeRecentBooksCount, HOME_BOOK_SWAP_RECENT_COUNT));
  RECENT_BOOKS.ensureLoaded();
  loadRecentBooks(recentBooksToLoad);

  const auto selectInitialBook = [this, &metrics](const std::string& path) {
    if (path.empty()) {
      return false;
    }

    for (int i = 0; i < static_cast<int>(recentBooks.size()); ++i) {
      if (recentBooks[i].path == path) {
        if (metrics.homeRecentBooksCount == 1 && i > 0) {
          std::rotate(recentBooks.begin(), recentBooks.begin() + i, recentBooks.end());
          selectorIndex = 0;
          lastHighlightedBookIndex = 0;
        } else {
          selectorIndex = i;
          lastHighlightedBookIndex = i;
        }
        return true;
      }
    }
    return false;
  };

  if (!selectInitialBook(initialBookPath)) {
    selectInitialBook(APP_STATE.openEpubPath);
  }

  globalStats = GlobalReadingStats::load();
  showAllDevicesStats = GlobalReadingStats::hasSyncedStats();
  allDevicesGlobalStats = showAllDevicesStats ? GlobalReadingStats::loadAggregated(globalStats) : globalStats;
  updateHighlightedBookContext(bookOrbitUi != nullptr);
  if (bookOrbitUi) beginBookOrbitUi();

  if (initialMenuItem != HomeMenuItem::NONE && !bookOrbitUi) {
    const bool includeContinueReading = metrics.homeContinueReadingInMenu && !recentBooks.empty();
    const auto menuItems =
        buildSelectableHomeMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings, includeContinueReading);
    const int menuIndex = findMenuActionIndex(menuItems, homeActionForInitialMenuItem(initialMenuItem));
    if (menuIndex >= 0) {
      selectorIndex = getHomeMenuSelectionOffset(recentBooks) + menuIndex;
    }
  }

  if (isMinimalTheme() && initialMenuItem == HomeMenuItem::PLUGINS && hasPlugins) {
    ensureSavedItemsFlags();
    minimalMenuOpen = true;
    const auto menuItems = buildMinimalMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings);
    minimalMenuIndex = findMenuActionIndex(menuItems, HomeMenuAction::Plugins);
  }

  requestUpdate();
}

int HomeActivity::getHighlightedBookIndex() const {
  if (recentBooks.empty()) {
    return -1;
  }

  const int visibleBookCount = getVisibleRecentBookCount();
  const int highlightedBookIdx = (selectorIndex < visibleBookCount) ? selectorIndex : lastHighlightedBookIndex;
  return std::clamp(highlightedBookIdx, 0, visibleBookCount - 1);
}

int HomeActivity::getVisibleRecentBookCount() const { return ::getVisibleRecentBookCount(recentBooks); }

bool HomeActivity::canSwapHomeBook() const {
  return UITheme::getInstance().getMetrics().homeRecentBooksCount == 1 && recentBooks.size() > 1;
}

void HomeActivity::showNextRecentBookOnHome() {
  if (!canSwapHomeBook()) {
    return;
  }

  std::rotate(recentBooks.begin(), recentBooks.begin() + 1, recentBooks.end());
  selectorIndex = 0;
  lastHighlightedBookIndex = 0;
  updateHighlightedBookContext();
  invalidateCoverCache();
  requestUpdate();
}

std::string HomeActivity::getCurrentBookPath() const {
  const int idx = getHighlightedBookIndex();
  return idx >= 0 ? recentBooks[idx].path : std::string{};
}

std::string HomeActivity::getCurrentBookTitle() const {
  const int idx = getHighlightedBookIndex();
  return idx >= 0 ? recentBooks[idx].title : std::string{};
}

std::unique_ptr<Activity> HomeActivity::createFrontlightReadingStatsActivity() {
  const std::string path = APP_STATE.openEpubPath;
  const bool validEpub = FsHelpers::hasEpubExtension(path) && Storage.exists(path.c_str());
  std::string title = tr(STR_READING_STATS);
  float progress = -1.0f;
  if (validEpub) {
    const auto recent = std::find_if(recentBooks.begin(), recentBooks.end(),
                                     [&path](const RecentBook& book) { return book.path == path; });
    if (recent != recentBooks.end()) {
      title = recent->title;
      progress = RecentBookProgress::loadCachedEpubPercent(*recent);
    } else {
      const size_t slash = path.find_last_of('/');
      title = slash == std::string::npos ? path : path.substr(slash + 1);
    }
  }
  const std::string cachePath = validEpub ? Epub::cachePathForFilePath(path, ORBITINK_DATA_DIR) : std::string{};
  const bool showBookStats = validEpub && BookStatsTracking::isEnabled(cachePath);
  const BookReadingStats bookStats = showBookStats ? BookReadingStats::load(cachePath) : BookReadingStats{};
  if (!SETTINGS.shouldTrackReadingStats()) return {};
  if (!showBookStats) {
    title = tr(STR_READING_STATS);
    progress = -1.0f;
  }
  const GlobalReadingStats deviceStats = GlobalReadingStats::load();
  auto activity = GlobalReadingStats::hasSyncedStats()
                      ? makeUniqueNoThrow<BookStatsActivity>(
                            renderer, mappedInput, title, showBookStats ? cachePath : std::string{}, bookStats,
                            progress, false, 0, deviceStats, GlobalReadingStats::loadAggregated(deviceStats))
                      : makeUniqueNoThrow<BookStatsActivity>(renderer, mappedInput, title,
                                                             showBookStats ? cachePath : std::string{}, bookStats,
                                                             progress, false, 0, deviceStats);
  if (activity && showBookStats) activity->setSyncBookPath(path);
  return activity;
}

void HomeActivity::onFrontlightPanelOpened() {
  insetsBeforeFrontlightPanel = renderer.getCalibrationInsets();
  themeBeforeFrontlightPanel = SETTINGS.uiTheme;
  scaleBeforeFrontlightPanel = SETTINGS.uiScale;
  filenameFontBeforeFrontlightPanel = filenameFontSystem.fingerprint();
  statusSizeBeforeFrontlightPanel = SETTINGS.displayStatusBarTextSize;
  // Save the selection before changed theme metrics can reinterpret its index.
  initialBookPath = getCurrentBookPath();
}

void HomeActivity::onFrontlightPanelClosed() {
  if (themeBeforeFrontlightPanel != SETTINGS.uiTheme || scaleBeforeFrontlightPanel != SETTINGS.uiScale ||
      filenameFontBeforeFrontlightPanel != filenameFontSystem.fingerprint() ||
      statusSizeBeforeFrontlightPanel != SETTINGS.displayStatusBarTextSize ||
      insetsBeforeFrontlightPanel != renderer.getCalibrationInsets()) {
    // Drawer Settings keeps Home alive. Recreate its theme-specific controls,
    // cover snapshots and thumbnail loading state through the normal lifecycle.
    // ActivityManager owns the replacement; its heavy caches allocate onEnter,
    // after the outgoing Home has released its buffers in onExit.
    auto home = makeUniqueNoThrow<HomeActivity>(renderer, mappedInput, HomeMenuItem::NONE, HalDisplay::FAST_REFRESH,
                                                initialBookPath);
    if (home) {
      activityManager.replaceActivity(std::move(home));
      return;
    }
    LOG_ERR("HOME", "Cannot rebuild Home after layout change");
  }
  globalStats = GlobalReadingStats::load();
  showAllDevicesStats = GlobalReadingStats::hasSyncedStats();
  allDevicesGlobalStats = showAllDevicesStats ? GlobalReadingStats::loadAggregated(globalStats) : globalStats;
  // ActivityManager's pop path calls this hook under the RenderLock, which is
  // not recursive: locking it again here hangs the main loop for good (#107).
  updateHighlightedBookContext(true, RenderLockHeld::Yes);
  requestUpdate();
}

void HomeActivity::updateHighlightedBookContext(const bool allowChapterTitleRead, const RenderLockHeld lockHeld) {
  currentBookStats = BookReadingStats{};
  currentBookProgressPercent = -1.0f;
  currentBookChapterTitle.clear();

  const int idx = getHighlightedBookIndex();
  if (idx >= 0) {
    const RecentBook& book = recentBooks[idx];
    const bool isEpub = FsHelpers::hasEpubExtension(book.path);
    currentBookStats = RecentBookData::loadStats(book);
    currentBookProgressPercent = RecentBookData::loadProgress(book);
    if (isEpub && allowChapterTitleRead && UITheme::hasBookOrbitHome()) {
      currentBookChapterTitle = RecentBookData::loadEpubChapterTitle(book);
    }
  }

  hasReadingStats =
      SETTINGS.shouldTrackReadingStats() && (hasAnyBookStats(currentBookStats) || hasAnyGlobalStats(globalStats) ||
                                             (showAllDevicesStats && hasAnyGlobalStats(allDevicesGlobalStats)));

  // After the first paint the render task reads what begin() rewrites.
  if (bookOrbitUi && firstRenderDone) {
    if (lockHeld == RenderLockHeld::Yes) {
      beginBookOrbitUi();
    } else {
      RenderLock lock;
      beginBookOrbitUi();
    }
  }
}

void HomeActivity::beginBookOrbitUi() {
  BookOrbitHomeUi::Source source;
  source.books = &recentBooks;
  source.stats = showAllDevicesStats ? &allDevicesGlobalStats : &globalStats;
  source.currentBookStats = &currentBookStats;
  source.currentBookProgress = currentBookProgressPercent;
  source.chapterTitle = &currentBookChapterTitle;
  source.recentBookCount = RECENT_BOOKS.getBooks().size();
  source.localFinishedBooks = globalStats.completedBooks;
  bookOrbitUi->begin(source);
}

// Home can open while the button that left the previous screen is still down.
bool HomeActivity::waitingForInitialFrontRelease() {
  if (!minimalSuppressInitialFrontRelease) return false;
  if (mappedInput.getReleasedFrontButton() >= 0) {
    minimalSuppressInitialFrontRelease = false;
    return true;
  }
  if (isAnyFrontButtonPressed(mappedInput)) return true;
  minimalSuppressInitialFrontRelease = false;
  return false;
}

void HomeActivity::ensureSavedItemsFlags() {
  if (savedItemsFlagsKnown) return;
  // Directory scans only, no file parsing.
  hasBookmarks = BookmarkStore::hasAnyBookmarks();
  hasClippings = ClippingStore::hasAnyClippings();
  savedItemsFlagsKnown = true;
}

void HomeActivity::openMinimalMenu() {
  ensureSavedItemsFlags();
  const auto menuItems = buildMinimalMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings);
  minimalMenuOpen = true;
  minimalMenuIndex = std::max(0, findMenuActionIndex(menuItems, lastMinimalMenuAction));
  requestUpdate();
}

void HomeActivity::loopBookOrbitHome() {
  if (waitingForInitialFrontRelease()) return;
  // The portal saved pages: a shelf new to the snapshot is fetched now, as after Customize.
  if (BookOrbitHomePagesApi::takeSavedFromPortal() && syncNewBookOrbitShelves()) return;
  if (pendingEditorPopup != EditorPopup::None) {
    showPendingEditorPopup();
    return;
  }
  if (bookOrbitUi->drawing()) {
    loopBookOrbitDrawing();
    return;
  }
  if (bookOrbitUi->editing()) {
    loopBookOrbitEditor();
    return;
  }

  const auto movePage = [this](const int delta) {
    bookOrbitUi->movePage(delta);
    requestUpdate();
  };
  const auto openMenu = [this] { openMinimalMenu(); };

  int tapped = -1;
  if (mappedInput.wasItemTapped(tapped)) {
    if (tapped == BookOrbitHomeUi::TAP_PREVIOUS_PAGE) {
      movePage(-1);
    } else if (tapped == BookOrbitHomeUi::TAP_NEXT_PAGE) {
      movePage(1);
    } else if (tapped == BookOrbitHomeUi::TAP_NAV_HOME) {
      bookOrbitUi->showPage(0);
      requestUpdate();
    } else if (tapped == BookOrbitHomeUi::TAP_NAV_LIBRARY) {
      activityManager.goToLibraryTab();
    } else if (tapped == BookOrbitHomeUi::TAP_NAV_CATALOG) {
      activityManager.goToBookOrbitCatalog();
    } else if (tapped == BookOrbitHomeUi::TAP_NAV_SETTINGS) {
      activityManager.goToSettings();
    } else if (const auto* stop = bookOrbitUi->stopAt(tapped)) {
      activateBookOrbitStop(*stop);
    }
    return;
  }
  switch (mappedInput.wasSwipe()) {
    case MappedInputManager::SwipeDir::Left:
      movePage(1);
      return;
    case MappedInputManager::SwipeDir::Right:
      movePage(-1);
      return;
    case MappedInputManager::SwipeDir::Up:
      openMenu();
      return;
    case MappedInputManager::SwipeDir::Down:
      onSettingsOpen();
      return;
    case MappedInputManager::SwipeDir::None:
      break;
  }

  // A press seen here: the release that left the previous screen can arrive after Home opens.
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) backPressSeen = true;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) && backPressSeen) {
    openMenu();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (const auto* stop = bookOrbitUi->selectedStop()) activateBookOrbitStop(*stop);
    return;
  }
  // Left and Right turn pages, as swipes do; Up and Down walk the tiles of the page.
  if (mappedInput.wasPressed(MappedInputManager::Button::Left)) {
    movePage(-1);
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Right)) {
    movePage(1);
    return;
  }
  const auto moveSelection = [this](const int delta) {
    bookOrbitUi->moveSelection(delta);
    requestUpdate();
  };
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Up}, [&] { moveSelection(-1); });
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Down}, [&] { moveSelection(1); });
}

namespace {
// The Customize popup's choices, those that apply to the page on screen.
enum class CustomizeChoice : uint8_t { Edit, Rename, Reset, MoveLeft, MoveRight, Add, Delete, Layouts, Restore };
constexpr int kCustomizeChoiceCount = static_cast<int>(CustomizeChoice::Restore) + 1;

// A row of the widget list: a widget, or a shelf of that kind.
struct PickerRow {
  BookOrbitHomePages::Widget widget;
  BookOrbitHomeShelfKind shelf;
};

// The widget list's order: reading, then statistics, then the library, its shelves first.
// Collection and SmartScope open the list of those the last refresh saved.
constexpr PickerRow kPickerRows[] = {
    {BookOrbitHomePages::Widget::None, {}},
    {BookOrbitHomePages::Widget::CurrentBook, {}},
    {BookOrbitHomePages::Widget::AlsoReading, {}},
    {BookOrbitHomePages::Widget::Forecast, {}},
    {BookOrbitHomePages::Widget::Highlight, {}},
    {BookOrbitHomePages::Widget::Streak, {}},
    {BookOrbitHomePages::Widget::Week, {}},
    {BookOrbitHomePages::Widget::Goal, {}},
    {BookOrbitHomePages::Widget::Year, {}},
    {BookOrbitHomePages::Widget::TimeOfDay, {}},
    {BookOrbitHomePages::Widget::Weekdays, {}},
    {BookOrbitHomePages::Widget::Records, {}},
    {BookOrbitHomePages::Widget::Activity, {}},
    {BookOrbitHomePages::Widget::Badge, {}},
    {BookOrbitHomePages::Widget::Shelf, BookOrbitHomeShelfKind::DISCOVER},
    {BookOrbitHomePages::Widget::Shelf, BookOrbitHomeShelfKind::RECENTLY_ADDED},
    {BookOrbitHomePages::Widget::Shelf, BookOrbitHomeShelfKind::WANT_TO_READ},
    {BookOrbitHomePages::Widget::Shelf, BookOrbitHomeShelfKind::COLLECTION},
    {BookOrbitHomePages::Widget::Shelf, BookOrbitHomeShelfKind::SMART_SCOPE},
    {BookOrbitHomePages::Widget::Catalog, {}},
    {BookOrbitHomePages::Widget::Authors, {}},
    {BookOrbitHomePages::Widget::Series, {}},
    {BookOrbitHomePages::Widget::Card, {}},
    {BookOrbitHomePages::Widget::BookOrbit, {}},
};
constexpr int kPickerCount = static_cast<int>(sizeof(kPickerRows) / sizeof(kPickerRows[0]));
static_assert(kPickerCount == static_cast<int>(BookOrbitHomePages::Widget::Count) - 1 + BOOKORBIT_HOME_SHELF_KIND_COUNT,
              "Every widget, each kind of shelf, and Empty");

// What a new page starts from, in the order the list offers them.
constexpr BookOrbitHomePages::Template kNewPageTemplates[] = {
    BookOrbitHomePages::Template::Empty, BookOrbitHomePages::Template::Library, BookOrbitHomePages::Template::Stats};
constexpr int kNewPageTemplateCount = static_cast<int>(sizeof(kNewPageTemplates) / sizeof(kNewPageTemplates[0]));

// The tile sizes a layout's cell takes, as the widgets draw them.
struct TileSize {
  uint8_t columns;
  uint8_t rows;
};
constexpr TileSize kTileSizes[] = {{1, 1}, {2, 1}, {4, 1}, {2, 2}, {4, 2}};
constexpr int kTileSizeCount = static_cast<int>(sizeof(kTileSizes) / sizeof(kTileSizes[0]));
}  // namespace

// Opens over the menu, which closes once a choice is made. Every choice but Edit, Reset
// and the moves opens a list or the keyboard once the popup has closed; a move opens the
// popup again on it, so that Confirm moves the page on.
void HomeActivity::openBookOrbitCustomize(const int selectedMove) {
  if (!bookOrbitUi) return;
  std::array<CustomizeChoice, kCustomizeChoiceCount> choices{};
  std::array<const char*, kCustomizeChoiceCount> labels{};
  int count = 0;
  int selected = 0;
  const auto offer = [&](const CustomizeChoice choice, const StrId label) {
    choices[static_cast<size_t>(count)] = choice;
    labels[static_cast<size_t>(count++)] = I18N.get(label);
  };
  const auto offerMove = [&](const CustomizeChoice choice, const int delta, const StrId label) {
    if (bookOrbitUi->pageMoveTarget(delta) < 0) return;
    // The way the page last moved, or the other one once it reached an end.
    if (selectedMove != 0 && (delta == selectedMove || selected == 0)) selected = count;
    offer(choice, label);
  };
  const bool home = bookOrbitUi->isHomePage();
  offer(CustomizeChoice::Edit, StrId::STR_HOME_EDIT_PAGE);
  if (!home) offer(CustomizeChoice::Rename, StrId::STR_HOME_RENAME_PAGE);
  if (bookOrbitUi->pageCustomised()) offer(CustomizeChoice::Reset, StrId::STR_HOME_RESET_PAGE);
  offerMove(CustomizeChoice::MoveLeft, -1, StrId::STR_HOME_MOVE_PAGE_LEFT);
  offerMove(CustomizeChoice::MoveRight, 1, StrId::STR_HOME_MOVE_PAGE_RIGHT);
  if (bookOrbitUi->canAddPage()) offer(CustomizeChoice::Add, StrId::STR_HOME_ADD_PAGE);
  if (!home) offer(CustomizeChoice::Delete, StrId::STR_HOME_DELETE_PAGE);
  offer(CustomizeChoice::Layouts, StrId::STR_HOME_LAYOUTS);
  if (!bookOrbitUi->pagesAreDefault()) offer(CustomizeChoice::Restore, StrId::STR_HOME_RESTORE_PAGES);
  quickActionsPopup.show(tr(STR_HOME_CUSTOMIZE), labels.data(), count, selected, [this, choices](const int index) {
    minimalMenuOpen = false;
    minimalHomeNavIndex = -1;
    const CustomizeChoice choice = choices[static_cast<size_t>(index)];
    switch (choice) {
      case CustomizeChoice::Edit: {
        RenderLock lock;
        bookOrbitUi->startEditing();
        break;
      }
      case CustomizeChoice::MoveLeft:
      case CustomizeChoice::MoveRight: {
        const int delta = choice == CustomizeChoice::MoveLeft ? -1 : 1;
        {
          RenderLock lock;
          const int page = bookOrbitUi->movePageOnScreen(delta);
          if (page >= 0) {
            reloadBookOrbitPages();
            bookOrbitUi->showPage(page);
          }
        }
        pendingPageMove = delta;
        pendingEditorPopup = EditorPopup::Customize;
        break;
      }
      case CustomizeChoice::Restore:
        pendingEditorPopup = EditorPopup::RestorePages;
        break;
      case CustomizeChoice::Reset: {
        {
          RenderLock lock;
          bookOrbitUi->resetPage();
          reloadBookOrbitPages();
        }
        // A page reset to the settings' shelves can list one not fetched.
        if (syncNewBookOrbitShelves()) return;
        break;
      }
      case CustomizeChoice::Rename:
        pendingEditorPopup = EditorPopup::RenamePage;
        break;
      case CustomizeChoice::Add:
        pendingEditorPopup = EditorPopup::NewPage;
        break;
      case CustomizeChoice::Delete:
        pendingEditorPopup = EditorPopup::DeletePage;
        break;
      case CustomizeChoice::Layouts:
        pendingEditorPopup = EditorPopup::Layouts;
        break;
    }
    requestUpdate();
  });
  requestUpdate();
}

// The pages changed on the card: lay them out again, and prepare the covers they now
// draw. What they show did not change, so nothing else is read again. Called under the
// render lock.
void HomeActivity::reloadBookOrbitPages() {
  bookOrbitUi->reloadPages();
  recentsLoaded = false;
}

// Up and Down walk the slots, Left and Right the layouts; Confirm or a tap on a slot
// chooses its widget, and Back or the footer's middle ends the edit.
void HomeActivity::loopBookOrbitEditor() {
  const auto changeLayout = [this](const int delta) {
    {
      RenderLock lock;
      bookOrbitUi->changeLayout(delta);
    }
    requestUpdate();
  };
  int tapped = -1;
  if (mappedInput.wasItemTapped(tapped)) {
    if (tapped == BookOrbitHomeUi::TAP_PREVIOUS_PAGE) {
      changeLayout(-1);
    } else if (tapped == BookOrbitHomeUi::TAP_NEXT_PAGE) {
      changeLayout(1);
    } else if (tapped == BookOrbitHomeUi::TAP_DONE) {
      finishBookOrbitEdit();
    } else if (const auto* stop = bookOrbitUi->stopAt(tapped)) {
      openBookOrbitWidgetPicker(stop->arg);
    }
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) backPressSeen = true;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) && backPressSeen) {
    finishBookOrbitEdit();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (const auto* stop = bookOrbitUi->selectedStop()) openBookOrbitWidgetPicker(stop->arg);
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Left)) {
    changeLayout(-1);
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Right)) {
    changeLayout(1);
    return;
  }
  const auto moveSelection = [this](const int delta) {
    bookOrbitUi->moveSelection(delta);
    requestUpdate();
  };
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Up}, [&] { moveSelection(-1); });
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Down}, [&] { moveSelection(1); });
}

// Empty, then every widget, the one in the slot selected.
void HomeActivity::openBookOrbitWidgetPicker(const int slot) {
  std::array<const char*, kPickerCount> labels{};
  int current = 0;
  const BookOrbitHomePages::Widget shown = bookOrbitUi->slotWidget(slot);
  const BookOrbitHomeShelfSource* shelf = bookOrbitUi->slotShelf(slot);
  for (int i = 0; i < kPickerCount; i++) {
    const PickerRow& row = kPickerRows[i];
    const bool isShelf = row.widget == BookOrbitHomePages::Widget::Shelf;
    labels[static_cast<size_t>(i)] =
        I18N.get(isShelf ? BookOrbitHomeText::shelfKindName(row.shelf) : BookOrbitHomeText::widgetName(row.widget));
    if (row.widget == shown && (!isShelf || (shelf != nullptr && shelf->kind == row.shelf))) current = i;
  }
  quickActionsPopup.show(tr(STR_HOME_WIDGET), labels.data(), kPickerCount, current, [this, slot](const int index) {
    const PickerRow& row = kPickerRows[index];
    if (row.widget != BookOrbitHomePages::Widget::Shelf) {
      RenderLock lock;
      bookOrbitUi->setSlotWidget(slot, row.widget);
    } else if (isNamedHomeShelfKind(row.shelf)) {
      pendingEditorPopup =
          row.shelf == BookOrbitHomeShelfKind::COLLECTION ? EditorPopup::Collections : EditorPopup::SmartScopes;
      pendingEditorSlot = slot;
    } else {
      BookOrbitHomeShelfSource source;
      source.kind = row.shelf;
      chooseBookOrbitShelf(slot, source);
    }
    requestUpdate();
  });
  requestUpdate();
}

// The collections or SmartScopes the last refresh saved, the slot's own selected, then
// a refresh of the lists, which saves the page before its network boot.
void HomeActivity::openBookOrbitShelfList(const int slot, const BookOrbitHomeShelfKind kind) {
  BookOrbitHomeStore::loadShelfOptions(kind, shelfOptions);
  const bool canRefresh = BOOKORBIT_STORE.hasCredentials();
  // Pointers into shelfOptions and the translations, which the popup copies: 260 bytes of
  // stack for the longest list, on the main loop.
  std::array<const char*, BookOrbitHomeStore::MAX_SHELF_OPTIONS + 1> labels{};
  const BookOrbitHomeShelfSource* shown = bookOrbitUi->slotShelf(slot);
  int count = 0;
  int current = 0;
  for (const BookOrbitHomeShelfSource& option : shelfOptions) {
    if (shown != nullptr && shown->sameAs(option)) current = count;
    labels[static_cast<size_t>(count++)] = option.name[0] != '\0' ? option.name : option.id;
  }
  const int options = count;
  if (canRefresh) labels[static_cast<size_t>(count++)] = tr(STR_HOME_REFRESH_LISTS);
  const char* title = kind == BookOrbitHomeShelfKind::COLLECTION ? tr(STR_HOME_COLLECTION) : tr(STR_HOME_SMART_SCOPE);
  quickActionsPopup.show(title, labels.data(), count, current, [this, slot, options](const int index) {
    if (index < options) {
      const BookOrbitHomeShelfSource source = shelfOptions[static_cast<size_t>(index)];
      std::vector<BookOrbitHomeShelfSource>().swap(shelfOptions);
      chooseBookOrbitShelf(slot, source);
      requestUpdate();
      return;
    }
    std::vector<BookOrbitHomeShelfSource>().swap(shelfOptions);
    {
      RenderLock lock;
      bookOrbitUi->finishEditing();
    }
    LOG_INF("HOME", "Refreshing the shelf lists from Customize");
    silentRestartToNetwork(NetworkBootTarget::BOOKORBIT_HOME_SHELVES);
  });
  if (options > 0) quickActionsPopup.setDividerAfterOption(options - 1);
  requestUpdate();
}

// Called from a popup's callback: a refusal opens its message once that popup has closed.
void HomeActivity::chooseBookOrbitShelf(const int slot, const BookOrbitHomeShelfSource& source) {
  bool chosen = false;
  {
    RenderLock lock;
    chosen = bookOrbitUi->setSlotShelf(slot, source);
  }
  if (!chosen) pendingEditorPopup = EditorPopup::ShelfLimit;
}

void HomeActivity::showPendingEditorPopup() {
  const EditorPopup popup = pendingEditorPopup;
  pendingEditorPopup = EditorPopup::None;
  switch (popup) {
    case EditorPopup::Customize:
      return openBookOrbitCustomize(pendingPageMove);
    case EditorPopup::Collections:
      return openBookOrbitShelfList(pendingEditorSlot, BookOrbitHomeShelfKind::COLLECTION);
    case EditorPopup::SmartScopes:
      return openBookOrbitShelfList(pendingEditorSlot, BookOrbitHomeShelfKind::SMART_SCOPE);
    case EditorPopup::ShelfLimit:
      return showBookOrbitMessage(StrId::STR_HOME_SHELF_LIMIT);
    case EditorPopup::NewPage:
      return openBookOrbitNewPage();
    case EditorPopup::NamePage:
      return openBookOrbitPageName(false);
    case EditorPopup::RenamePage:
      return openBookOrbitPageName(true);
    case EditorPopup::DeletePage:
      return openBookOrbitPageDeletion();
    case EditorPopup::RestorePages:
      return openBookOrbitRestorePages();
    case EditorPopup::Layouts:
      return openBookOrbitLayouts();
    case EditorPopup::LayoutActions:
      return openBookOrbitLayoutActions(pendingEditorLayout);
    case EditorPopup::LayoutName:
      return openBookOrbitLayoutName(pendingEditorLayout);
    case EditorPopup::LayoutInUse:
      return showBookOrbitMessage(StrId::STR_HOME_LAYOUT_IN_USE);
    case EditorPopup::TileLimit:
      return showBookOrbitMessage(StrId::STR_HOME_TILE_LIMIT);
    case EditorPopup::None:
      break;
  }
}

void HomeActivity::showBookOrbitMessage(const StrId message) {
  const char* ok = tr(STR_OK);
  quickActionsPopup.show(I18N.get(message), &ok, 1, 0, [](int) {});
  requestUpdate();
}

// Saves a changed page, then lays the pages out again; the covers it draws at a new size
// are prepared by the next render, Wi-Fi off.
void HomeActivity::finishBookOrbitEdit() {
  bool saved = false;
  {
    RenderLock lock;
    saved = bookOrbitUi->finishEditing();
    if (saved) reloadBookOrbitPages();
  }
  if (saved && syncNewBookOrbitShelves()) return;
  requestUpdate();
}

// A page now lists a shelf the snapshot lacks: the Home's sync fetches it at once, rather
// than its title waiting alone until the next sleep. True when that restart is under way.
bool HomeActivity::syncNewBookOrbitShelves() {
  if (!BOOKORBIT_STORE.hasCredentials() || bookOrbitUi->shelvesSynced()) return false;
  LOG_INF("HOME", "Home shelves changed: syncing the Home");
  return silentRestartToNetwork(NetworkBootTarget::BOOKORBIT_HOME_REFRESH);
}

// What the new page starts from: the templates a page of which would show now.
void HomeActivity::openBookOrbitNewPage() {
  std::array<BookOrbitHomePages::Template, kNewPageTemplateCount> templates{};
  std::array<const char*, kNewPageTemplateCount> labels{};
  int count = 0;
  for (const BookOrbitHomePages::Template origin : kNewPageTemplates) {
    if (!bookOrbitUi->templateShown(origin)) continue;
    templates[static_cast<size_t>(count)] = origin;
    labels[static_cast<size_t>(count++)] = origin == BookOrbitHomePages::Template::Library ? tr(STR_LIBRARY)
                                           : origin == BookOrbitHomePages::Template::Stats ? tr(STR_HOME_STATS)
                                                                                           : tr(STR_HOME_EMPTY_PAGE);
  }
  quickActionsPopup.show(tr(STR_HOME_NEW_PAGE), labels.data(), count, 0, [this, templates](const int index) {
    pendingPageTemplate = templates[static_cast<size_t>(index)];
    pendingEditorPopup = EditorPopup::NamePage;
    requestUpdate();
  });
  requestUpdate();
}

// The keyboard, from the page's name or the new page's. A new page is added once named,
// after the one on screen, which it replaces there; one started empty opens in the
// editor. Back on the keyboard adds nothing.
void HomeActivity::openBookOrbitPageName(const bool renaming) {
  char name[BookOrbitHomePages::kNameSize];
  if (renaming) {
    bookOrbitUi->pageName(bookOrbitUi->pageOnScreen(), name, sizeof(name));
  } else {
    bookOrbitUi->newPageName(pendingPageTemplate, name, sizeof(name));
  }
  const BookOrbitHomePages::Template origin = pendingPageTemplate;
  startActivityForResult(std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_HOME_PAGE_NAME), name,
                                                                 BookOrbitHomePages::kNameSize - 1, InputType::Text),
                         [this, renaming, origin](const ActivityResult& result) {
                           if (result.isCancelled || !bookOrbitUi) return;
                           const std::string& text = std::get<KeyboardResult>(result.data).text;
                           bool added = false;
                           {
                             RenderLock lock;
                             if (renaming) {
                               bookOrbitUi->renamePage(text.c_str());
                             } else {
                               const int page = bookOrbitUi->addPage(origin, text.c_str());
                               added = page >= 0;
                               if (added) {
                                 reloadBookOrbitPages();
                                 bookOrbitUi->showPage(page);
                                 if (origin == BookOrbitHomePages::Template::Empty) bookOrbitUi->startEditing();
                               }
                             }
                           }
                           // A Library page lists the settings' shelves, which can be new to the snapshot.
                           if (added && !bookOrbitUi->editing() && syncNewBookOrbitShelves()) return;
                           requestUpdate();
                         });
}

// Asked first, Cancel selected: the page's widgets go with it.
void HomeActivity::openBookOrbitPageDeletion() {
  char name[BookOrbitHomePages::kNameSize];
  bookOrbitUi->pageName(bookOrbitUi->pageOnScreen(), name, sizeof(name));
  const std::array<const char*, 2> labels{tr(STR_HOME_DELETE_PAGE), tr(STR_CANCEL)};
  quickActionsPopup.show(name, labels.data(), static_cast<int>(labels.size()), 1, [this](const int index) {
    if (index == 0) {
      RenderLock lock;
      bookOrbitUi->deletePage();
      reloadBookOrbitPages();
    }
    requestUpdate();
  });
  requestUpdate();
}

// Asked first, Cancel selected: every page and layout goes. The Library page then lists
// the settings' shelves, which can be new to the snapshot.
void HomeActivity::openBookOrbitRestorePages() {
  const std::array<const char*, 2> labels{tr(STR_HOME_RESTORE_PAGES), tr(STR_CANCEL)};
  quickActionsPopup.show(tr(STR_HOME_RESTORE_PAGES_ASK), labels.data(), static_cast<int>(labels.size()), 1,
                         [this](const int index) {
                           if (index != 0) return requestUpdate();
                           {
                             RenderLock lock;
                             bookOrbitUi->restoreDefaults();
                             reloadBookOrbitPages();
                             bookOrbitUi->showPage(0);
                           }
                           if (syncNewBookOrbitShelves()) return;
                           requestUpdate();
                         });
  requestUpdate();
}

// The layouts drawn so far, then a new one while there is room.
void HomeActivity::openBookOrbitLayouts() {
  constexpr int kLayouts = BookOrbitHomePages::kMaxCustomLayouts;
  std::array<std::array<char, BookOrbitHomePages::kNameSize>, kLayouts> names{};
  std::array<int, kLayouts + 1> indices{};
  std::array<const char*, kLayouts + 1> labels{};
  int count = 0;
  for (int i = 0; i < kLayouts; i++) {
    if (!bookOrbitUi->customLayoutExists(i)) continue;
    bookOrbitUi->customLayoutName(i, names[static_cast<size_t>(count)].data(), names[0].size());
    indices[static_cast<size_t>(count)] = i;
    labels[static_cast<size_t>(count)] = names[static_cast<size_t>(count)].data();
    count++;
  }
  const int drawn = count;
  if (bookOrbitUi->canAddLayout()) {
    indices[static_cast<size_t>(count)] = -1;
    labels[static_cast<size_t>(count++)] = tr(STR_HOME_NEW_LAYOUT);
  }
  quickActionsPopup.show(tr(STR_HOME_LAYOUTS), labels.data(), count, 0, [this, indices, drawn](const int index) {
    const int layout = indices[static_cast<size_t>(index)];
    if (index < drawn) {
      pendingEditorLayout = layout;
      pendingEditorPopup = EditorPopup::LayoutActions;
      requestUpdate();
      return;
    }
    startBookOrbitDrawing(-1);
  });
  if (drawn > 0 && count > drawn) quickActionsPopup.setDividerAfterOption(drawn - 1);
  requestUpdate();
}

void HomeActivity::openBookOrbitLayoutActions(const int index) {
  char title[BookOrbitHomePages::kNameSize];
  bookOrbitUi->customLayoutName(index, title, sizeof(title));
  const std::array<const char*, 3> labels{tr(STR_HOME_EDIT_TILES), tr(STR_HOME_RENAME_LAYOUT),
                                          tr(STR_HOME_DELETE_LAYOUT)};
  quickActionsPopup.show(title, labels.data(), static_cast<int>(labels.size()), 0, [this, index](const int choice) {
    if (choice == 0) return startBookOrbitDrawing(index);
    if (choice == 1) {
      pendingEditorLayout = index;
      pendingEditorPopup = EditorPopup::LayoutName;
    } else if (bookOrbitUi->layoutInUse(index)) {
      LOG_INF("HOME", "Keeping custom layout %d: a page uses it", index + 1);
      pendingEditorPopup = EditorPopup::LayoutInUse;
    } else {
      RenderLock lock;
      bookOrbitUi->deleteLayout(index);
    }
    requestUpdate();
  });
  requestUpdate();
}

// The keyboard, from the layout's name; Back keeps it.
void HomeActivity::openBookOrbitLayoutName(const int index) {
  char name[BookOrbitHomePages::kNameSize];
  bookOrbitUi->customLayoutName(index, name, sizeof(name));
  startActivityForResult(std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_HOME_LAYOUT_NAME), name,
                                                                 BookOrbitHomePages::kNameSize - 1, InputType::Text),
                         [this, index](const ActivityResult& result) {
                           if (result.isCancelled || !bookOrbitUi) return;
                           const std::string& text = std::get<KeyboardResult>(result.data).text;
                           {
                             RenderLock lock;
                             bookOrbitUi->renameLayout(index, text.c_str());
                           }
                           requestUpdate();
                         });
}

void HomeActivity::startBookOrbitDrawing(const int index) {
  {
    RenderLock lock;
    if (!bookOrbitUi->startDrawing(index)) LOG_ERR("HOME", "Cannot draw custom layout %d", index + 1);
  }
  requestUpdate();
}

// The four buttons move over the cells; Confirm or a tap on a cell chooses the tile
// there, and Back or the footer's middle ends the drawing.
void HomeActivity::loopBookOrbitDrawing() {
  int tapped = -1;
  if (mappedInput.wasItemTapped(tapped)) {
    if (tapped == BookOrbitHomeUi::TAP_DONE) {
      finishBookOrbitDrawing();
    } else if (const auto* stop = bookOrbitUi->stopAt(tapped)) {
      openBookOrbitTileSizes(stop->arg);
    }
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) backPressSeen = true;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) && backPressSeen) {
    finishBookOrbitDrawing();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (const auto* stop = bookOrbitUi->selectedStop()) openBookOrbitTileSizes(stop->arg);
    return;
  }
  const auto moveCell = [this](const int columns, const int rows) {
    {
      RenderLock lock;
      bookOrbitUi->moveCell(columns, rows);
    }
    requestUpdate();
  };
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Left}, [&] { moveCell(-1, 0); });
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Right}, [&] { moveCell(1, 0); });
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Up}, [&] { moveCell(0, -1); });
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Down}, [&] { moveCell(0, 1); });
}

// The sizes, the cell's tile's selected, then its removal.
void HomeActivity::openBookOrbitTileSizes(const int cell) {
  const BookOrbitHomePages::Slot tile = bookOrbitUi->cellTile(cell);
  std::array<std::array<char, 8>, kTileSizeCount> sizes{};
  std::array<const char*, kTileSizeCount + 1> labels{};
  int current = 0;
  for (int i = 0; i < kTileSizeCount; i++) {
    const TileSize& size = kTileSizes[i];
    BookOrbitHomeText::formatTileSize(size.columns, size.rows, sizes[static_cast<size_t>(i)].data(), sizes[0].size());
    labels[static_cast<size_t>(i)] = sizes[static_cast<size_t>(i)].data();
    if (size.columns == tile.columns && size.rows == tile.rows) current = i;
  }
  int count = kTileSizeCount;
  if (tile.columns > 0) labels[static_cast<size_t>(count++)] = tr(STR_HOME_REMOVE_TILE);
  quickActionsPopup.show(tr(STR_HOME_TILE_SIZE), labels.data(), count, current, [this, cell](const int index) {
    bool placed = true;
    {
      RenderLock lock;
      if (index < kTileSizeCount) {
        placed = bookOrbitUi->placeTile(cell, kTileSizes[index].columns, kTileSizes[index].rows);
      } else {
        bookOrbitUi->removeTile(cell);
      }
    }
    if (!placed) pendingEditorPopup = EditorPopup::TileLimit;
    requestUpdate();
  });
  if (count > kTileSizeCount) quickActionsPopup.setDividerAfterOption(kTileSizeCount - 1);
  requestUpdate();
}

// Saves a changed layout; the pages it lays out draw their covers at their new sizes.
void HomeActivity::finishBookOrbitDrawing() {
  {
    RenderLock lock;
    if (bookOrbitUi->finishDrawing()) reloadBookOrbitPages();
  }
  requestUpdate();
}

void HomeActivity::activateBookOrbitStop(const BookOrbitHomeUi::Stop& stop) {
  switch (stop.action) {
    case BookOrbitHomeUi::Action::OpenBook:
      if (stop.arg < recentBooks.size()) onSelectBook(recentBooks[stop.arg].path);
      break;
    case BookOrbitHomeUi::Action::OpenLibrary:
      onLibraryOpen();
      break;
    case BookOrbitHomeUi::Action::OpenStats:
      onReadingStatsOpen();
      break;
    case BookOrbitHomeUi::Action::OpenStatistics:
      onStatisticsOpen();
      break;
    case BookOrbitHomeUi::Action::OpenSavedItems:
      onSavedItemsOpen();
      break;
    case BookOrbitHomeUi::Action::OpenCatalogBook: {
      const BookOrbitHomeBook* book = bookOrbitUi->catalogBook(stop.arg);
      if (book == nullptr) break;
      std::string path;
      const bool onCard = BookOrbitDownloadIndex::lookup(book->id, path);
      if (onCard) {
        onSelectBook(path);
      } else {
        BookOrbitCatalogLink link;
        link.bookId = book->id;
        link.title = book->title;
        activityManager.goToBookOrbitCatalog(std::move(link));
      }
      break;
    }
    case BookOrbitHomeUi::Action::OpenCatalog:
      activityManager.goToBookOrbitCatalog();
      break;
    case BookOrbitHomeUi::Action::OpenAuthors:
    case BookOrbitHomeUi::Action::OpenSeries: {
      const bool authors = stop.action == BookOrbitHomeUi::Action::OpenAuthors;
      BookOrbitCatalogLink link;
      link.sectionId = authors ? "authors" : "series";
      link.title = authors ? tr(STR_HOME_AUTHORS) : tr(STR_HOME_SERIES);
      activityManager.goToBookOrbitCatalog(std::move(link));
      break;
    }
    case BookOrbitHomeUi::Action::OpenContinueReading: {
      BookOrbitCatalogLink link;
      link.sectionId = "continue-reading";
      link.title = tr(STR_CONTINUE_READING);
      activityManager.goToBookOrbitCatalog(std::move(link));
      break;
    }
    case BookOrbitHomeUi::Action::Refresh:
      silentRestartToNetwork(NetworkBootTarget::BOOKORBIT_HOME_REFRESH);
      break;
    case BookOrbitHomeUi::Action::EditSlot:  // the editor's own
    case BookOrbitHomeUi::Action::None:
      break;
  }
}

void HomeActivity::loadBookOrbitThumbnails() {
  recentsLoading = true;
  bool showingLoading = false;
  Rect popupRect;
  const auto showLoadingProgress = [&](const int value) {
    if (!showingLoading) {
      showingLoading = true;
      popupRect = GUI.drawPopup(renderer, tr(STR_LOADING));
    }
    GUI.fillPopupProgress(renderer, popupRect, value);
    renderer.displayBuffer();
  };
  using CoverPlan = BookOrbitHomeStore::CoverPlan;
  // About 600 bytes, beside the EPUB loads below on the loop task's stack.
  const auto planned = makeUniqueNoThrow<CoverPlan>();
  if (!planned) {
    LOG_ERR("HOME", "Cannot allocate the cover plan (%u bytes)", static_cast<unsigned>(sizeof(CoverPlan)));
    recentsLoaded = true;
    recentsLoading = false;
    return;
  }
  bookOrbitUi->coverPlan(*planned);
  const CoverPlan& plan = *planned;
  const int count = std::min(static_cast<int>(recentBooks.size()), BookOrbitHomeUi::MAX_BOOKS);
  // The recent books a planned size draws: the first at the current book's sizes, the
  // others at the rows'. The shelves are the server's.
  const auto plannedBooks = [count](const CoverPlan::Size& size, int& first) {
    first = size.list == CoverPlan::List::CurrentBook ? 0 : 1;
    if (size.list != CoverPlan::List::CurrentBook && size.list != CoverPlan::List::Rows) return 0;
    return std::max(0, std::min(count, first + size.books) - first);
  };
  int total = 0;
  for (int s = 0; s < plan.count; s++) {
    int first = 0;
    total += plannedBooks(plan.sizes[static_cast<size_t>(s)], first);
  }
  int done = 0;
  bool coversWritten = false;
  for (int s = 0; s < plan.count; s++) {
    const CoverPlan::Size& size = plan.sizes[static_cast<size_t>(s)];
    int first = 0;
    const int books = plannedBooks(size, first);
    for (int i = first; i < first + books; i++, done++) {
      RecentBook& book = recentBooks[static_cast<size_t>(i)];
      // loadRecentBooks() left out missing files; a load below fails cleanly on one deleted since.
      if (book.coverState == RecentBook::CoverState::Missing) continue;
      const std::string path = BookOrbitHomeUi::coverPath(book, size.width, size.height);
      // A cover the paint just drew from this file needs no probe of the card.
      if (path.empty() || bookOrbitUi->coverPainted(path.c_str()) || Storage.exists(path.c_str())) continue;
      // A cover that failed to convert at this size stays failed: loading the book again on
      // every Home visit and start would only show the popup and redo the same failure.
      if (Storage.exists(Epub::thumbFailurePath(path).c_str())) continue;
      showLoadingProgress(100 * done / total);
      coversWritten = true;
      if (FsHelpers::hasEpubExtension(book.path)) {
        Epub epub(book.path, Epub::ResolvedCachePath{RecentBookData::cachePath(book)});
        if (!epub.load(true, true, Epub::XLocationLoadMode::Skip)) {
          LOG_ERR("HOME", "Cannot load EPUB cache for thumbnail: %s", book.path.c_str());
          continue;
        }
        if (!epub.generateAdaptiveThumbBmp(size.width, size.height, &renderer, SETTINGS.getReaderFontId()) &&
            !epub.hasCoverImage()) {
          markCoverMissing(book);
        }
      }
    }
  }
  // Server covers at a size not decoded yet: a sync had no heap for them, or a page draws
  // them at a new size. Wi-Fi is off here, and nothing but a thumbnail generation
  // competes for the heap. One pass over the snapshot Home already holds; the store skips
  // it when the last pass found every cover in place.
  if (const BookOrbitHomeSnapshot* snapshot = bookOrbitUi->snapshot()) {
    auto showDecoding = [&showLoadingProgress] { showLoadingProgress(100); };
    using ShowDecoding = decltype(showDecoding);
    const bool decoded = BookOrbitHomeStore::decodePendingCovers(
        nullptr, plan, snapshot, [](void* context) { (*static_cast<ShowDecoding*>(context))(); }, &showDecoding);
    coversWritten = coversWritten || decoded;
  }
  // The painted covers outlive begin(), and a file now stands where none did.
  if (coversWritten) bookOrbitUi->coversChanged();
  recentsLoaded = true;
  recentsLoading = false;
  // The popup is still in the framebuffer, and BookOrbitHomeUi repaints when it finds that.
  if (showingLoading) requestUpdate();
}

void HomeActivity::onExit() {
  Activity::onExit();

  bookOrbitUi.reset();
  freeCoverBuffer();
}

bool HomeActivity::storeCoverBuffer() {
  // render() must have already set the cover rect; without it we'd be back to
  // cloning the whole framebuffer.
  if (coverRectW <= 0 || coverRectH <= 0) return false;
  freeCoverBuffer();
  const size_t needed = renderer.getRegionByteSize(coverRectX, coverRectY, coverRectW, coverRectH);
  if (needed == 0) return false;
  if (ESP.getFreeHeap() < needed || ESP.getMaxAllocHeap() < needed) {
    LOG_DBG("HOME", "Skipping cover buffer cache (%zu bytes, free=%u, maxAlloc=%u)", needed, ESP.getFreeHeap(),
            ESP.getMaxAllocHeap());
    return false;
  }
  coverBuffer = static_cast<uint8_t*>(malloc(needed));
  if (!coverBuffer) {
    LOG_ERR("HOME", "OOM: cover buffer (%u bytes)", (unsigned)needed);
    return false;
  }
  coverBufferSize = needed;
  if (!renderer.copyRegionToBuffer(coverRectX, coverRectY, coverRectW, coverRectH, coverBuffer, coverBufferSize)) {
    free(coverBuffer);
    coverBuffer = nullptr;
    coverBufferSize = 0;
    return false;
  }
  coverBufferInverted = SETTINGS.screenInverted != 0;
  return true;
}

bool HomeActivity::restoreCoverBuffer() {
  if (!coverBuffer || coverRectW <= 0 || coverRectH <= 0) return false;
  return renderer.copyBufferToRegion(coverRectX, coverRectY, coverRectW, coverRectH, coverBuffer, coverBufferSize);
}

void HomeActivity::freeCoverBuffer() {
  if (coverBuffer) {
    free(coverBuffer);
    coverBuffer = nullptr;
  }
  coverBufferSize = 0;
  coverBufferStored = false;
}

void HomeActivity::invalidateCoverCache() {
  coverRendered = false;
  freeCoverBuffer();
}

void HomeActivity::invalidatePolarityMismatchedCaches() {
  const bool darkModeEnabled = SETTINGS.screenInverted != 0;
  if (coverBufferStored && coverBufferInverted != darkModeEnabled) {
    invalidateCoverCache();
  }
}

void HomeActivity::loop() {
  if (quickActionsLongPowerHandled) {
    if (!mappedInput.isPressed(MappedInputManager::Button::Power)) {
      quickActionsLongPowerHandled = false;
    }
    return;
  }

  if (SETTINGS.longPwrBtn == CrossPointSettings::SHORT_PWRBTN::QUICK_ACTIONS &&
      mappedInput.isPressed(MappedInputManager::Button::Power) &&
      mappedInput.getHeldTime() >= SETTINGS.getPowerButtonLongPressDuration()) {
    quickActionsLongPowerHandled = true;
    handleShortcutAction(CrossPointSettings::SHORT_PWRBTN::QUICK_ACTIONS);
    return;
  }

  if (quickActionsPopup.handleInput(mappedInput, [this] { requestUpdate(); })) return;

  if (bookOrbitUi && !minimalMenuOpen) {
    loopBookOrbitHome();
    return;
  }

  if (isMinimalTheme()) {
    const int pressedFrontButton = mappedInput.getPressedFrontButton();
    const int releasedFrontButton = mappedInput.getReleasedFrontButton();

    if (waitingForInitialFrontRelease()) return;

    if (homeBookSwapLongPressHandled) {
      if (releasedFrontButton == HalGPIO::BTN_BACK || !mappedInput.isFrontButtonPressed(HalGPIO::BTN_BACK)) {
        homeBookSwapLongPressHandled = false;
      }
      return;
    }

    if (minimalMenuOpen) {
      const auto menuItems = buildMinimalMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings);
      const int menuCount = static_cast<int>(menuItems.size());
      if (menuCount <= 0) {
        minimalMenuOpen = false;
        minimalHomeNavIndex = -1;
        requestUpdate();
        return;
      }

      if (minimalMenuIndex >= menuCount) {
        minimalMenuIndex = menuCount - 1;
      }

      auto activateMinimalMenuAction = [this, &menuItems]() {
        lastMinimalMenuAction = menuItems[minimalMenuIndex].action;
        switch (menuItems[minimalMenuIndex].action) {
          case HomeMenuAction::BrowseFiles:
            onFileBrowserOpen();
            break;
          case HomeMenuAction::Library:
            onLibraryOpen();
            break;
          case HomeMenuAction::Plugins:
            onPluginsOpen();
            break;
          case HomeMenuAction::BookOrbitCatalog:
            activityManager.goToBookOrbitCatalog();
            break;
          case HomeMenuAction::ReadingStats:
            onReadingStatsOpen();
            break;
          case HomeMenuAction::Bookmarks:
            onSavedItemsOpen();
            break;
          case HomeMenuAction::FileTransfer:
            onFileTransferOpen();
            break;
          case HomeMenuAction::Settings:
            onSettingsOpen();
            break;
          case HomeMenuAction::CustomizeHome:
            openBookOrbitCustomize();
            break;
          case HomeMenuAction::ContinueReading:
            break;
        }
      };

      int touchedMenuIndex = -1;
      if (mappedInput.wasItemTouchedDown(touchedMenuIndex) && touchedMenuIndex >= 0 && touchedMenuIndex < menuCount) {
        if (minimalMenuIndex != touchedMenuIndex) {
          minimalMenuIndex = touchedMenuIndex;
          requestUpdate();
        }
        return;
      }
      if (mappedInput.wasItemTapped(touchedMenuIndex) && touchedMenuIndex >= 0 && touchedMenuIndex < menuCount) {
        minimalMenuIndex = touchedMenuIndex;
        activateMinimalMenuAction();
        return;
      }

      int touchX = 0;
      int touchY = 0;
      // OrbitInk Menu: its navigation bar works as on every top-level screen; Home closes
      // the Menu (0.1.0-beta.1 report).
      if (OrbitInkUi::chromeApplies() && mappedInput.wasScreenTapped(touchX, touchY) &&
          touchY >= OrbitNavBar::top(renderer)) {
        for (int i = 0; i < static_cast<int>(OrbitNavBar::Destination::Count); i++) {
          if (!containsPoint(OrbitNavBar::cell(renderer, i), touchX, touchY)) continue;
          switch (static_cast<OrbitNavBar::Destination>(i)) {
            case OrbitNavBar::Destination::Library:
              activityManager.goToLibraryTab();
              return;
            case OrbitNavBar::Destination::Catalog:
              activityManager.goToBookOrbitCatalog();
              return;
            case OrbitNavBar::Destination::Settings:
              onSettingsOpen();
              return;
            default:
              break;
          }
        }
        minimalMenuOpen = false;
        minimalHomeNavIndex = -1;
        requestUpdate();
        return;
      }
      if (mappedInput.wasScreenTouchDown(touchX, touchY) &&
          !containsPoint(MinimalTheme::buttonMenuPanelRect(renderer, menuCount), touchX, touchY)) {
        minimalMenuOpen = false;
        minimalHomeNavIndex = -1;
        requestUpdate();
        return;
      }

      buttonNavigator.onPreviousPress([this, menuCount] {
        minimalMenuIndex = ButtonNavigator::previousIndex(minimalMenuIndex, menuCount);
        requestUpdate();
      });
      buttonNavigator.onNextPress([this, menuCount] {
        minimalMenuIndex = ButtonNavigator::nextIndex(minimalMenuIndex, menuCount);
        requestUpdate();
      });
      if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
        minimalMenuOpen = false;
        minimalHomeNavIndex = -1;
        requestUpdate();
        return;
      }
      if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
        activateMinimalMenuAction();
      }
      return;
    }

    switch (mappedInput.wasSwipe()) {
      case MappedInputManager::SwipeDir::Down:
        minimalHomeNavIndex = 2;
        onSettingsOpen();
        return;
      case MappedInputManager::SwipeDir::Right:
        minimalHomeNavIndex = 1;
        onMinimalBrowseOpen();
        return;
      case MappedInputManager::SwipeDir::Up:
        minimalHomeNavIndex = 0;
        openMinimalMenu();
        return;
      case MappedInputManager::SwipeDir::Left:
        if (mappedInput.hasTouch() && canSwapHomeBook()) {
          showNextRecentBookOnHome();
          return;
        }
        break;
      case MappedInputManager::SwipeDir::None:
        break;
    }

    if (canSwapHomeBook() && mappedInput.isFrontButtonPressed(HalGPIO::BTN_BACK) &&
        mappedInput.getHeldTime() >= HOME_BOOK_SWAP_LONG_PRESS_MS) {
      homeBookSwapLongPressHandled = true;
      showNextRecentBookOnHome();
      return;
    }

    const int homeNavCount = minimalHomeNavCount(!recentBooks.empty());
    if (minimalHomeNavIndex >= homeNavCount) {
      minimalHomeNavIndex = homeNavCount - 1;
    }

    // Touch readers do not show the front-button hints, so retain their
    // existing side-button handling without moving the non-touch hint focus.
    if (mappedInput.hasTouch()) {
      if (mappedInput.wasPressed(MappedInputManager::Button::Up)) {
        minimalHomeNavIndex = minimalHomeNavIndex < 0
                                  ? homeNavCount - 1
                                  : ButtonNavigator::previousIndex(minimalHomeNavIndex, homeNavCount);
        requestUpdate();
        return;
      }
      if (mappedInput.wasPressed(MappedInputManager::Button::Down)) {
        minimalHomeNavIndex =
            minimalHomeNavIndex < 0 ? 0 : ButtonNavigator::nextIndex(minimalHomeNavIndex, homeNavCount);
        requestUpdate();
        return;
      }
    }

    auto activateMinimalHomeNav = [this](int index) {
      switch (index) {
        case 0:
          openMinimalMenu();
          break;
        case 1:
          onMinimalBrowseOpen();
          break;
        case 2:
          onSettingsOpen();
          break;
        case 3:
          onContinueReading();
          break;
      }
    };

    int touchedHomeNav = -1;
    if (mappedInput.wasItemTouchedDown(touchedHomeNav) && touchedHomeNav >= 0 && touchedHomeNav < homeNavCount) {
      if (minimalHomeNavIndex != touchedHomeNav) {
        minimalHomeNavIndex = touchedHomeNav;
        requestUpdate();
      }
      return;
    }
    int touchedBookIndex = -1;
    if (mappedInput.wasCoverTouchedDown(touchedBookIndex) && touchedBookIndex >= 0 && !recentBooks.empty()) {
      if (minimalHomeNavIndex != 3) {
        minimalHomeNavIndex = 3;
        requestUpdate();
      }
      return;
    }
    if (mappedInput.wasItemTapped(touchedHomeNav) && touchedHomeNav >= 0 && touchedHomeNav < homeNavCount) {
      minimalHomeNavIndex = touchedHomeNav;
      activateMinimalHomeNav(minimalHomeNavIndex);
      return;
    }
    if (mappedInput.wasCoverTapped(touchedBookIndex) && touchedBookIndex >= 0 && !recentBooks.empty()) {
      minimalHomeNavIndex = 3;
      onContinueReading();
      return;
    }

    if (releasedFrontButton == HalGPIO::BTN_BACK) {
      minimalHomeNavIndex = 0;
      activateMinimalHomeNav(minimalHomeNavIndex);
      return;
    }
    if (releasedFrontButton == HalGPIO::BTN_CONFIRM) {
      minimalHomeNavIndex = 1;
      activateMinimalHomeNav(minimalHomeNavIndex);
      return;
    }
    if (releasedFrontButton == HalGPIO::BTN_LEFT) {
      minimalHomeNavIndex = 2;
      activateMinimalHomeNav(minimalHomeNavIndex);
      return;
    }
    if (releasedFrontButton == HalGPIO::BTN_RIGHT) {
      if (!recentBooks.empty()) {
        minimalHomeNavIndex = 3;
        activateMinimalHomeNav(minimalHomeNavIndex);
      }
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      onContinueReading();
      return;
    }
    return;
  }

  const int previousHighlightedBookIdx = getHighlightedBookIndex();
  const int visibleBookCount = getVisibleRecentBookCount();

  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    backPressSeen = true;
  }

  // Minimal already returned through their dedicated home
  // interaction path above. On other themes, Back opens the most recent book.
  // Requiring a press observed on Home ignores the stale release that can
  // arrive after Back closed the previous activity.
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) && backPressSeen && !recentBooks.empty()) {
    onContinueReading();
    return;
  }

  auto activateHomeMenuAction = [this](const HomeMenuAction action) {
    switch (action) {
      case HomeMenuAction::BrowseFiles:
        onFileBrowserOpen();
        break;
      case HomeMenuAction::ContinueReading:
        onContinueReading();
        break;
      case HomeMenuAction::Library:
        onLibraryOpen();
        break;
      case HomeMenuAction::Plugins:
        onPluginsOpen();
        break;
      case HomeMenuAction::BookOrbitCatalog:
        activityManager.goToBookOrbitCatalog();
        break;
      case HomeMenuAction::ReadingStats:
        onReadingStatsOpen();
        break;
      case HomeMenuAction::Bookmarks:
        onSavedItemsOpen();
        break;
      case HomeMenuAction::FileTransfer:
        onFileTransferOpen();
        break;
      case HomeMenuAction::Settings:
        onSettingsOpen();
        break;
      case HomeMenuAction::CustomizeHome:  // only in the BookOrbit theme's menu
        break;
    }
  };

  auto activateSelectedHomeItem = [this, visibleBookCount, &activateHomeMenuAction]() {
    const auto& metrics = UITheme::getInstance().getMetrics();
    if (!metrics.homeContinueReadingInMenu && selectorIndex < visibleBookCount) {
      onSelectBook(recentBooks[selectorIndex].path);
      return;
    }

    auto menuItems = buildSelectableHomeMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings,
                                                  metrics.homeContinueReadingInMenu && !recentBooks.empty());
    const int menuSelectedIndex = selectorIndex - getHomeMenuSelectionOffset(recentBooks);
    if (menuSelectedIndex < 0 || menuSelectedIndex >= static_cast<int>(menuItems.size())) {
      return;
    }

    activateHomeMenuAction(menuItems[menuSelectedIndex].action);
  };

  if (homeBookSwapLongPressHandled) {
    if (!mappedInput.isPressed(MappedInputManager::Button::Confirm)) {
      homeBookSwapLongPressHandled = false;
    }
    return;
  }

  if (canSwapHomeBook() && mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() >= HOME_BOOK_SWAP_LONG_PRESS_MS) {
    homeBookSwapLongPressHandled = true;
    showNextRecentBookOnHome();
    return;
  }

  if (static_cast<CrossPointSettings::UI_THEME>(SETTINGS.uiTheme) == CrossPointSettings::UI_THEME::LYRA &&
      mappedInput.hasTouch() && canSwapHomeBook() && mappedInput.wasSwipe() == MappedInputManager::SwipeDir::Left) {
    showNextRecentBookOnHome();
    return;
  }

  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto menuItems = buildSelectableHomeMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings,
                                                      metrics.homeContinueReadingInMenu && !recentBooks.empty());
  auto handleTouch = [&](const bool activate) {
    int touchedBookIndex = -1;
    if (activate ? mappedInput.wasCoverTapped(touchedBookIndex) : mappedInput.wasCoverTouchedDown(touchedBookIndex)) {
      if (touchedBookIndex < 0 || touchedBookIndex >= visibleBookCount) return false;
      const int previousSelectorIndex = selectorIndex;
      selectorIndex = metrics.homeContinueReadingInMenu ? 0 : touchedBookIndex;
      if (activate) {
        activateSelectedHomeItem();
      } else if (selectorIndex != previousSelectorIndex) {
        requestUpdate();
      }
      return true;
    }

    int touchedMenuIndex = -1;
    if (activate ? mappedInput.wasItemTapped(touchedMenuIndex) : mappedInput.wasItemTouchedDown(touchedMenuIndex)) {
      if (touchedMenuIndex < 0 || touchedMenuIndex >= static_cast<int>(menuItems.size())) return false;
      const int previousSelectorIndex = selectorIndex;
      selectorIndex = getHomeMenuSelectionOffset(recentBooks) + touchedMenuIndex;
      if (activate) {
        activateSelectedHomeItem();
      } else if (selectorIndex != previousSelectorIndex) {
        requestUpdate();
      }
      return true;
    }
    return false;
  };

  if (handleTouch(/*activate=*/false)) {
    return;
  }
  if (handleTouch(/*activate=*/true)) {
    return;
  }

  // Lyra shows seven menu rows per page and turn pages by moving the
  // selection past the last row -- a button motion. On touch boards a vertical swipe that
  // starts in the menu turns the page instead, so the entries beyond the first page
  // (Settings, last of nine) stay within reach. The swipe is clamped, not wrapped: reaching
  // the end of a list should feel like the end, not a jump back to the top.
  const bool pagedLyraMenu =
      static_cast<CrossPointSettings::UI_THEME>(SETTINGS.uiTheme) == CrossPointSettings::UI_THEME::LYRA;
  if (pagedLyraMenu && mappedInput.hasTouch()) {
    MappedInputManager::SwipeDir swipe = MappedInputManager::SwipeDir::None;
    int startX = 0;
    int startY = 0;
    int endX = 0;
    int endY = 0;
    const int menuTop = metrics.homeTopPadding + metrics.homeCoverTileHeight + metrics.homeMenuTopOffset;
    if (mappedInput.wasSwipeWithPoints(swipe, startX, startY, endX, endY) && startY >= menuTop &&
        (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down)) {
      const int itemCount = static_cast<int>(menuItems.size());
      // The page size the last render drew, which a short screen makes smaller than seven.
      const int drawnPageItems = lyraMenuPageItems.load(std::memory_order_relaxed);
      const int pageItems = drawnPageItems > 0 ? drawnPageItems : LyraTheme::kMenuPageItems;
      if (itemCount > pageItems) {
        const int menuOffset = getHomeMenuSelectionOffset(recentBooks);
        const int page = std::max(0, selectorIndex - menuOffset) / pageItems;
        const int lastPage = (itemCount - 1) / pageItems;
        const int nextPage =
            swipe == MappedInputManager::SwipeDir::Up ? std::min(page + 1, lastPage) : std::max(page - 1, 0);
        if (nextPage != page) {
          selectorIndex = menuOffset + nextPage * pageItems;
          requestUpdate();
        }
      }
      return;
    }
  }

  const int menuCount = getMenuItemCount();
  buttonNavigator.onNext([this, menuCount] {
    selectorIndex = ButtonNavigator::nextIndex(selectorIndex, menuCount);
    requestUpdate();
  });
  buttonNavigator.onPrevious([this, menuCount] {
    selectorIndex = ButtonNavigator::previousIndex(selectorIndex, menuCount);
    requestUpdate();
  });

  if (getHighlightedBookIndex() != previousHighlightedBookIdx) {
    updateHighlightedBookContext();
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    activateSelectedHomeItem();
  }
}

bool HomeActivity::handleShortcutAction(const CrossPointSettings::SHORT_PWRBTN action) {
  if (action == CrossPointSettings::SHORT_PWRBTN::FILE_BROWSER) {
    onFileBrowserOpen();
    return true;
  }

  if (action != CrossPointSettings::SHORT_PWRBTN::QUICK_ACTIONS) {
    return false;
  }

  if (quickActionsLongPowerHandled && mappedInput.wasReleased(MappedInputManager::Button::Power)) {
    quickActionsLongPowerHandled = false;
    return true;
  }

  QuickActions::showConfiguredPopup(
      quickActionsPopup, [this] { requestUpdate(); },
      [this](const auto selectedAction) {
        if (selectedAction == CrossPointSettings::SHORT_PWRBTN::FORCE_REFRESH) {
          // OptionPopup has already dismissed itself. Repaint Home before flushing
          // so the full refresh cannot preserve the popup in the panel image.
          initialRefreshMode = HalDisplay::FULL_REFRESH;
          requestUpdate();
          return;
        }
        dispatchShortcutAction(selectedAction);
      },
      [](const auto selectedAction) {
        return isPowerButtonActionAvailableOutsideReader(selectedAction) ||
               selectedAction == CrossPointSettings::SHORT_PWRBTN::FILE_BROWSER;
      });
  return true;
}

void HomeActivity::render(RenderLock&&) {
  if (quickActionsPopup.processRender(renderer, mappedInput)) {
    return;
  }

  invalidatePolarityMismatchedCaches();

  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int homeTop = metrics.homeTopPadding + UITheme::getHeaderRect(renderer, 0).y - metrics.topPadding;
  const auto displayHomeBuffer = [this] {
    renderer.displayBuffer(initialRefreshMode);
    initialRefreshMode = HalDisplay::FAST_REFRESH;
  };

  if (bookOrbitUi && !minimalMenuOpen) {
    bookOrbitUi->render(initialRefreshMode);
    initialRefreshMode = HalDisplay::FAST_REFRESH;
    firstRenderDone = true;
    if (!recentsLoaded && !recentsLoading) loadBookOrbitThumbnails();
    return;
  }

  if (isMinimalTheme()) {
    renderer.clearScreen();

    if (minimalMenuOpen) {
      GUI.drawHeader(renderer, UITheme::getHeaderRect(renderer, metrics.homeTopPadding), nullptr);
      const auto menuItems = buildMinimalMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings);
      GUI.drawButtonMenu(
          renderer, Rect{safe.x, homeTop, safe.width, std::max(0, safe.y + safe.height - homeTop)},
          static_cast<int>(menuItems.size()), minimalMenuIndex,
          [&menuItems](int index) { return menuItems[index].label; },
          [&menuItems](int index) { return menuItems[index].icon; });
      if (showMinimalHomeButtonHints(mappedInput)) {
        const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SELECT),
                                                  tr(STR_DIR_UP), tr(STR_DIR_DOWN));
        GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
      }
      displayHomeBuffer();
      return;
    }

    bool bufferRestored = coverBufferStored && restoreCoverBuffer();
    GUI.drawHeader(renderer, UITheme::getHeaderRect(renderer, metrics.homeTopPadding), nullptr);

    coverRectX = safe.x;
    coverRectY = homeTop;
    coverRectW = safe.width;
    coverRectH = metrics.homeCoverTileHeight;

    GUI.drawRecentBookCover(renderer, Rect{safe.x, homeTop, safe.width, metrics.homeCoverTileHeight}, recentBooks,
                            selectorIndex, coverRendered, coverBufferStored, bufferRestored,
                            std::bind(&HomeActivity::storeCoverBuffer, this),
                            hasAnyBookStats(currentBookStats) ? &currentBookStats : nullptr, currentBookProgressPercent,
                            &globalStats, currentBookChapterTitle.c_str());

    const int homeNavCount = minimalHomeNavCount(!recentBooks.empty());
    if (minimalHomeNavIndex >= homeNavCount) {
      minimalHomeNavIndex = homeNavCount - 1;
    }
    if (showMinimalHomeButtonHints(mappedInput)) {
      MinimalTheme::setHomeButtonHintSelection(minimalHomeNavIndex);
      GUI.drawButtonHints(renderer, tr(STR_MENU),
                          SETTINGS.isLibraryFileBrowserSwapped() ? tr(STR_LIBRARY) : tr(STR_BROWSE),
                          tr(STR_SETTINGS_SHORT), recentBooks.empty() ? "" : tr(STR_READ));
    }

    displayHomeBuffer();

    if (!recentsLoaded && !recentsLoading) {
      recentsLoading = true;
      loadRecentCovers(metrics.homeCoverHeight);
    }
    return;
  }

  renderer.clearScreen();
  bool bufferRestored = coverBufferStored && restoreCoverBuffer();

  auto menuItems = buildSelectableHomeMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings,
                                                metrics.homeContinueReadingInMenu && !recentBooks.empty());
  int homeCoverTileHeight = metrics.homeCoverTileHeight;
  if (SETTINGS.uiTheme == CrossPointSettings::UI_THEME::CLASSIC) {
    // Keep the four always-present actions clear of the button-hint strip on
    // shorter displays; any optional actions paginate below them.
    const int menuRows = std::min(4, static_cast<int>(menuItems.size()));
    const int requiredMenuHeight =
        metrics.verticalSpacing + menuRows * metrics.menuRowHeight + std::max(0, menuRows - 1) * metrics.menuSpacing;
    const int maxCoverHeight = safe.y + safe.height - homeTop - metrics.homeMenuTopOffset - requiredMenuHeight;
    homeCoverTileHeight = std::clamp(maxCoverHeight, 0, metrics.homeCoverTileHeight);
  }

  GUI.drawHeader(renderer, UITheme::getHeaderRect(renderer, metrics.homeTopPadding),
                 metrics.homeContinueReadingInMenu && !recentBooks.empty() ? recentBooks[0].title.c_str() : nullptr,
                 nullptr, false, true, true);

  // Record the tile rect so storeCoverBuffer (called from the theme) knows
  // which sub-region of the framebuffer to snapshot. ~16 KB in Portrait
  // instead of the 48 KB full framebuffer the previous bind captured.
  coverRectX = safe.x;
  coverRectY = homeTop;
  coverRectW = safe.width;
  coverRectH = homeCoverTileHeight;

  GUI.drawRecentBookCover(renderer, Rect{safe.x, homeTop, safe.width, homeCoverTileHeight}, recentBooks, selectorIndex,
                          coverRendered, coverBufferStored, bufferRestored,
                          std::bind(&HomeActivity::storeCoverBuffer, this),
                          hasAnyBookStats(currentBookStats) ? &currentBookStats : nullptr, currentBookProgressPercent);

  const int menuStartY = homeTop + homeCoverTileHeight + metrics.homeMenuTopOffset;
  const int menuEndY = safe.y + safe.height;
  const int menuHeight = std::max(0, menuEndY - menuStartY);

  const int menuSelectedIndex = selectorIndex - getHomeMenuSelectionOffset(recentBooks);
  lyraMenuPageItems.store(LyraTheme::menuPageItems(Rect{safe.x, menuStartY, safe.width, menuHeight}),
                          std::memory_order_relaxed);
  GUI.drawButtonMenu(
      renderer, Rect{safe.x, menuStartY, safe.width, menuHeight}, static_cast<int>(menuItems.size()), menuSelectedIndex,
      [&menuItems](int index) { return menuItems[index].label; },
      [&menuItems](int index) { return menuItems[index].icon; });

  const char* readLabel = recentBooks.empty() ? "" : tr(STR_READ);
  const auto labels = mappedInput.mapLabels(readLabel, tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  displayHomeBuffer();

  // The panel already shows Home, so missing-thumbnail work can start now.
  // loadRecentCovers() requests its own repaint only when artwork changes;
  // repainting the identical first frame cost a full panel refresh.
  if (!recentsLoaded && !recentsLoading) {
    recentsLoading = true;
    loadRecentCovers(metrics.homeCoverHeight);
  }
}

void HomeActivity::onSelectBook(const std::string& path) { activityManager.goToReader(path); }

void HomeActivity::onMinimalBrowseOpen() {
  if (SETTINGS.isLibraryFileBrowserSwapped()) {
    onLibraryOpen();
  } else {
    onFileBrowserOpen();
  }
}

void HomeActivity::onFileBrowserOpen() { activityManager.goToFileBrowser(); }

void HomeActivity::onContinueReading() {
  if (recentBooks.empty()) return;

  onSelectBook(recentBooks.front().path);
}

void HomeActivity::onLibraryOpen() { activityManager.goToLibrary(); }

void HomeActivity::onSettingsOpen() { activityManager.goToSettings(); }

void HomeActivity::onFileTransferOpen() { activityManager.goToFileTransfer(); }

void HomeActivity::onPluginsOpen() { activityManager.goToPlugins(); }

void HomeActivity::onStatisticsOpen() {
  StatisticsData data;
  {
    RenderLock lock(*this);
    bookOrbitUi->fillStatistics(data);
  }
  startActivityForResult(std::make_unique<StatisticsActivity>(renderer, mappedInput, data),
                         [this](const ActivityResult&) {
                           mappedInput.suppressNextConfirmRelease();
                           requestUpdate();
                         });
}

void HomeActivity::onReadingStatsOpen() {
  if (!SETTINGS.shouldTrackReadingStats()) return;
  // OrbitInk: the Menu's Reading stats tile opens the same Statistics page as the Home
  // cards, so the app has one statistics screen (per-book details stay in the reader).
  if (bookOrbitUi) {
    onStatisticsOpen();
    return;
  }
  const int highlightedBookIdx = getHighlightedBookIndex();
  std::string bookTitle =
      highlightedBookIdx >= 0 ? recentBooks[highlightedBookIdx].title : std::string(tr(STR_READING_STATS));
  const bool hasBookStats =
      highlightedBookIdx >= 0 && FsHelpers::hasEpubExtension(recentBooks[highlightedBookIdx].path);
  std::string cachePath = hasBookStats ? RecentBookData::cachePath(recentBooks[highlightedBookIdx]) : std::string{};
  const bool showBookStats = !cachePath.empty() && BookStatsTracking::isBookEnabled(cachePath);
  if (!showBookStats) {
    cachePath.clear();
    bookTitle = tr(STR_READING_STATS);
  }
  const BookReadingStats displayBookStats = showBookStats ? currentBookStats : BookReadingStats{};
  const float progress = showBookStats ? currentBookProgressPercent : -1.0f;
  const std::string syncBookPath = showBookStats ? recentBooks[highlightedBookIdx].path : std::string{};
  if (showAllDevicesStats) {
    auto stats = std::make_unique<BookStatsActivity>(renderer, mappedInput, bookTitle, cachePath, displayBookStats,
                                                     progress, false, 0, globalStats, allDevicesGlobalStats, true);
    stats->setSyncBookPath(syncBookPath);
    startActivityForResult(std::move(stats), [this](const ActivityResult& result) {
      mappedInput.suppressNextConfirmRelease();
      const auto* statsResult = std::get_if<ReadingStatsResult>(&result.data);
      if (statsResult && statsResult->changed) {
        globalStats = GlobalReadingStats::load();
        showAllDevicesStats = GlobalReadingStats::hasSyncedStats();
        allDevicesGlobalStats = showAllDevicesStats ? GlobalReadingStats::loadAggregated(globalStats) : globalStats;
        updateHighlightedBookContext();
      }
      requestUpdate();
    });
  } else {
    auto stats = std::make_unique<BookStatsActivity>(renderer, mappedInput, bookTitle, cachePath, displayBookStats,
                                                     progress, false, 0, globalStats, true);
    stats->setSyncBookPath(syncBookPath);
    startActivityForResult(std::move(stats), [this](const ActivityResult& result) {
      mappedInput.suppressNextConfirmRelease();
      const auto* statsResult = std::get_if<ReadingStatsResult>(&result.data);
      if (statsResult && statsResult->changed) {
        globalStats = GlobalReadingStats::load();
        showAllDevicesStats = GlobalReadingStats::hasSyncedStats();
        allDevicesGlobalStats = showAllDevicesStats ? GlobalReadingStats::loadAggregated(globalStats) : globalStats;
        updateHighlightedBookContext();
      }
      requestUpdate();
    });
  }
}

void HomeActivity::onSavedItemsOpen() {
  auto savedItems = makeUniqueNoThrow<SavedItemsHomeActivity>(renderer, mappedInput);
  if (!savedItems) {
    LOG_ERR("HOME", "OOM: saved items activity (%u bytes)", static_cast<unsigned>(sizeof(SavedItemsHomeActivity)));
    requestUpdate();
    return;
  }
  startActivityForResult(std::move(savedItems), [this](const ActivityResult&) { requestUpdate(); });
}
