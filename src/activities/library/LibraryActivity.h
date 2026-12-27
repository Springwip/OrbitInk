#pragma once

#include <FreeInkApp.h>
#include <FreeInkUIGfxRenderer.h>
#include <LibraryBuilder.h>
#include <LibraryGroups.h>
#include <LibraryIndexFile.h>

#include <atomic>
#include <memory>
#include <string>

#include "LibraryInputBuffer.h"
#include "RecentBadgeWork.h"
#include "RecentBooksStore.h"
#include "activities/Activity.h"
#include "activities/home/BookActionFlow.h"
#include "activities/home/FinishedBookCache.h"
#include "activities/home/RecentBookProgress.h"
#include "components/CoverRegionCache.h"
#include "components/OptionPopup.h"
#include "components/SwipeDeleteRow.h"
#include "simulator/SimulatorRowRects.h"
#include "util/ButtonNavigator.h"
#include "util/ReadingStatus.h"

class LibraryActivity final : public Activity, private BookActionFlow::Host {
 public:
  LibraryActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  // Opens this series' screen once the Library is loaded (a book detail's series link).
  void showSeriesOnEnter(std::string series) { pendingSeries = std::move(series); }
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  uint32_t screenKey() const override {
    return screenKeyOf(actionPopup.isActive(), static_cast<uint32_t>(view), gridPageStart, topIndex);
  }
  void onFrontlightPanelClosed() override;
  // Drops what the last visit left for the next one (KeptPage). Called for every screen that
  // could change a book, its reading state or the index, or that needs the memory.
  static void forgetKeptPage();
  bool blocksGlobalInput() const override { return actionPopup.isActive(); }

#ifdef SIMULATOR
  // Whether this visit found the page the last one left.
  bool simulatorPageRestored() const { return simPageRestored; }
  size_t simulatorPendingInputs() const { return pendingInput.size(); }
  int simulatorSelection() const { return selection; }
  int simulatorSelectedRow() const { return selection - CONTROL_COUNT; }
  int simulatorRowCount() const { return rowCount(); }
  int simulatorTopIndex() const { return topIndex; }
  const std::string& simulatorQuery() const { return query; }
  uint8_t simulatorSort() const { return static_cast<uint8_t>(sort); }
  bool simulatorDescending() const { return descending; }
  bool simulatorReadBook(int row, RecentBook& book) { return readBook(row, book); }
  void simulatorSetView(uint8_t method, bool reverse, const std::string& search = "") {
    // The smoke checks address books one per row: the Books tab.
    view = View::Books;
    seriesOpen = false;
    sort = static_cast<Sort>(method);
    descending = reverse;
    query = search;
    refreshIndexIfNeeded();
    resetViewport();
  }
  void simulatorRefresh() { refreshLibrary(); }
  // The grouped tabs: 0 All, 1 Books, 2 Series.
  void simulatorSetTab(uint8_t tab) { setView(static_cast<View>(tab)); }
  bool simulatorSeriesOpen() const { return seriesOpen; }
  int simulatorStackSize(int row) const { return stackSize(row); }
  void simulatorOpenRow(int row) { activateRow(row); }
  // Centre of a drawn row, for a real finger press (CI-39-r).
  bool simulatorRowCenter(int row, int& x, int& y) const { return simRowRects.center(row, x, y); }
#endif

