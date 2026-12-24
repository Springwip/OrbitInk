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

#include "../reader/BookStatsActivity.h"
#include "../reader/EpubReaderUtils.h"
#include "BookActions.h"
#include "BookOrbitBookStates.h"
#include "BookOrbitCredentialStore.h"
#include "BookOrbitDownloadIndex.h"
#include "BookOrbitHomeStore.h"
#include "BookSheetActivity.h"
#include "BookmarkStore.h"
#include "ClippingStore.h"
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "FilenameFontSystem.h"
#include "GlobalActions.h"
#include "InProgressActivity.h"
#include "InputFocus.h"
#include "MappedInputManager.h"
#include "RecentBookProgress.h"
#include "RecentBooksStore.h"
#include "SavedItemsHomeActivity.h"
#include "SilentRestart.h"
#include "StatisticsActivity.h"
#include "activities/browser/bookorbit/BookOrbitCatalogLink.h"
#include "activities/settings/SyncHistoryActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/MenuPage.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/TouchRegistry.h"
#include "components/UITheme.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/minimal/MinimalTheme.h"
#include "fontIds.h"
#include "reading/BookReadingStats.h"
#include "reading/BookStatsTracking.h"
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
  InProgress,
  SyncHistory,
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
  // OrbitInk has no Browse or Settings hint to reach the rest, so its menu holds them too.
  const bool fullMenu = UITheme::hasBookOrbitHome();
  // Under the OrbitInk chrome the navigation bar already holds Library, BookOrbit and
  // Settings: the Menu lists only what the bar does not reach (0.1.0-beta.1 report).
  if (OrbitInkUi::chromeApplies()) {
    items.push({tr(STR_IN_PROGRESS), Book, HomeMenuAction::InProgress});
    // The Statistics page has its own empty state: offer it whenever stats are tracked.
    if (SETTINGS.shouldTrackReadingStats()) items.push({tr(STR_HOME_MY_READING), Chart, HomeMenuAction::ReadingStats});
    if (hasBookmarks || hasClippings) items.push({tr(STR_SAVED_ITEMS), BookmarkIcon, HomeMenuAction::Bookmarks});
    // Swap Library/Files puts the file browser on the bar's Library tab: the Menu then
    // holds the Library instead.
    if (SETTINGS.isLibraryFileBrowserSwapped()) {
      items.push({tr(STR_LIBRARY), Library, HomeMenuAction::Library});
    } else {
      items.push({tr(STR_MENU_FILES), Folder, HomeMenuAction::BrowseFiles});
    }
    items.push({tr(STR_MENU_TRANSFERS), Transfer, HomeMenuAction::FileTransfer});
    if (hasPlugins) items.push({tr(STR_PLUGINS), UIIcon::Plugins, HomeMenuAction::Plugins});
    items.push({tr(STR_SYNC_HISTORY), Recent, HomeMenuAction::SyncHistory});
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
    items.push({tr(STR_SETTINGS_TITLE), Settings, HomeMenuAction::Settings});
  }
  return items;
}

const freeink::Icon& menuPageIcon(const HomeMenuAction action) {
  switch (action) {
    case HomeMenuAction::InProgress:
      return ORBITINK_ICON(reading);
    case HomeMenuAction::ReadingStats:
      return ORBITINK_ICON(stats);
    case HomeMenuAction::Bookmarks:
      return ORBITINK_ICON(bookmark);
    case HomeMenuAction::BrowseFiles:
      return ORBITINK_ICON(storage);
    case HomeMenuAction::Library:
      return ORBITINK_ICON(library);
    case HomeMenuAction::FileTransfer:
      return ORBITINK_ICON(transfer);
    case HomeMenuAction::Plugins:
      return ORBITINK_ICON(services);
    case HomeMenuAction::SyncHistory:
      return ORBITINK_ICON(clock);
    default:
      return ORBITINK_ICON(more);
  }
}

// The Menu as a page (interface v10): one row for each entry, no navigation bar.
void drawMenuPage(const GfxRenderer& renderer, const HomeMenuEntries& items, const int selected) {
  MenuPage::drawHeader(renderer, tr(STR_HOME_MENU));
  const auto list = MenuPage::makeList(renderer, items.size());
  const int first = MenuPage::firstShowing(list, 0, selected);
  const int shown = MenuPage::visibleRows(list, first);
  const bool focus = InputFocus::focusVisible(gpio.hasTouch());
  for (int i = first; i < first + shown; ++i) {
    MenuPage::Row row;
    row.label = items[i].label;
    row.icon = &menuPageIcon(items[i].action);
    const Rect rect = MenuPage::rowRect(renderer, list, first, i);
    MenuPage::drawRow(renderer, rect, row, focus && i == selected);
    TouchRegistry::getInstance().add(rect, i, TouchRegistry::Item);
  }
  MenuPage::drawRail(renderer, list, first);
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

  const Rect homeCover = MinimalTheme::getHomeCoverRect(renderer);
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
      const bool useExactHomeThumb = supportsExactHomeThumb;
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
  minimalSuppressInitialFrontRelease = true;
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

  if (initialMenuItem == HomeMenuItem::PLUGINS && hasPlugins) {
    ensureSavedItemsFlags();
    minimalMenuOpen = true;
    const auto menuItems = buildMinimalMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings);
    minimalMenuIndex = findMenuActionIndex(menuItems, HomeMenuAction::Plugins);
  }

  if (!sheetOnEnter.empty()) {
    const std::string path = std::move(sheetOnEnter);
    sheetOnEnter.clear();
    if (BookSheetActivity::supports(path)) {
      openBookSheet(path);
      return;
    }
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
  screensBeforeFrontlightPanel = UITheme::hasBookOrbitHome();
  scaleBeforeFrontlightPanel = SETTINGS.uiScale;
  filenameFontBeforeFrontlightPanel = filenameFontSystem.fingerprint();
  statusSizeBeforeFrontlightPanel = SETTINGS.displayStatusBarTextSize;
  // Save the selection before changed theme metrics can reinterpret its index.
  initialBookPath = getCurrentBookPath();
}