 private:
  enum class Sort : uint8_t { DateAdded, Title, AuthorLast, AuthorFirst, RecentlyRead, Series, Genre };
  // R3 tabs (0.1.0-beta.2): All = series stacks and books without a series, Books = every
  // book, both with the chosen sort, Series = one stack per series. Values match
  // SETTINGS.libraryView.
  enum class View : uint8_t { All, Books, Series };
  // Touch header controls precede the book rows; button-only navigation visits books directly.
  static constexpr int CONTROL_COUNT = 5;
  // One handler per ACTION_* registered in onEnter() (row, delete, control, status, nav, empty, resume).
  using UiApp = freeink::ui::FreeInkApp<32, 7>;
  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  SwipeDeleteRow swipeDelete;
  ButtonNavigator buttonNavigator;
  freeink::ui::ListNav listNav;
  OptionPopup actionPopup;
  library::LibraryIndexFile index{true};  // Reuse one decoded display row across its labels, icon and group.
  Sort sort = Sort::RecentlyRead;
  bool descending = true;
  int selection = CONTROL_COUNT;
  bool showSelection = true;
  int topIndex = 0;
#ifdef SIMULATOR
  SimulatorRowRects simRowRects;
  bool simPageRestored = false;
#endif
  View view = View::Books;
  // The All and Books tabs' sort, kept while a grouped tab reads the index in series order.
  Sort booksSort = Sort::RecentlyRead;
  bool booksDescending = true;
  // A grouped tab's rows: each entry is a run of rows in the filtered series order, its
  // first row and its length (1 for a book without a series). Rebuilt with the filter.
  std::unique_ptr<uint16_t[]> entryFirst;
  std::unique_ptr<uint16_t[]> entryLength;
  uint16_t entryCount = 0;
  bool groupFailed = false;
  // The open series: its run of rows, title and author; Back returns to the tab.
  bool seriesOpen = false;
  std::string pendingSeries;  // showSeriesOnEnter()
  uint16_t seriesFirst = 0;
  uint16_t seriesLength = 0;
  // Volumes the open series lacks, each shown on its own row.
  library::MissingVolume missingVolumes[8]{};
  int missingCount = 0;
  std::string seriesTitle;
  int seriesReturnSelection = 0;
  int seriesReturnTop = 0;
  int seriesReturnPage = 0;
  // Finished volumes of the R3 grid page's stacks (-1 unknown), like gridPercents.
  int16_t gridFinished[9]{};
  int seriesFinished = 0;
  std::string seriesKey;  // the open series' folded name, to find it again after a filter
  int gridPageStart = 0;
  int loadedGridPageStart = -1;
  int nextGridCoverRow = -1;
  bool gridCoverAdded = false;
  int16_t gridCoverWidth = 0;
  int16_t gridCoverHeight = 0;
  // The covers of the last pages drawn, so a repaint or a page turned back does not decode
  // their BMPs again. PSRAM boards only; read and written by the render task.
  std::unique_ptr<CoverRegionCache> gridCovers;
  // Set by the main loop when it wrote a thumbnail; the render task then drops its copies.
  std::atomic<bool> gridCoversStale{false};
  int gridProgressRow = -1;
  float gridProgress = -1.0f;
  bool uiReady = false;
  // The R3 layout: the BookOrbit theme on a touch reader. Fixed for the visit.
  bool r3Layout = false;
  // Reading progress of the R3 grid page's books (percent, negative unknown).
  static constexpr int GRID_PAGE_MAX = 9;
  float gridPercents[GRID_PAGE_MAX]{};
  // "Finished" or "Abandoned" for a closed book of the page, in place of its progress bar.
  RecentBookProgress::Closed gridClosed[GRID_PAGE_MAX]{};
  int gridPercentPage = -1;
  // The list view's progress on the rows in view (Monoleaf-style "42 %" at the row's end),
  // read once per page like the grid's: one small progress record per book, never the book.
  static constexpr int LIST_PAGE_MAX = 16;
  float listPercents[LIST_PAGE_MAX]{};
  char listPercentText[LIST_PAGE_MAX][8]{};
  int listPercentTop = -1;
  void loadListPercents(int top, int rows);
  bool initialScanPending = false;
  bool confirmLongPressCaptured = false;
  bool ignoreConfirmRelease = false;
  // Set when the Back press that cancelled a scan is still held.
  bool ignoreBackRelease = false;
  // Back held when a scan starts belongs to whatever opened Library (a reader
  // long-press shortcut, say); only a fresh press after its release cancels.
  bool scanBackHeldAtStart = false;
  // A cancelled scan stays cancelled for this visit: sort changes and book
  // actions show the previous index instead of starting the scan again.
  bool scanCancelledThisVisit = false;
  // These fields belong only to the input task, including during rendering.
  LibraryInputBuffer pendingInput;
  bool inputOverflow = false;
  bool touchTracking = false;
  int touchStartX = 0;
  int touchStartY = 0;
  int touchLastX = 0;
  int touchLastY = 0;
  bool scanFailed = false;
  StrId scanFailureText = StrId::STR_LIBRARY_SCAN_FAILED;
  bool filterFailed = false;
  bool pendingCacheDeletedFeedback = false;
  unsigned long cacheDeletedFeedbackShowTime = 0;
  std::string query;
  // Searches and filters keep one bit per indexed book plus a running count per
  // 256-book block: about 4 KiB at the format ceiling, where a u16 per match
  // would need 64 KiB of contiguous C3 heap. Bits are positions in filterOrder.
  static constexpr uint16_t FILTER_BLOCK_ROWS = 256;
  std::unique_ptr<uint8_t[]> filterBits;
  std::unique_ptr<uint16_t[]> filterRanks;
  // Finished state per index ordinal for the status filter, read once per visit.
  std::unique_ptr<uint8_t[]> completionKnown;
  std::unique_ptr<uint8_t[]> completionDone;
  uint16_t completionCount = 0;
  library::SortOrder filterOrder = library::SortOrder::TitleAsc;
  uint16_t filterSourceCount = 0;
  uint16_t filteredCount = 0;
  // Indices into the bounded recent-books history, independent of the Library index.
  uint16_t recentRows[RecentBooksStore::MAX_RECENT_BOOKS]{};
  size_t recentCount = 0;
  // SDK rowProvider consumes the strings before asking for the next row.
  // Reuse one row instead of retaining every title/author in the library.
  RecentBook rowScratch;
  std::string groupHeading;
  std::string previousGroupScratch;
  std::string groupKeyScratch;
  std::string previousGroupKeyScratch;
  std::string seriesScratch;
  std::string genreScratch;
  std::string subtitleScratch;
  // Finished state for recently drawn rows, keyed by a path hash so sort,
  // filter and search changes cannot mislabel a row. Index rows use the stored
  // path hash, so cache hits do not read the full path. Any dialog or the
  // frontlight panel clears it because they can change a book's status.
  FinishedBookCache finishedCache;
  RecentBadgeWork recentBadgeWork;
  uint32_t recentBadgeIdleSince = 0;
  bool isFinishedRow(int row);
  // Grouped tabs (R3 only).
  bool grouped() const;
  void setView(View next, bool remember = true);
  bool openSeriesNamed(const std::string& name);
  void buildEntries();
  // The row in the filtered index order that a visible row shows (its first volume for a
  // stack); -1 when out of range.
  int baseRowFor(int row) const;
  int baseRowCount() const;
  // Volumes behind a visible row: >1 for a stack, 1 for a book. Series tab: every series is
  // a stack, even of one volume.
  int stackSize(int row) const;
  bool isStack(int row) const;
  bool readSeriesName(int baseRow, std::string& out);
  bool finishedBaseRow(int baseRow);
  int finishedInStack(int row);
  void activateRow(int row);
  void openSeries(int row);
  void closeSeries();
  void findMissingVolumes();
  // The number of the missing volume a row stands for; 0 for a book.
  int missingVolume(int row) const;
  void searchMissingVolume();
  void openStatusPicker();
  int gridTop() const;
  void volumeLabel(int row, std::string& out);
  // The row's position in its series ("2", "2.5"); false when unknown.
  bool volumeNumber(int row, char* out, size_t size);
  void resolveRecentBadgeWhileIdle();