void HomeActivity::onFrontlightPanelClosed() {
  if (screensBeforeFrontlightPanel != UITheme::hasBookOrbitHome() || scaleBeforeFrontlightPanel != SETTINGS.uiScale ||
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
  currentBookAbandoned = false;
  currentBookChapterTitle.clear();

  const int idx = getHighlightedBookIndex();
  if (idx >= 0) {
    const RecentBook& book = recentBooks[idx];
    const bool isEpub = FsHelpers::hasEpubExtension(book.path);
    currentBookStats = RecentBookData::loadStats(book);
    currentBookProgressPercent = RecentBookData::loadProgress(book);
    currentBookAbandoned = isEpub && BookOrbitBookStates::isAbandoned(book.path);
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
  source.currentBookAbandoned = currentBookAbandoned;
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
      activityManager.goToBookOrbitHub();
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

void HomeActivity::activateBookOrbitStop(const BookOrbitHomeUi::Stop& stop) {
  switch (stop.action) {
    case BookOrbitHomeUi::Action::OpenBook:
      if (stop.arg >= recentBooks.size()) break;
      // The current book (the hero) resumes; the other books show their sheet first.
      if (stop.arg > 0 && BookSheetActivity::supports(recentBooks[stop.arg].path)) {
        openBookSheet(recentBooks[stop.arg].path);
      } else {
        onSelectBook(recentBooks[stop.arg].path);
      }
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
    case BookOrbitHomeUi::Action::ResumeBook:
      if (stop.arg < recentBooks.size()) onSelectBook(recentBooks[stop.arg].path);
      break;
    case BookOrbitHomeUi::Action::OpenBookDetail:
      if (stop.arg >= recentBooks.size()) break;
      if (BookSheetActivity::supports(recentBooks[stop.arg].path)) {
        openBookSheet(recentBooks[stop.arg].path);
      } else {
        onSelectBook(recentBooks[stop.arg].path);
      }
      break;
    case BookOrbitHomeUi::Action::OpenInProgress:
      openChild(makeUniqueNoThrow<InProgressActivity>(renderer, mappedInput), "in progress");
      break;
    case BookOrbitHomeUi::Action::OpenSyncHistory:
      openChild(makeUniqueNoThrow<SyncHistoryActivity>(renderer, mappedInput), "sync history");
      break;
    case BookOrbitHomeUi::Action::OpenMenu:
      openMinimalMenu();
      break;
    case BookOrbitHomeUi::Action::None:
      break;
  }
}

void HomeActivity::openChild(std::unique_ptr<Activity> child, const char* what) {
  if (!child) {
    LOG_ERR("HOME", "Cannot allocate the %s screen", what);
    return;
  }
  startActivityForResult(std::move(child), [this](const ActivityResult&) {
    mappedInput.suppressNextConfirmRelease();
    requestUpdate();
  });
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
        case HomeMenuAction::InProgress:
          minimalMenuOpen = false;
          openChild(makeUniqueNoThrow<InProgressActivity>(renderer, mappedInput), "in progress");
          break;
        case HomeMenuAction::SyncHistory:
          minimalMenuOpen = false;
          openChild(makeUniqueNoThrow<SyncHistoryActivity>(renderer, mappedInput), "sync history");
          break;
        case HomeMenuAction::ContinueReading:
          break;
      }
    };

    int touchedMenuIndex = -1;
    if (mappedInput.wasItemTouchedDown(touchedMenuIndex) && touchedMenuIndex >= 0 && touchedMenuIndex < menuCount) {
      if (minimalMenuIndex != touchedMenuIndex) {
        minimalMenuIndex = touchedMenuIndex;
        // The page shows no focus while a finger drives it: nothing to redraw.
        if (!MenuPage::applies(renderer)) requestUpdate();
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
    if (MenuPage::applies(renderer)) {
      if (mappedInput.wasScreenTapped(touchX, touchY)) {
        if (!containsPoint(MenuPage::backRect(), touchX, touchY)) return;
        minimalMenuOpen = false;
        requestUpdate();
        return;
      }
    } else if (mappedInput.wasScreenTouchDown(touchX, touchY) &&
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
      minimalHomeNavIndex = minimalHomeNavIndex < 0 ? homeNavCount - 1
                                                    : ButtonNavigator::previousIndex(minimalHomeNavIndex, homeNavCount);
      requestUpdate();
      return;
    }
    if (mappedInput.wasPressed(MappedInputManager::Button::Down)) {
      minimalHomeNavIndex = minimalHomeNavIndex < 0 ? 0 : ButtonNavigator::nextIndex(minimalHomeNavIndex, homeNavCount);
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

  renderer.clearScreen();

  if (minimalMenuOpen) {
    const auto menuItems = buildMinimalMenuItems(hasPlugins, hasReadingStats, hasBookmarks, hasClippings);
    if (MenuPage::applies(renderer)) {
      drawMenuPage(renderer, menuItems, minimalMenuIndex);
      displayHomeBuffer();
      return;
    }
    GUI.drawHeader(renderer, UITheme::getHeaderRect(renderer, metrics.homeTopPadding), nullptr);
    GUI.drawButtonMenu(
        renderer, Rect{safe.x, homeTop, safe.width, std::max(0, safe.y + safe.height - homeTop)},
        static_cast<int>(menuItems.size()), minimalMenuIndex,
        [&menuItems](int index) { return menuItems[index].label; },
        [&menuItems](int index) { return menuItems[index].icon; });
    if (showMinimalHomeButtonHints(mappedInput)) {
      const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SELECT), tr(STR_DIR_UP),
                                                tr(STR_DIR_DOWN));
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
}

void HomeActivity::onSelectBook(const std::string& path) { activityManager.openBook(path); }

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

void HomeActivity::openBookSheet(const std::string& path) {
  auto sheet = makeUniqueNoThrow<BookSheetActivity>(renderer, mappedInput, path);
  if (!sheet) {
    LOG_ERR("HOME", "Cannot allocate the book sheet; opening the book");
    onSelectBook(path);
    return;
  }
  startActivityForResult(std::move(sheet), [this, path](const ActivityResult& result) {
    mappedInput.suppressNextConfirmRelease();
    const auto* menu = std::get_if<MenuResult>(&result.data);
    if (!result.isCancelled && menu && menu->action == BookSheetActivity::kResultBookActions)
      BookActionFlow::show(*this, renderer, mappedInput, BookActionFlow::bookForPath(path));
    requestUpdate();
  });
}

void HomeActivity::openBookDialog(std::unique_ptr<Activity>&& child, ActivityResultHandler handler) {
  if (!child) {
    LOG_ERR("HOME", "Cannot allocate a book dialog");
    return;
  }
  startActivityForResult(std::move(child), [this, handler = std::move(handler)](const ActivityResult& result) {
    RenderLock lock;
    mappedInput.suppressNextConfirmRelease();
    handler(result);
    requestUpdate();
  });
}

void HomeActivity::onBookActionDone(const std::string&, const BookActionFlow::Outcome outcome) {
  if (outcome == BookActionFlow::Outcome::CacheDeleted) {
    BookActions::drawToast(renderer, tr(STR_BOOK_CACHE_DELETED));
    delay(1000);
  }
  // Home's rows, covers and counters come from the Recents and the books' state: read them
  // again from a fresh Home rather than patch each one here.
  activityManager.goHome();
}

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