  static void listScreen(UiApp::ScreenType& screen, void* user);
  static void onDeleteEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onControlEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onStatusEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onNavEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onEmptyEvent(const freeink::ui::ActionEvent& event, void* user);
  static void provideRow(void* user, uint16_t row, freeink::ui::ListItem& item);
  void buildListScreen(UiApp::ScreenType& screen);
  void buildGrid(UiApp::ScreenType& screen);
  // The OrbitInk R3 screen (02-library): status band, heading, status filters, sort and
  // view row, a two-column cover grid or the list, the main navigation.
  void buildR3Screen(UiApp::ScreenType& screen);
  void buildR3Grid(UiApp::ScreenType& screen);
  void buildR3List(UiApp::ScreenType& screen);
  // The second line of a grid tile: the author and the book's state (rowScratch, `slot`).
  void drawTileState(const Rect& line, int baseline, int font, int slot) const;
  void buildPageRow(UiApp::ScreenType& screen);
  // Turns the grid or the list by a page; false at either end.
  bool turnPage(bool nextPage);
  // Whole 80 px rows the list mode shows per page.
  int listRows() const;
  // R3 grid and list, and the legacy grid, move by pages of whole tiles or rows.
  bool paged() const;
  // An open series: the first volume, in reading order, not finished (-1 when all are).
  int seriesContinueRow();
  // Whether a row's book has a reading position (Resume) or has never been opened (Start).
  Rect listCoverRect(int rowTop, int rowHeight) const;
  // The texts of a row of the list, or of an open series.
  struct ListRow {
    int x = 0;
    int width = 0;
    int right = 0;
    int height = 0;
    int titleFont = 0;
    int titleLines = 1;
    int subtitleFont = 0;
    int subtitleLines = 0;
    int stateWidth = 0;
    int textGap = 0;  // between the title and the line under it
  };
  ListRow listRow(int top, int spare, bool stack, const char* title, const char* subtitle, const char* state) const;
  void drawListRow(const ListRow& row, const Rect& box, const char* title, const char* subtitle,
                   const char* state) const;
  int seriesTitleFont() const;
  int seriesTitleLines() const;
#if ORBITINK_UI_DENSITY_HIGH
  void drawShelf(int top, int coverHeight) const;
#endif
  // Opens a row's book directly, without its detail (Resume).
  void resumeRow(int row);
  static void onResumeEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildR3EmptyState(UiApp::ScreenType& screen);
  // Queues the finished-badge checks of the recent rows the list just laid out.
  void queueRecentBadges(const freeink::ui::ListProps& props);
  void loadGridPercents();
  // Draws a book's generated cover thumbnail; false when there is none to draw.
  bool drawCoverThumb(const RecentBook& book, int x, int y, int width, int height, bool frame = true);
  int gridPageSize() const;
  // With Swap Library/Files the Library is a nested screen reached from the Menu: back
  // arrow, no navigation bar; the list reaches the bottom margin, the grid keeps the tab's tiles.
  bool nestedScreen() const;
  int contentBottom() const;
  Rect nestedBackRect() const;
  friend struct ScreenCalibrationSmokeTest;  // grid rows in a wide calibration (D6)
  int gridRows() const;
  int gridTileHeight() const;
  int gridBottomGap() const;
  void setGridView(bool grid);
  void loadGridPageCovers();
  bool loadGridCover(int row);
  void loadGridProgress();
  uint8_t tabBit() const;
  bool gridEnabled() const;
  void buildSortHeader(UiApp::ScreenType& screen);
  void buildStatusTabs(UiApp::ScreenType& screen);
  // Whether the Library status filter (SETTINGS.libraryStatusFilter) leaves a book out.
  static bool excludedByStatus(ReadingStatus status);
  static const char* sortLabel(Sort sort);
  void fillSortPlaces(uint16_t* places, uint16_t total);
  static library::SortOrder indexOrder(Sort sort, bool descending);
  int rowCount() const;
  uint16_t ordinalForRow(int row);
  uint16_t ordinalForBaseRow(int row);
  uint16_t filteredSourceRow(uint16_t row) const;
  bool readBook(int row, RecentBook& book, bool fullPath = true);
  uint32_t groupForRow(int row);
  uint16_t dateGroupForRow(int row);
  bool metadataGroupForRow(int row, std::string& out);
  bool hasActiveFilter() const;
  void latchInput();
  void queueInput(LibraryInputBuffer::Type type, int x = -1, int y = -1);
  void handleInput(const LibraryInputBuffer::Event& input);
  // The rows and covers of the last visit. Going to another tab and back found them unchanged
  // but read them all again: 1.4 s of card on the A4 for 127 books.
  struct KeptPage;
  static std::unique_ptr<KeptPage> keptPage;
  // A dialog opened since the rows were filtered: they are not worth keeping.
  bool rowsStale = false;
  void keepPage();
  bool restoreKeptPage();
  void refreshIndexIfNeeded(bool showScanning = false);
  bool rebuildIndex(bool showScanning);
  void drawScanScreen(const char* message) const;
  bool scanTouchEnabled() const;
  static bool scanCancelRequested(void* context);
  static void onScanProgress(void* context, const library::BuildProgress& progress);
  void readRecentBook(size_t historyRow, RecentBook& book) const;
  void resolveRecents();
  // Filters the index rows (search, file types, status), then regroups a grouped tab.
  void applyFilter();
  void filterRows();
  bool filterCompleted(uint16_t ordinal, const std::string& cachePath);
  void forgetFilterCompletion();
  void resetViewport();
  void reloadAfterBookAction();
  void openBook(int row);
  void openSortPicker(int selectedIndex = -1);
  void openMenu();
  void refreshLibrary();
  void openSearch();
  void openSettings();
  void activateControl(int control);
  // Owns the allocation-failure check and render lock for every child result.
  void openDialog(std::unique_ptr<Activity>&& activity, ActivityResultHandler handler);
  void showBookActionMenu(size_t bookIndex, bool ignoreInitialConfirmRelease = false);
  // BookActionFlow::Host
  void openBookDialog(std::unique_ptr<Activity>&& child, ActivityResultHandler handler) override {
    openDialog(std::move(child), std::move(handler));
  }
  void onBookActionDone(const std::string& path, BookActionFlow::Outcome outcome) override;
};
