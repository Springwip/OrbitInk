#include "LibraryActivity.h"

#include <Arduino.h>
#include <Bitmap.h>
#include <DateFormatting.h>
#include <DisplayCharset.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <I18n.h>
#include <LibraryBuilder.h>
#include <LibraryFileTypes.h>
#include <LibraryGroups.h>
#include <LibraryRecentOrder.h>
#include <LibraryText.h>
#include <Memory.h>
#include <StoragePaths.h>
#include <Utf8.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <iterator>
#include <numeric>

#include "CrossPointState.h"
#include "activities/browser/bookorbit/BookOrbitCatalogLink.h"
#include "activities/home/BookActions.h"
#include "activities/home/BookSheetActivity.h"
#include "activities/home/RecentBookProgress.h"
#include "activities/library/LibrarySettingsActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/OrbitInkFormat.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkType.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/libraryIcons.h"
#include "components/icons/listIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/BookOrbitHomeTiles.h"
#include "reading/BookReadingStats.h"
#include "util/NextBookFinder.h"

namespace fui = freeink::ui;

namespace {
constexpr fui::ActionId ACTION_ROW = 1;
constexpr fui::ActionId ACTION_DELETE = 3;
constexpr fui::ActionId ACTION_CONTROL = 2;
// The status tabs (All, Not finished, Finished): touch only, outside the selection order.
constexpr fui::ActionId ACTION_STATUS = 4;
constexpr fui::ActionId ACTION_NAV = 5;
constexpr fui::ActionId ACTION_EMPTY = 6;
constexpr fui::ActionId ACTION_RESUME = 7;
constexpr int EMPTY_ACTION_CATALOG = 0;
constexpr int EMPTY_ACTION_RESET_FILTER = 1;
constexpr int EMPTY_ACTION_EDIT_SEARCH = 5;
constexpr int EMPTY_ACTION_ALL_BOOKS = 2;
constexpr int EMPTY_ACTION_BOOKS_TAB = 3;
constexpr int STATUS_TAB_BASE = 10;
// The page buttons share the tabs' handler (the action table is full).
constexpr int STATUS_PAGE_PREVIOUS = 20;
constexpr int STATUS_PAGE_NEXT = 21;
// Reference y and height of the sort row, and the page row's share of the bottom.
constexpr int kPageButtonWidthRef = 71;
constexpr int kPageButtonHeightRef = 44;
#if ORBITINK_UI_DENSITY_HIGH
// Interface v10, in native px: three fixed rows of two covers over a grey shelf each, the page
// row against the navigation.
constexpr int kToolbarTop = 228;
constexpr int kToolbarHeight = 59;
constexpr int kStatusX = 368;
constexpr int kPageRow = 56;
constexpr int kShelfRows = 3;
constexpr int kShelfHeight = 245;
constexpr int kShelfGap = 16;
constexpr int kShelfColumnGap = 36;
constexpr int kShelfCoverWidth = 101;
constexpr int kShelfCoverHeight = 152;
constexpr int kListRow = 96;
constexpr int kListPage = 7;
constexpr int kListTextStep = 33;
constexpr int kListNoteStep = 31;
// An open series: its header, the volumes, then "Continue the series".
constexpr int kSeriesTop = 164;
constexpr int kSeriesHeader = 163;
constexpr int kSeriesTitleStep = 51;
constexpr int kSeriesRow = 145;
constexpr int kMissingRow = 145;
constexpr int kSeriesContinueGap = 27;
constexpr int kSeriesContinueHeight = 76;
constexpr int STATUS_CLEAR_QUERY = 22;
#else
constexpr int sortRowRef = 173;
constexpr int sortRowHeightRef = 56;
constexpr int kPageRow = 50;
constexpr int kSeriesRowsRef = 166;
constexpr int kSeriesTitleStep = 32;
constexpr int kSeriesRow = 80;
constexpr int kMissingRow = 77;
constexpr int kListRow = 74;
constexpr int kListTextStep = 30;
constexpr int kListNoteStep = 20;
constexpr int kSeriesContinueGap = 13;
constexpr int kSeriesContinueHeight = 59;
// A library tile, in reference px from its top: height, cover, the title's first baseline and
// step (two lines at most), the author line's baseline under the last title line, and the
// mini progress track at its end.
constexpr int kGridTileRef = 200;
constexpr int kGridGapRef = 3;  // between two rows
constexpr int kGridCoverRef = 124;
constexpr int kGridCoverWidthRef = 83;
constexpr int kGridTitleBaselineRef = 144;
constexpr int kGridTitleStepRef = 22;
constexpr int kGridAuthorStepRef = 20;
constexpr int kGridTrackWidthRef = 30;
constexpr int kGridTrackHeightRef = 5;
constexpr int kGridTrackGapRef = 6;
constexpr int kGridStackStepRef = 3;
#endif
constexpr unsigned long LONG_PRESS_MS = 1000;
constexpr unsigned long ACTION_FEEDBACK_MS = 1000;
constexpr int HEADER_CONTROL_SIZE = 44;
constexpr int HEADER_CONTROL_GAP = 10;
constexpr int FOOTER_HEIGHT = 28;
constexpr int GRID_COLUMNS = 3;
constexpr int GRID_PAGE_SIZE = 9;  // legacy 3 x 3 grid
constexpr int GRID_GAP = 8;
constexpr int GRID_SELECTION_PADDING = 4;
constexpr int GRID_SELECTION_OUTLINE_GAP = 2;
constexpr int GRID_SELECTION_OUTER_INSET = GRID_SELECTION_PADDING + GRID_SELECTION_OUTLINE_GAP;
constexpr int GRID_COVER_CORNER_RADIUS = 2;

uint8_t visibleLibraryFileTypes() {
  // XTC records left in an older index (type bit 2) are never shown.
  return (SETTINGS.libraryShowEpub ? library::FileEpub : 0) | (SETTINGS.libraryShowTxt ? library::FileTxt : 0) |
         (SETTINGS.libraryShowMarkdown ? library::FileMarkdown : 0);
}

const RecentBook* recentBookForPath(const std::string& path) {
  const auto& books = RECENT_BOOKS.getBooks();
  const auto it =
      std::find_if(books.begin(), books.end(), [&path](const RecentBook& book) { return book.path == path; });
  return it == books.end() ? nullptr : &*it;
}

// "6 volumes · 2 read" / "6 tomes · 2 lus" (French: "0 lu", "1 lu").
void formatStackCounts(const int volumes, const int finished, char* out, const size_t size) {
  char volumesText[32];
  char finishedText[32];
  if (volumes == 1)
    snprintf(volumesText, sizeof(volumesText), "%s", tr(STR_LIBRARY_ONE_VOLUME));
  else
    snprintf(volumesText, sizeof(volumesText), tr(STR_LIBRARY_VOLUMES_FORMAT), volumes);
  snprintf(finishedText, sizeof(finishedText),
           finished <= 1 ? tr(STR_LIBRARY_READ_FEW_FORMAT) : tr(STR_LIBRARY_READ_MANY_FORMAT), finished);
  snprintf(out, size, "%s · %s", volumesText, finishedText);
}

bool hasValidGridThumb(const std::string& path, const int width, const int height) {
  if (path.empty()) return false;
  // One lookup, silent when the cover is missing: exists() then open walks the folder twice.
  FsFile file = Storage.open(path.c_str());
  if (!file) return false;
  Bitmap bitmap(file);
  const bool valid =
      bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() == width && bitmap.getHeight() == height;
  file.close();
  return valid;
}
}  // namespace

LibraryActivity::LibraryActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("Library", renderer, mappedInput),
      uiTarget(makeUiTarget(renderer)),
      app(uiTarget, uiTarget.deviceContext()) {}

void LibraryActivity::onEnter() {
  pendingInput.clear();
  inputOverflow = false;
  touchTracking = false;
  confirmLongPressCaptured = false;
  {
    RenderLock lock;
    Activity::onEnter();
    renderer.setOrientation(GfxRenderer::Orientation::Portrait);
    // The activity can be constructed while a landscape reader is still active.
    // Refresh FreeInkUI's captured screen size and safe area after rotating.
    app.setDevice(uiTarget.deviceContext());
    r3Layout = mappedInput.hasTouchHardware() && UITheme::hasBookOrbitHome();
    gridPercentPage = -1;
    listPercentTop = -1;
    if (RECENT_BOOKS.pruneMissing()) RECENT_BOOKS.saveToFile();
    applySharedUiTheme(app, uiTarget);
    seriesScratch.reserve(128);
    genreScratch.reserve(128);
    subtitleScratch.reserve(448);
    sort = SETTINGS.librarySortMethod <= static_cast<uint8_t>(Sort::Genre)
               ? static_cast<Sort>(SETTINGS.librarySortMethod)
               : Sort::RecentlyRead;
    descending = SETTINGS.librarySortDescending != 0;
    // "Recently opened" lists only the books opened on this reader. With none yet (fresh
    // install, history cleared) the R3 "All" tab would read "No recent books" over a full
    // card (0.1.0-beta.1 report): show the books by title for this visit instead.
    if (r3Layout && sort == Sort::RecentlyRead && RECENT_BOOKS.getCount() == 0) {
      sort = Sort::Title;
      descending = false;
    }
    // R3 tabs: a grouped tab reads the index in series order; the Books sort is kept for
    // the Books tab.
    booksSort = sort;
    booksDescending = descending;
    seriesOpen = false;
    view = r3Layout && SETTINGS.libraryView <= static_cast<uint8_t>(View::Series)
               ? static_cast<View>(SETTINGS.libraryView)
               : View::Books;
    if (grouped()) {
      sort = Sort::Series;
      descending = false;
    }
    app.on(ACTION_ROW, &LibraryActivity::onRowEvent, this);
    app.on(ACTION_DELETE, &LibraryActivity::onDeleteEvent, this);
    app.on(ACTION_CONTROL, &LibraryActivity::onControlEvent, this);
    app.on(ACTION_STATUS, &LibraryActivity::onStatusEvent, this);
    app.on(ACTION_NAV, &LibraryActivity::onNavEvent, this);
    app.on(ACTION_EMPTY, &LibraryActivity::onEmptyEvent, this);
    app.on(ACTION_RESUME, &LibraryActivity::onResumeEvent, this);
    if (app.handlerOverflowed()) LOG_ERR("LIB", "Touch handler table overflowed; a control's action is silently dead");
    app.setScreen(&LibraryActivity::listScreen, this);
    // The index survives a firmware reflash, but its first boot reconciliation
    // can still take time. Show feedback whenever that scan is due.
    scanCancelledThisVisit = false;
    initialScanPending = sort != Sort::RecentlyRead &&
                         (library::libraryIndexNeedsRefresh() || !Storage.exists(library::libraryIndexPath()));
  }

  // Paint the scan message before the main task starts reading the card.
  // The render task normally paints only after onEnter() returns.
  if (initialScanPending && requestUpdateAndWait() != RequestUpdateResult::Rendered) {
    RenderLock lock;
    drawScanScreen(tr(STR_LIBRARY_SCANNING));
  }

  {
    RenderLock lock;
    const bool kept = restoreKeptPage();
    if (!kept) refreshIndexIfNeeded();
    if (!gridCovers && psramHeapAvailable()) gridCovers = makeUniqueNoThrow<CoverRegionCache>(renderer);
    initialScanPending = false;
#ifdef SIMULATOR
    simPageRestored = kept;
#endif
    const int percentPage = kept ? gridPercentPage : -1;
    resetViewport();
    gridPercentPage = percentPage;
    if (!pendingSeries.empty()) {
      openSeriesNamed(pendingSeries);
      pendingSeries.clear();
    }
    ignoreConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);
    requestUpdate();
  }
}

void LibraryActivity::onExit() {
  recentBadgeWork.reset();
  pendingInput.clear();
  keepPage();
  index.close();
  filterBits.reset();
  filterRanks.reset();
  forgetFilterCompletion();
  entryFirst.reset();
  entryLength.reset();
  entryCount = 0;
  gridCovers.reset();  // ActivityManager calls onExit() with the RenderLock held
  Activity::onExit();
}

struct LibraryActivity::KeptPage {
  // What the rows were computed from; anything else they depend on changes only under a
  // screen that forgets the page (forgetKeptPage()).
  struct Key {
    uint32_t pathRevision = 0;
    uint32_t recents = 0;
    Sort sort = Sort::RecentlyRead;  // the chosen one, also on a grouped tab
    View view = View::Books;
    bool descending = false;
    uint8_t fileTypes = 0;
    uint8_t statusFilter = 0;
    uint8_t metadata = 0;
    int pageSize = 0;
    bool operator==(const Key&) const = default;
  };
  static Key keyOf(const LibraryActivity& activity);
  Key key;
  uint16_t bookCount = 0;
  std::unique_ptr<CoverRegionCache> covers;
  std::unique_ptr<uint8_t[]> filterBits;
  std::unique_ptr<uint16_t[]> filterRanks;
  std::unique_ptr<uint8_t[]> completionKnown;
  std::unique_ptr<uint8_t[]> completionDone;
  uint16_t completionCount = 0;
  library::SortOrder filterOrder = library::SortOrder::TitleAsc;
  uint16_t filterSourceCount = 0;
  uint16_t filteredCount = 0;
  std::unique_ptr<uint16_t[]> entryFirst;
  std::unique_ptr<uint16_t[]> entryLength;
  uint16_t entryCount = 0;
  decltype(LibraryActivity::recentRows) recentRows;
  size_t recentCount = 0;
  bool percentsKnown = false;
  decltype(LibraryActivity::gridPercents) gridPercents;
  decltype(LibraryActivity::gridClosed) gridClosed;
  decltype(LibraryActivity::gridFinished) gridFinished;
};

std::unique_ptr<LibraryActivity::KeptPage> LibraryActivity::keptPage;

void LibraryActivity::forgetKeptPage() { keptPage.reset(); }

LibraryActivity::KeptPage::Key LibraryActivity::KeptPage::keyOf(const LibraryActivity& activity) {
  const auto& books = RECENT_BOOKS.getBooks();
  const uint32_t recents = std::accumulate(books.begin(), books.end(), uint32_t{2166136261u},
                                           [](const uint32_t hash, const RecentBook& book) {
                                             return (hash ^ CoverRegionCache::fileKey(book.path.c_str())) * 16777619u;
                                           });
  return {library::libraryPathRevision(),
          recents,
          activity.grouped() ? activity.booksSort : activity.sort,
          activity.view,
          activity.grouped() ? activity.booksDescending : activity.descending,
          visibleLibraryFileTypes(),
          SETTINGS.libraryStatusFilter,
          SETTINGS.libraryUseMetadata,
          activity.gridPageSize()};
}

void LibraryActivity::keepPage() {
  keptPage.reset();
  const bool indexed = sort != Sort::RecentlyRead;
  if (rowsStale || seriesOpen || !query.empty() || initialScanPending || scanFailed || scanCancelledThisVisit ||
      filterFailed || groupFailed || library::libraryIndexNeedsRefresh() || (indexed && !index.isOpen())) {
    return;
  }
  auto page = makeUniqueNoThrow<KeptPage>();
  if (!page) return;  // the next visit reads the card again
  page->key = KeptPage::keyOf(*this);
  page->bookCount = indexed ? index.bookCount() : 0;
  if (gridCovers && gridCoversStale) gridCovers->invalidate();
  page->covers = std::move(gridCovers);
  page->filterBits = std::move(filterBits);
  page->filterRanks = std::move(filterRanks);
  page->completionKnown = std::move(completionKnown);
  page->completionDone = std::move(completionDone);
  page->completionCount = completionCount;
  page->filterOrder = filterOrder;
  page->filterSourceCount = filterSourceCount;
  page->filteredCount = filteredCount;
  page->entryFirst = std::move(entryFirst);
  page->entryLength = std::move(entryLength);
  page->entryCount = entryCount;
  std::copy(std::begin(recentRows), std::end(recentRows), page->recentRows);
  page->recentCount = recentCount;
  page->percentsKnown = gridPercentPage == 0;  // a visit starts on the first page
  std::copy(std::begin(gridPercents), std::end(gridPercents), page->gridPercents);
  std::copy(std::begin(gridClosed), std::end(gridClosed), page->gridClosed);
  std::copy(std::begin(gridFinished), std::end(gridFinished), page->gridFinished);
  keptPage = std::move(page);
}

bool LibraryActivity::restoreKeptPage() {
  const std::unique_ptr<KeptPage> page = std::move(keptPage);
  if (!page || library::libraryIndexNeedsRefresh() || !(page->key == KeptPage::keyOf(*this))) return false;
  if (sort != Sort::RecentlyRead &&
      (!index.open(library::libraryIndexPath()) || index.bookCount() != page->bookCount ||
       index.header().metadataEnabled != static_cast<uint8_t>(SETTINGS.libraryUseMetadata != 0))) {
    return false;
  }
  gridCovers = std::move(page->covers);
  filterBits = std::move(page->filterBits);
  filterRanks = std::move(page->filterRanks);
  completionKnown = std::move(page->completionKnown);
  completionDone = std::move(page->completionDone);
  completionCount = page->completionCount;
  filterOrder = page->filterOrder;
  filterSourceCount = page->filterSourceCount;
  filteredCount = page->filteredCount;
  entryFirst = std::move(page->entryFirst);
  entryLength = std::move(page->entryLength);
  entryCount = page->entryCount;
  std::copy(std::begin(page->recentRows), std::end(page->recentRows), recentRows);
  recentCount = page->recentCount;
  gridPercentPage = page->percentsKnown ? 0 : -1;
  std::copy(std::begin(page->gridPercents), std::end(page->gridPercents), gridPercents);
  std::copy(std::begin(page->gridClosed), std::end(page->gridClosed), gridClosed);
  std::copy(std::begin(page->gridFinished), std::end(page->gridFinished), gridFinished);
  return true;
}

void LibraryActivity::refreshIndexIfNeeded(const bool showScanning) {
  if (sort == Sort::RecentlyRead) {
    index.close();
    scanFailed = false;
    uiReady = false;
    applyFilter();
    return;
  }
  if (scanCancelledThisVisit) {
    // Respect the cancel until the user asks for a refresh; keep showing
    // whatever index is already on the card.
    if (!index.isOpen() && !index.open(library::libraryIndexPath()))
      index.openForReconciliation(library::libraryIndexPath());
    uiReady = false;
    applyFilter();
    return;
  }
  // Reuse the index across ordinary visits; still reconcile after cold boots, after
  // file changes, and when the format or metadata setting no longer matches.
  if (library::libraryIndexNeedsRefresh() || (!index.isOpen() && !index.open(library::libraryIndexPath())) ||
      index.header().metadataEnabled != static_cast<uint8_t>(SETTINGS.libraryUseMetadata != 0)) {
    rebuildIndex(showScanning);
    return;
  }
  scanFailed = false;
  uiReady = false;
  applyFilter();
}

bool LibraryActivity::rebuildIndex(const bool showScanning) {
  if (sort == Sort::RecentlyRead) {
    library::invalidateLibraryIndex();
    if (RECENT_BOOKS.pruneMissing()) RECENT_BOOKS.saveToFile();
    refreshIndexIfNeeded();
    return true;
  }
  uiReady = false;
  index.close();
  forgetFilterCompletion();  // ordinals change with the new index
  if (showScanning) drawScanScreen(tr(STR_LIBRARY_SCANNING));
  library::BuildStats stats;
  library::BuildCallbacks callbacks;
  callbacks.context = this;
  callbacks.cancelRequested = &LibraryActivity::scanCancelRequested;
  callbacks.progress = &LibraryActivity::onScanProgress;
  scanCancelledThisVisit = false;
  scanBackHeldAtStart = mappedInput.isPressed(MappedInputManager::Button::Back);
  scanFailed = !library::buildLibraryIndex("/", stats, SETTINGS.libraryUseMetadata != 0, &callbacks);
  scanFailureText = stats.failure == library::BuildFailure::Cancelled      ? StrId::STR_LIBRARY_SCAN_CANCELLED
                    : stats.failure == library::BuildFailure::TooManyBooks ? StrId::STR_LIBRARY_TOO_MANY_BOOKS
                                                                           : StrId::STR_LIBRARY_SCAN_FAILED;
  if (stats.failure == library::BuildFailure::Cancelled) {
    scanCancelledThisVisit = true;
    ignoreBackRelease = mappedInput.isPressed(MappedInputManager::Button::Back);
  }
  if (scanFailed && scanCancelledThisVisit) {
    LOG_INF("LIB", "Library scan cancelled; retaining the previous index");
  } else if (scanFailed) {
    LOG_ERR("LIB", "Library scan failed; retaining the previous index");
  }
  if (!index.open(library::libraryIndexPath())) {
    // A failed one-time upgrade leaves the previous index on the card. Keep
    // its books readable while the next visit retries the rebuild.
    if (!scanFailed || !index.openForReconciliation(library::libraryIndexPath())) {
      LOG_ERR("LIB", "Cannot open library index");
      if (!scanFailed) scanFailureText = StrId::STR_LIBRARY_SCAN_FAILED;
      scanFailed = true;
    } else {
      LOG_INF("LIB", "Using previous Library index until rebuild succeeds");
      if (index.header().formatVersion < 4 && (sort == Sort::Series || sort == Sort::Genre)) {
        sort = Sort::Title;
        descending = false;
      }
    }
  }
  applyFilter();
  return !scanFailed;
}

bool LibraryActivity::scanTouchEnabled() const {
  // hasTouch() also honours the Disable Touchscreen setting.
  return mappedInput.hasTouch();
}

void LibraryActivity::drawScanScreen(const char* message) const {
  renderer.clearScreen();
  if (scanTouchEnabled()) {
    int bounds[4]{};
    renderer.getOrientedViewableTRBL(&bounds[0], &bounds[1], &bounds[2], &bounds[3]);
    renderer.drawCenteredText(UI_10_FONT_ID,
                              renderer.getScreenHeight() - bounds[2] - renderer.getLineHeight(UI_10_FONT_ID) * 2,
                              tr(STR_TAP_TO_CANCEL));
  } else {
    const auto labels = mappedInput.mapLabels(tr(STR_CANCEL), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
  // drawPopup() pushes the whole buffer, including the hint above.
  GUI.drawPopup(renderer, message);
}

bool LibraryActivity::scanCancelRequested(void* context) {
  auto* self = static_cast<LibraryActivity*>(context);
  auto& input = self->mappedInput;
  // The build blocks the main loop, so poll here as web uploads do.
  input.update();
  int x = 0;
  int y = 0;
  if (self->scanTouchEnabled() && input.wasScreenTouchDown(x, y)) {
    // The release must not reach the list as a tap once the scan unwinds.
    input.suppressCurrentTouchContact();
    return true;
  }
  if (input.wasHomeGesture()) return true;
  const bool backHeld = input.isPressed(MappedInputManager::Button::Back);
  if (self->scanBackHeldAtStart) {
    if (!backHeld) self->scanBackHeldAtStart = false;
    return false;
  }
  // Polls stall during an EPUB parse, so a held button counts as well as a
  // press edge.
  return backHeld || input.wasPressed(MappedInputManager::Button::Back);
}

void LibraryActivity::onScanProgress(void* context, const library::BuildProgress& progress) {
  const auto* self = static_cast<const LibraryActivity*>(context);
  if (progress.phase == library::BuildPhase::Organizing) {
    self->drawScanScreen(tr(STR_LIBRARY_ORGANIZING));
    return;
  }
  char message[96];
  snprintf(message, sizeof(message), tr(STR_LIBRARY_SCAN_COUNT), static_cast<unsigned>(progress.books));
  self->drawScanScreen(message);
}

void LibraryActivity::readRecentBook(const size_t historyRow, RecentBook& book) const {
  book = RECENT_BOOKS.getBooks()[historyRow];
  if (!SETTINGS.libraryUseMetadata || book.title.empty()) {
    const auto slash = book.path.find_last_of('/');
    book.title = book.path.substr(slash == std::string::npos ? 0 : slash + 1);
    const auto dot = book.title.find_last_of('.');
    if (dot != std::string::npos && dot != 0) book.title.resize(dot);
  }
  if (!SETTINGS.libraryUseMetadata) book.author.clear();
}

void LibraryActivity::resolveRecents() {
  recentCount = 0;
  const auto& books = RECENT_BOOKS.getBooks();
  const std::string needle = library::fold(query);
  const uint8_t visibleTypes = visibleLibraryFileTypes();
  std::string combined;
  std::string folded;
  // A search also finds a book by its series (beta.3 n° 3). The history keeps no series:
  // read it from the index, one batched lookup per MAX_IDENTITY_LOOKUPS books. Recently
  // opened never builds the index and keeps it closed, so a search opens the one on the
  // card for its own reads and closes it again; without a readable index it matches on
  // title and author only.
  uint16_t indexRows[RecentBooksStore::MAX_RECENT_BOOKS];
  std::fill(std::begin(indexRows), std::end(indexRows), UINT16_MAX);
  const size_t historyCount = std::min(books.size(), static_cast<size_t>(RecentBooksStore::MAX_RECENT_BOOKS));
  const bool openedForSearch = !needle.empty() && !index.isOpen() && index.open(library::libraryIndexPath());
  if (!needle.empty() && index.isOpen()) {
    library::BookIdentity identities[library::LibraryIndexFile::MAX_IDENTITY_LOOKUPS];
    for (size_t first = 0; first < historyCount; first += library::LibraryIndexFile::MAX_IDENTITY_LOOKUPS) {
      const size_t batch = std::min(historyCount - first, library::LibraryIndexFile::MAX_IDENTITY_LOOKUPS);
      for (size_t i = 0; i < batch; ++i) {
        const auto& path = books[first + i].path;
        identities[i] = {library::clixPathHash(path.data(), path.size()), 0};
      }
      if (!index.recentRowsFor(identities, batch, indexRows + first)) {
        LOG_ERR("LIB", "Cannot read the series of recent books for search");
        std::fill(indexRows + first, indexRows + first + batch, UINT16_MAX);
      }
    }
  }
  std::string series;
  for (size_t row = 0; row < books.size() && recentCount < RecentBooksStore::MAX_RECENT_BOOKS; ++row) {
    const auto& book = books[row];
    if ((library::fileTypeFor(book.path) & visibleTypes) == 0) continue;
    if (!needle.empty()) {
      readRecentBook(row, rowScratch);
      combined.assign(rowScratch.title);
      combined.push_back(' ');
      combined.append(rowScratch.author);
      library::ClixRecord record{};
      const uint16_t ordinal = row < historyCount && indexRows[row] != UINT16_MAX
                                   ? index.ordinalForRow(library::SortOrder::RecentAsc, indexRows[row])
                                   : UINT16_MAX;
      if (ordinal != UINT16_MAX && index.readRecord(ordinal, record) && index.readSeries(record, series) &&
          !series.empty()) {
        combined.push_back(' ');
        combined.append(series);
      }
      library::foldInto(combined, folded);
      if (!library::matchesQuery(folded, needle)) continue;
    }
    if (SETTINGS.libraryStatusFilter && excludedByStatus(BookActions::readingStatusForList(book.path))) continue;
    recentRows[recentCount++] = static_cast<uint16_t>(row);
  }
  if (openedForSearch) index.close();
}

library::SortOrder LibraryActivity::indexOrder(const Sort sort, const bool descending) {
  switch (sort) {
    case Sort::Title:
      return descending ? library::SortOrder::TitleDesc : library::SortOrder::TitleAsc;
    case Sort::AuthorLast:
      return descending ? library::SortOrder::AuthorDesc : library::SortOrder::AuthorAsc;
    case Sort::AuthorFirst:
      return descending ? library::SortOrder::AuthorFirstDesc : library::SortOrder::AuthorFirstAsc;
    case Sort::RecentlyRead:
      return library::SortOrder::RecentAsc;
    case Sort::Series:
      return descending ? library::SortOrder::SeriesDesc : library::SortOrder::SeriesAsc;
    case Sort::Genre:
      return descending ? library::SortOrder::GenreDesc : library::SortOrder::GenreAsc;
    case Sort::DateAdded:
      return descending ? library::SortOrder::RecentDesc : library::SortOrder::RecentAsc;
  }
  return library::SortOrder::RecentDesc;
}

const char* LibraryActivity::sortLabel(const Sort sort) {
  switch (sort) {
    case Sort::Title:
      return tr(STR_LIBRARY_ALPHABETICAL);  // the name the All and Series tabs use
    case Sort::AuthorLast:
      return tr(STR_LIBRARY_AUTHOR_LAST_NAME);
    case Sort::AuthorFirst:
      return tr(STR_LIBRARY_AUTHOR_FIRST_NAME);
    case Sort::RecentlyRead:
      return tr(STR_LIBRARY_RECENT_CHIP);
    case Sort::Series:
      return tr(STR_LIBRARY_SERIES);
    case Sort::Genre:
      return tr(STR_LIBRARY_GENRE);
    case Sort::DateAdded:
      return tr(STR_LIBRARY_DATE_ADDED);
  }
  return tr(STR_LIBRARY_DATE_ADDED);
}

bool LibraryActivity::excludedByStatus(const ReadingStatus status) {
  return !reading_status::keeps(SETTINGS.libraryStatusFilter, status);
}

bool LibraryActivity::turnPage(const bool nextPage) {
  const int rows = rowCount();
  const int pageSize = gridPageSize();
  const int lastPage = rows > 0 ? ((rows - 1) / pageSize) * pageSize : 0;
  const int start = std::clamp(gridPageStart + (nextPage ? pageSize : -pageSize), 0, lastPage);
  const int nextSelection = rows > 0 ? CONTROL_COUNT + start : selection;
  if (start == gridPageStart && nextSelection == selection) return false;
  gridPageStart = start;
  selection = nextSelection;
  loadedGridPageStart = -1;
  nextGridCoverRow = -1;
  gridProgressRow = -1;
  loadGridProgress();
  requestUpdate();
  return true;
}

void LibraryActivity::onStatusEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<LibraryActivity*>(user);
  self->app.clearTapFlash();
  // R3 tabs share this handler (the table holds six): All, Books, Series from 10.
  if (event.value >= STATUS_TAB_BASE && event.value <= STATUS_TAB_BASE + static_cast<int>(View::Series)) {
    self->setView(static_cast<View>(event.value - STATUS_TAB_BASE));
    return;
  }
  if (event.value == STATUS_PAGE_PREVIOUS || event.value == STATUS_PAGE_NEXT) {
    self->turnPage(event.value == STATUS_PAGE_NEXT);
    return;
  }
#if ORBITINK_UI_DENSITY_HIGH
  if (event.value == STATUS_CLEAR_QUERY) {
    self->query.clear();
    self->forgetFilterCompletion();
    self->applyFilter();
    self->resetViewport();
    self->requestUpdate();
    return;
  }
#endif
  if (event.value < CrossPointSettings::LIBRARY_STATUS_ALL ||
      event.value > CrossPointSettings::LIBRARY_STATUS_FINISHED || event.value == SETTINGS.libraryStatusFilter) {
    return;
  }
  SETTINGS.libraryStatusFilter = static_cast<uint8_t>(event.value);
  if (!SETTINGS.saveToFile()) LOG_ERR("LIB", "Cannot save the Library status filter");
  self->finishedCache.clear();
  self->applyFilter();
  self->resetViewport();
  self->requestUpdate();
}

void LibraryActivity::buildStatusTabs(UiApp::ScreenType& screen) {
  static constexpr StrId LABELS[] = {StrId::STR_BOOKORBIT_STATUS_ALL, StrId::STR_LIBRARY_STATUS_TO_READ,
                                     StrId::STR_IN_PROGRESS, StrId::STR_BOOKORBIT_STATUS_FINISHED};
  static constexpr int TABS = static_cast<int>(std::size(LABELS));
  const int16_t bandHeight = std::max<int16_t>(40, static_cast<int16_t>(screen.theme().rowHeight * 3 / 4));
  const auto band = screen.take(fui::LayoutAnchor::Top, bandHeight);
  const int16_t margin = UITheme::getInstance().getMetrics().contentSidePadding;
  const int16_t gap = 6;
  const int16_t width = static_cast<int16_t>((band.width - 2 * margin - (TABS - 1) * gap) / TABS);
  fui::ButtonProps tab;
  tab.action = ACTION_STATUS;
  tab.inputMask = fui::InputTouch;
  tab.text = screen.theme().bodyText;
  // The active tab filled solid, the others plain: no dithered gray on the 1-bit panel.
  tab.styles = fui::plainStyles();
  tab.styles.selected.background = fui::Paint::solid(fui::Color::Black);
  tab.styles.selected.foreground = fui::Paint::solid(fui::Color::White);
  tab.styles.selected.radius = 4;
  for (int i = 0; i < TABS; i++) {
    tab.label = I18N.get(LABELS[i]);
    tab.value = static_cast<int16_t>(i);
    tab.state = SETTINGS.libraryStatusFilter == i ? fui::StateSelected : fui::StateNormal;
    const fui::Rect slot{static_cast<int16_t>(band.x + margin + i * (width + gap)), static_cast<int16_t>(band.y + 4),
                         width, static_cast<int16_t>(band.height - 8)};
    screen.button(tab, slot);
  }
}

bool LibraryActivity::hasActiveFilter() const {
  return !query.empty() || !SETTINGS.libraryShowEpub || !SETTINGS.libraryShowTxt || !SETTINGS.libraryShowMarkdown ||
         SETTINGS.libraryStatusFilter;
}

int LibraryActivity::baseRowCount() const {
  if (sort == Sort::RecentlyRead) return static_cast<int>(recentCount);
  if (hasActiveFilter()) return filteredCount;
  return index.bookCount();
}

int LibraryActivity::rowCount() const {
  if (!grouped()) return baseRowCount();
  return seriesOpen ? seriesLength + missingCount : entryCount;
}

int LibraryActivity::listRows() const {
  // The 75 px book row, as many whole rows as the viewport holds above the page row: five on
  // the A4.
  const int room = contentBottom() - gridTop() - gridBottomGap();
  // An open series keeps room under its rows for "Continue the series".
  if (seriesOpen) return std::max(1, (room - kSeriesContinueGap - kSeriesContinueHeight) / kSeriesRow);
#if ORBITINK_UI_DENSITY_HIGH
  return std::clamp(room / kListRow, 1, kListPage);
#else
  return std::max(1, room / kListRow);
#endif
}

bool LibraryActivity::paged() const { return r3Layout || gridEnabled(); }

bool LibraryActivity::gridEnabled() const {
  // R3: each tab keeps its own choice, the cover grid unless switched to the list. The
  // legacy themes share one choice and offer the grid only for recent books.
  if (r3Layout) return (SETTINGS.libraryListTabs & tabBit()) == 0;
  return sort == Sort::RecentlyRead && SETTINGS.recentBooksView == CrossPointSettings::RECENT_BOOKS_GRID;
}

int LibraryActivity::gridRows() const {
  if (!r3Layout) return GRID_COLUMNS;
  // 246 x 200 tiles in two columns (x 24 and 282) from y 235, in the viewport that ends at
  // the page row: two complete rows on the A4, three on
  // the Metalio. A row that misses by a little (a screen calibration wider than the default
  // shortens the screen) is kept with slightly shorter tiles, down to 8/10 of their height,
  // rather than dropped with its whole share of the screen (D6). The nested Library (Swap
  // Library/Files) keeps the same tiles.
#if ORBITINK_UI_DENSITY_HIGH
  // The last row has no gap under it.
  const int nominal = kShelfHeight + kShelfGap;
  const int room = OrbitNavBar::top(renderer) - gridTop() - gridBottomGap() + kShelfGap;
#else
  constexpr int nominal = kGridTileRef + kGridGapRef;
  const int room = OrbitNavBar::top(renderer) - gridTop() - gridBottomGap() + kGridGapRef;
#endif
  const int full = room / nominal;
  if (room > full * nominal && (full + 1) * (nominal * 8 / 10) <= room) return full + 1;
  return std::max(1, full);
}

int LibraryActivity::gridTileHeight() const {
  // The reference tile, shorter only when a wide calibration keeps a row (the cover gives
  // up the height).
#if ORBITINK_UI_DENSITY_HIGH
  const int nominal = kShelfHeight + kShelfGap;
  const int room = OrbitNavBar::top(renderer) - gridTop() - gridBottomGap() + kShelfGap;
#else
  constexpr int nominal = kGridTileRef + kGridGapRef;
  const int room = OrbitNavBar::top(renderer) - gridTop() - gridBottomGap() + kGridGapRef;
#endif
  return std::max(1, std::min(nominal, room / gridRows()));
}

int LibraryActivity::gridBottomGap() const {
  // An open series has its own foot ("Continue the series"); the other lists end on the page row.
  return seriesOpen ? 12 : kPageRow;
}

bool LibraryActivity::nestedScreen() const { return r3Layout && SETTINGS.isLibraryFileBrowserSwapped(); }

int LibraryActivity::contentBottom() const {
  return nestedScreen() ? renderer.getScreenHeight() - OrbitInkTokens::kMargin : OrbitNavBar::top(renderer);
}

Rect LibraryActivity::nestedBackRect() const {
  using namespace OrbitInkTokens;
  return Rect{kMargin, r3(48), r3Span(24, 76), r3Span(48, 76)};
}

int LibraryActivity::gridPageSize() const {
  if (!r3Layout) return GRID_PAGE_SIZE;
  return gridEnabled() && !seriesOpen ? std::min(GRID_PAGE_MAX, 2 * gridRows()) : std::min(GRID_PAGE_MAX, listRows());
}

uint8_t LibraryActivity::tabBit() const { return static_cast<uint8_t>(1u << static_cast<uint8_t>(view)); }

void LibraryActivity::setGridView(const bool grid) {
  if (r3Layout) {
    const uint8_t tabs = grid ? (SETTINGS.libraryListTabs & ~tabBit()) : (SETTINGS.libraryListTabs | tabBit());
    if (tabs == SETTINGS.libraryListTabs) return;
    SETTINGS.libraryListTabs = tabs;
    if (!SETTINGS.saveToFile()) LOG_ERR("LIB", "Cannot save the Library view");
    resetViewport();
    requestUpdate();
    return;
  }
  const uint8_t recentView = grid ? CrossPointSettings::RECENT_BOOKS_GRID : CrossPointSettings::RECENT_BOOKS_LIST;
  if (SETTINGS.recentBooksView == recentView) return;
  SETTINGS.recentBooksView = recentView;
  if (!SETTINGS.saveToFile()) LOG_ERR("LIB", "Cannot save the Library view");
  resetViewport();
  requestUpdate();
}

void LibraryActivity::loadGridProgress() {
  const int row = selection - CONTROL_COUNT;
  // Only the legacy grid shows it, on its selected book's line.
  if (r3Layout || !gridEnabled() || row < 0 || row >= rowCount()) {
    gridProgressRow = -1;
    gridProgress = -1.0f;
    return;
  }
  if (gridProgressRow == row) return;
  gridProgressRow = row;
  gridProgress = -1.0f;
  RecentBook book;
  if (readBook(row, book)) {
    gridProgress = FsHelpers::hasEpubExtension(book.path) ? RecentBookProgress::loadCachedEpubPercent(book)
                                                          : RecentBookProgress::loadPercent(book);
  }
}

uint16_t LibraryActivity::ordinalForRow(const int row) { return ordinalForBaseRow(grouped() ? baseRowFor(row) : row); }

uint16_t LibraryActivity::ordinalForBaseRow(const int row) {
  if (sort == Sort::RecentlyRead || row < 0 || row >= baseRowCount()) return UINT16_MAX;
  if (hasActiveFilter()) {
    const uint16_t sourceRow = filteredSourceRow(static_cast<uint16_t>(row));
    return sourceRow == UINT16_MAX ? UINT16_MAX : index.ordinalForRow(filterOrder, sourceRow);
  }
  return index.ordinalForRow(indexOrder(sort, descending), static_cast<uint16_t>(row));
}

// Position in filterOrder of the row-th match: find its block by the running
// counts, then count bits within that block.
uint16_t LibraryActivity::filteredSourceRow(const uint16_t row) const {
  // Sized when the filter ran: the index may be closed (count 0) while a row
  // is still drawn before the activity swaps out.
  if (!filterBits || !filterRanks || row >= filteredCount || filterSourceCount == 0) return UINT16_MAX;
  const uint16_t blocks = (filterSourceCount + FILTER_BLOCK_ROWS - 1) / FILTER_BLOCK_ROWS;
  const uint16_t* ranks = filterRanks.get();
  uint16_t block = static_cast<uint16_t>(std::upper_bound(ranks, ranks + blocks, row) - ranks - 1);
  uint16_t seen = filterRanks[block];
  for (uint32_t source = static_cast<uint32_t>(block) * FILTER_BLOCK_ROWS; source < filterSourceCount; source++) {
    if ((filterBits[source / 8] & (1u << (source % 8))) == 0) continue;
    if (seen++ == row) return static_cast<uint16_t>(source);
  }
  return UINT16_MAX;
}

bool LibraryActivity::readBook(const int row, RecentBook& book, const bool fullPath) {
  if (sort == Sort::RecentlyRead) {
    const uint16_t historyRow =
        library::recentHistoryRow(row, RECENT_BOOKS.getCount(), recentRows, recentCount, descending);
    if (historyRow == UINT16_MAX) {
      LOG_ERR("LIB", "Cannot read recent book row %d", row);
      return false;
    }
    readRecentBook(historyRow, book);
    return true;
  }
  if (missingVolume(row)) return false;
  library::ClixRecord record{};
  const auto ordinal = ordinalForRow(row);
  if (ordinal == UINT16_MAX || !index.readRecord(ordinal, record) ||
      !index.readDisplayText(record, book.title, book.author) ||
      !(fullPath ? index.readPath(record, book.path) : index.readName(record, book.path))) {
    LOG_ERR("LIB", "Cannot read book row %d", row);
    return false;
  }
  return true;
}

bool LibraryActivity::grouped() const { return r3Layout && view != View::Books; }

int LibraryActivity::baseRowFor(const int row) const {
  if (row < 0 || row >= rowCount()) return -1;
  if (!seriesOpen) return entryFirst ? entryFirst[row] : -1;
  int volume = row;
  for (int i = 0; i < missingCount && missingVolumes[i].row <= row; ++i) {
    if (missingVolumes[i].row == row) return -1;
    --volume;
  }
  return seriesFirst + volume;
}

int LibraryActivity::missingVolume(const int row) const {
  if (!seriesOpen) return 0;
  for (int i = 0; i < missingCount; ++i) {
    if (missingVolumes[i].row == row) return missingVolumes[i].number;
  }
  return 0;
}

// The open series' numbers with no book here. Under a filter nothing is missing: the other
// volumes are only hidden.
void LibraryActivity::findMissingVolumes() {
  missingCount = 0;
  if (!seriesOpen || hasActiveFilter()) return;
  missingCount = library::missingVolumes(
      seriesLength,
      [](void* context, const uint16_t volume) {
        auto* self = static_cast<LibraryActivity*>(context);
        library::ClixRecord record{};
        uint32_t bits = library::CLIX_UNKNOWN_SERIES_POSITION;
        const uint16_t ordinal = self->ordinalForBaseRow(self->seriesFirst + volume);
        if (ordinal == UINT16_MAX || !self->index.readRecord(ordinal, record) ||
            !self->index.readSeriesPosition(record, bits))
          return -1;
        return NextBookFinder::wholeSeriesPosition(bits);
      },
      this, missingVolumes, static_cast<int>(std::size(missingVolumes)));
}

int LibraryActivity::stackSize(const int row) const {
  if (!grouped() || seriesOpen || row < 0 || row >= rowCount() || !entryLength) return 1;
  return entryLength[row];
}

bool LibraryActivity::isStack(const int row) const {
  if (!grouped() || seriesOpen || row < 0 || row >= rowCount() || !entryLength) return false;
  // A one-volume series is a single book, never a stack (it still shows under Series).
  return entryLength[row] > 1;
}

bool LibraryActivity::readSeriesName(const int baseRow, std::string& out) {
  library::ClixRecord record{};
  const uint16_t ordinal = ordinalForBaseRow(baseRow);
  return ordinal != UINT16_MAX && index.readRecord(ordinal, record) && index.readSeries(record, out);
}

bool LibraryActivity::finishedBaseRow(const int baseRow) {
  library::ClixRecord record{};
  uint64_t pathHash = 0;
  const uint16_t ordinal = ordinalForBaseRow(baseRow);
  if (ordinal == UINT16_MAX || !index.readRecord(ordinal, record) || !index.readPathHash(record, pathHash))
    return false;
  const auto key = static_cast<uint32_t>(pathHash ^ (pathHash >> 32));
  bool finished = false;
  if (finishedCache.lookup(key, finished)) return finished;
  std::string path;
  if (!index.readPath(record, path)) {
    LOG_ERR("LIB", "Cannot read Library book path");
    finishedCache.store(key, false);
    return false;
  }
  finished = UITheme::getFileIcon(path) == UIIcon::Book && BookActions::isBookCompletedForList(path);
  finishedCache.store(key, finished);
  return finished;
}

int LibraryActivity::finishedInStack(const int row) {
  const int first = baseRowFor(row);
  if (first < 0) return 0;
  int finished = 0;
  for (int i = 0; i < stackSize(row); ++i) finished += finishedBaseRow(first + i) ? 1 : 0;
  return finished;
}

void LibraryActivity::setView(const View next, const bool remember) {
  if (!r3Layout || (next == view && !seriesOpen)) return;
  seriesOpen = false;
  if (view == View::Books) {
    booksSort = sort;
    booksDescending = descending;
  }
  view = next;
  if (remember) {
    SETTINGS.libraryView = static_cast<uint8_t>(next);
    if (!SETTINGS.saveToFile()) LOG_ERR("LIB", "Cannot save the Library tab");
  }
  if (grouped()) {
    sort = Sort::Series;
    descending = false;
  } else {
    sort = booksSort;
    descending = booksDescending;
  }
  refreshIndexIfNeeded(true);
  resetViewport();
  requestUpdate();
}

// Groups the filtered series order into entries. In series order the books of one series
// are contiguous, by volume; books without a series come first, by title. The Series tab
// keeps the runs as they are (already by series name); All turns one-volume runs into
// books and sorts stacks and books together by the chosen sort, then by their shown name.
void LibraryActivity::buildEntries() {
  entryFirst.reset();
  entryLength.reset();
  entryCount = 0;
  groupFailed = false;
  if (!grouped()) return;
  if (index.isOpen() && index.header().formatVersion < 4) {
    // An index without series data cannot group: show the books.
    LOG_INF("LIB", "Library index has no series order; showing the Books tab");
    view = View::Books;
    seriesOpen = false;
    sort = booksSort;
    descending = booksDescending;
    filterRows();
    return;
  }
  const int count = baseRowCount();
  if (count <= 0) {
    if (seriesOpen) seriesLength = missingCount = 0;
    return;
  }
  // One entry per row at most: two u16 per row, freed with the tab or the activity.
  entryFirst = makeUniqueNoThrow<uint16_t[]>(count);
  entryLength = makeUniqueNoThrow<uint16_t[]>(count);
  if (!entryFirst || !entryLength) {
    LOG_ERR("LIB", "Cannot allocate Library groups");
    entryFirst.reset();
    entryLength.reset();
    groupFailed = true;
    return;
  }
  const int entries = library::groupSeriesRuns(
      static_cast<uint16_t>(count), view == View::All,
      [](void* context, const uint16_t row, std::string& folded) {
        auto* self = static_cast<LibraryActivity*>(context);
        if ((row & 31) == 31) delay(1);
        if (!self->readSeriesName(row, self->seriesScratch)) return false;
        library::foldInto(self->seriesScratch, folded);
        return true;
      },
      this, entryFirst.get(), entryLength.get());
  if (entries < 0) {
    LOG_ERR("LIB", "Cannot read Library series");
    groupFailed = true;
  }
  entryCount = static_cast<uint16_t>(std::max(0, entries));
  std::string series;
  std::string folded;
  if (seriesOpen) {
    // The open series after a filter change: find its run again.
    seriesLength = 0;
    for (uint16_t i = 0; i < entryCount; ++i) {
      if (!readSeriesName(entryFirst[i], series)) break;
      library::foldInto(series, folded);
      if (!folded.empty() && folded == seriesKey) {
        seriesFirst = entryFirst[i];
        seriesLength = entryLength[i];
        break;
      }
    }
    findMissingVolumes();
  }
  if (view != View::All || entryCount < 2) return;
  // All: sort stacks and books together on 16-byte keys. By title, the folded name of the
  // series or the book; else the best place among the entry's books in the chosen order, then
  // that name.
  constexpr size_t KEY_BYTES = 16;
  const bool byName = booksSort == Sort::Title;
  const size_t nameAt = byName ? 0 : sizeof(uint16_t);
  const uint16_t total = index.bookCount();
  auto places = byName ? nullptr : makeUniqueNoThrow<uint16_t[]>(total);
  if (places) fillSortPlaces(places.get(), total);
  if (!byName && !places) LOG_ERR("LIB", "Cannot allocate Library sort; sorting by name");
  auto keys = makeUniqueNoThrow<char[]>(static_cast<size_t>(entryCount) * KEY_BYTES);
  auto order = makeUniqueNoThrow<uint16_t[]>(entryCount);
  auto sortedFirst = makeUniqueNoThrow<uint16_t[]>(entryCount);
  auto sortedLength = makeUniqueNoThrow<uint16_t[]>(entryCount);
  if (!keys || !order || !sortedFirst || !sortedLength) {
    LOG_ERR("LIB", "Cannot allocate Library order; keeping series order");
    return;
  }
  for (uint16_t i = 0; i < entryCount; ++i) {
    if ((i & 31) == 31) delay(1);
    char* key = &keys[static_cast<size_t>(i) * KEY_BYTES];
    memset(key, 0, KEY_BYTES);
    library::ClixRecord record{};
    const uint16_t ordinal = ordinalForBaseRow(entryFirst[i]);
    if (ordinal == UINT16_MAX || !index.readRecord(ordinal, record)) continue;
    if (places) {
      uint16_t best = UINT16_MAX;
      for (uint16_t k = 0; k < entryLength[i]; ++k) {
        const uint16_t member = ordinalForBaseRow(entryFirst[i] + k);
        if (member < total) best = std::min(best, places[member]);
      }
      key[0] = static_cast<char>(best >> 8);
      key[1] = static_cast<char>(best & 0xFF);
    }
    const size_t room = KEY_BYTES - nameAt;
    if (entryLength[i] > 1 && index.readSeries(record, series)) {
      library::foldInto(series, folded);
      memcpy(key + nameAt, folded.data(), std::min(folded.size(), room));
    } else {
      memcpy(key + nameAt, record.fold, std::min<size_t>(record.foldLen, room));
    }
    if (byName && booksDescending)
      for (size_t b = 0; b < KEY_BYTES; ++b) key[b] = static_cast<char>(~key[b]);
  }
  library::sortEntriesByKey(entryCount, keys.get(), KEY_BYTES, order.get(), entryFirst.get(), entryLength.get(),
                            sortedFirst.get(), sortedLength.get());
}

// The place of each book of the index in the All tab's chosen order; UINT16_MAX for a book the
// order does not hold (never opened, under "Recently read").
void LibraryActivity::fillSortPlaces(uint16_t* places, const uint16_t total) {
  std::fill(places, places + total, UINT16_MAX);
  if (booksSort != Sort::RecentlyRead) {
    const library::SortOrder order = indexOrder(booksSort, booksDescending);
    for (uint16_t row = 0; row < total; ++row) {
      if ((row & 63) == 63) delay(1);
      const uint16_t ordinal = index.ordinalForRow(order, row);
      if (ordinal < total) places[ordinal] = row;
    }
    return;
  }
  const auto& recents = RECENT_BOOKS.getBooks();
  std::vector<uint64_t> hashes;
  hashes.reserve(recents.size());
  std::transform(recents.begin(), recents.end(), std::back_inserter(hashes),
                 [](const RecentBook& book) { return library::clixPathHash(book.path.data(), book.path.size()); });
  library::ClixRecord record{};
  uint64_t hash = 0;
  size_t left = hashes.size();
  for (uint16_t ordinal = 0; ordinal < total && left > 0; ++ordinal) {
    if ((ordinal & 31) == 31) delay(1);
    if (!index.readRecord(ordinal, record) || !index.readPathHash(record, hash)) continue;
    const auto found = std::find(hashes.begin(), hashes.end(), hash);
    if (found == hashes.end()) continue;
    const size_t place = static_cast<size_t>(found - hashes.begin());
    places[ordinal] = static_cast<uint16_t>(booksDescending ? place : hashes.size() - 1 - place);
    left--;
  }
}

void LibraryActivity::activateRow(const int row) {
  if (isStack(row))
    openSeries(row);
  else if (missingVolume(row))
    searchMissingVolume();
  else
    openBook(row);
}

// A volume that is not here: the catalog, searched for the series.
void LibraryActivity::searchMissingVolume() {
  app.clearTapFlash();
  recentBadgeWork.reset();
  index.close();
  BookOrbitCatalogLink link;
  link.sectionId = BookOrbitCatalogLink::kSearch;
  link.title = seriesTitle;
  activityManager.goToBookOrbitCatalog(std::move(link));
}

void LibraryActivity::openSeries(const int row) {
  if (!isStack(row)) return;
  app.clearTapFlash();
  recentBadgeWork.reset();
  seriesReturnSelection = selection;
  seriesReturnTop = topIndex;
  seriesReturnPage = gridPageStart;
  seriesFirst = entryFirst[row];
  seriesLength = entryLength[row];
  if (!readSeriesName(seriesFirst, seriesTitle)) seriesTitle.clear();
  library::foldInto(seriesTitle, seriesKey);
  seriesFinished = finishedInStack(row);
  seriesOpen = true;
  findMissingVolumes();
  resetViewport();
  requestUpdate();
}

// A series named by a book detail: its stack on the current grouped tab, or on the Series
// tab (shown for this visit, not remembered) when the Books tab is open. False when the
// series has no stack here (one volume, or hidden by the status filter).
bool LibraryActivity::openSeriesNamed(const std::string& name) {
  if (!r3Layout || name.empty()) return false;
  if (!grouped()) setView(View::Series, false);
  std::string wanted;
  std::string series;
  std::string folded;
  library::foldInto(name, wanted);
  for (int row = 0; row < rowCount(); ++row) {
    if (!isStack(row)) continue;
    if (!readSeriesName(entryFirst[row], series)) break;
    library::foldInto(series, folded);
    if (!folded.empty() && folded == wanted) {
      openSeries(row);
      return true;
    }
  }
  LOG_INF("LIB", "No series stack for %s", name.c_str());
  return false;
}

void LibraryActivity::closeSeries() {
  seriesOpen = false;
  resetViewport();
  if (rowCount() > 0) {
    selection = std::clamp(seriesReturnSelection, 0, CONTROL_COUNT + rowCount() - 1);
    topIndex = std::clamp(seriesReturnTop, 0, rowCount() - 1);
    gridPageStart = std::clamp(seriesReturnPage, 0, rowCount() - 1);
    listNav.selected = selection - CONTROL_COUNT;
    listNav.top = topIndex;
    listNav.followOnBuild = false;
  }
  requestUpdate();
}

void LibraryActivity::openStatusPicker() {
  // The same words as the chip.
  static constexpr StrId choices[] = {StrId::STR_LIBRARY_STATUS_ANY, StrId::STR_LIBRARY_STATUS_TO_READ,
                                      StrId::STR_IN_PROGRESS, StrId::STR_BOOKORBIT_STATUS_FINISHED};
  actionPopup.setDismissOnOutsideTouchDown(true);
  actionPopup.show(StrId::STR_LIBRARY_STATUS_TITLE, choices, static_cast<int>(std::size(choices)),
                   SETTINGS.libraryStatusFilter, [this](const int selected) {
                     fui::ActionEvent event{};
                     event.value = static_cast<int16_t>(selected);
                     onStatusEvent(event, this);
                   });
  actionPopup.setIcon(ORBITINK_ICON(list));
  requestUpdate();
}

// The grid starts under the sort row; an open series keeps its taller header (A4 physical
// review: less room between the title, the tabs and the filters, larger covers).
int LibraryActivity::gridTop() const {
#if ORBITINK_UI_DENSITY_HIGH
  if (seriesOpen) return kSeriesTop + kSeriesHeader + (seriesTitleLines() - 1) * kSeriesTitleStep;
  return gridEnabled() ? 293 : 302;
#else
  if (seriesOpen) return kSeriesRowsRef + (seriesTitleLines() - 1) * kSeriesTitleStep;
  return gridEnabled() ? 235 : 233;
#endif
}

void LibraryActivity::applyFilter() {
  rowsStale = false;
  filterRows();
  buildEntries();
}

void LibraryActivity::filterRows() {
  recentBadgeWork.reset();
  filteredCount = 0;
  filterFailed = false;
  filterBits.reset();
  filterRanks.reset();
  filterSourceCount = 0;
  if (sort == Sort::RecentlyRead) {
    resolveRecents();
    return;
  }
  if (!hasActiveFilter() || !index.isOpen() || index.bookCount() == 0) return;
  const uint16_t sourceCount = index.bookCount();
  filterOrder = indexOrder(sort, descending);
  filterSourceCount = sourceCount;
  filterBits = makeUniqueNoThrow<uint8_t[]>((sourceCount + 7u) / 8u);
  filterRanks = makeUniqueNoThrow<uint16_t[]>((sourceCount + FILTER_BLOCK_ROWS - 1u) / FILTER_BLOCK_ROWS);
  if (!filterBits || !filterRanks) {
    LOG_ERR("LIB", "Cannot allocate Library search results");
    filterBits.reset();
    filterRanks.reset();
    filterFailed = true;
    return;
  }
  const std::string needle = library::fold(query);
  const uint8_t visibleTypes = visibleLibraryFileTypes();
  std::unique_ptr<uint32_t[]> folderOffsets;
  uint16_t folderStride = 0;
  std::string title;
  std::string author;
  std::string name;
  std::string path;
  std::string cachePath;
  std::string combined;
  std::string folded;
  std::string series;
  // Blob fields are byte-length-prefixed. Reserve once for the entire scan,
  // avoiding concat/fold allocations for every book in the index.
  title.reserve(UINT8_MAX);
  author.reserve(UINT8_MAX);
  name.reserve(UINT8_MAX);
  path.reserve(256);
  cachePath.reserve(64);
  series.reserve(UINT8_MAX);
  combined.reserve(3 * UINT8_MAX + 2);
  folded.reserve(3 * UINT8_MAX + 2);
  const auto readIndexedPath = [&](const library::ClixRecord& record) {
    if (!folderOffsets) {
      folderOffsets = makeUniqueNoThrow<uint32_t[]>(library::LibraryIndexFile::FOLDER_CHECKPOINT_COUNT);
      if (!folderOffsets || !index.buildFolderCheckpoints(folderOffsets.get(), folderStride)) {
        LOG_ERR("LIB", "Cannot prepare Library folder lookup");
        return false;
      }
    }
    if (!index.readPath(record, path, folderOffsets.get(), folderStride)) {
      LOG_ERR("LIB", "Cannot read Library book path");
      return false;
    }
    return true;
  };
  for (uint16_t row = 0; row < sourceCount; ++row) {
    if ((row & 31) == 31) delay(1);
    if (row % FILTER_BLOCK_ROWS == 0) filterRanks[row / FILTER_BLOCK_ROWS] = filteredCount;
    const uint16_t ordinal = index.ordinalForRow(filterOrder, row);
    library::ClixRecord record{};
    if (ordinal == UINT16_MAX || !index.readRecord(ordinal, record) || !index.readName(record, name)) {
      LOG_ERR("LIB", "Cannot read Library search data");
      filterFailed = true;
      filteredCount = 0;
      break;
    }
    if ((library::fileTypeFor(name) & visibleTypes) == 0) continue;
    if (!needle.empty() && !index.readDisplayText(record, title, author)) {
      LOG_ERR("LIB", "Cannot read Library search text");
      filterFailed = true;
      filteredCount = 0;
      break;
    }
    if (!needle.empty()) {
      combined.assign(title);
      combined.push_back(' ');
      combined.append(author);
      // A search also finds a book by its series (beta.3 n° 3).
      if (index.readSeries(record, series) && !series.empty()) {
        combined.push_back(' ');
        combined.append(series);
      }
      library::foldInto(combined, folded);
    }
    // Only matching books need their completion state read from the SD card.
    if (!needle.empty() && !library::matchesQuery(folded, needle)) continue;
    if (SETTINGS.libraryStatusFilter) {
      const uint8_t type = library::fileTypeFor(name);
      cachePath.clear();
      if (type == library::FileEpub) {
        uint64_t pathHash = 0;
        if (!index.readPathHash(record, pathHash)) {
          LOG_ERR("LIB", "Cannot read Library book hash");
          filterFailed = true;
          filteredCount = 0;
          break;
        }
        cachePath = ORBITINK_DATA_DIR "/epub_" + std::to_string(pathHash);
        if (!Storage.exists(cachePath.c_str())) {
          // Older EPUB caches used std::hash. Reading their stats here avoids
          // requiring the user to open each finished book to migrate its cache.
          if (!readIndexedPath(record)) {
            filterFailed = true;
            filteredCount = 0;
            break;
          }
          cachePath = ORBITINK_DATA_DIR "/epub_" + std::to_string(std::hash<std::string>{}(path));
          // No cache folder at all means the book was never opened: no stats to read.
          if (!Storage.exists(cachePath.c_str())) cachePath.clear();
        }
      }
      // Formats without reading statistics stay Unknown: listed under All only.
      const ReadingStatus status =
          type == library::FileEpub
              ? BookActions::readingStatusForCache(cachePath, !cachePath.empty() && filterCompleted(ordinal, cachePath))
              : ReadingStatus::Unknown;
      if (excludedByStatus(status)) continue;
    }
    filterBits[row / 8] |= static_cast<uint8_t>(1u << (row % 8));
    filteredCount++;
  }
}

bool LibraryActivity::filterCompleted(const uint16_t ordinal, const std::string& cachePath) {
  const uint16_t books = index.bookCount();
  if (ordinal >= books) return BookReadingStats::peekCompleted(cachePath);
  if (!completionKnown || completionCount != books) {
    // Two bits per indexed book (2 KiB each at 16,384 books): a status filter
    // re-run while typing a search or changing sort then reads no stats file
    // twice in one visit. Without the memory it simply reads the card again.
    completionKnown = makeUniqueNoThrow<uint8_t[]>((books + 7u) / 8u);
    completionDone = makeUniqueNoThrow<uint8_t[]>((books + 7u) / 8u);
    if (!completionKnown || !completionDone) {
      forgetFilterCompletion();
      return BookReadingStats::peekCompleted(cachePath);
    }
    memset(completionKnown.get(), 0, (books + 7u) / 8u);
    memset(completionDone.get(), 0, (books + 7u) / 8u);
    completionCount = books;
  }
  const uint8_t mask = static_cast<uint8_t>(1u << (ordinal % 8));
  if (completionKnown[ordinal / 8] & mask) return (completionDone[ordinal / 8] & mask) != 0;
  const bool done = BookReadingStats::peekCompleted(cachePath);
  completionKnown[ordinal / 8] |= mask;
  if (done) completionDone[ordinal / 8] |= mask;
  return done;
}

void LibraryActivity::forgetFilterCompletion() {
  completionKnown.reset();
  completionDone.reset();
  completionCount = 0;
}

void LibraryActivity::resetViewport() {
  recentBadgeWork.reset();
  swipeDelete.close();
  selection = rowCount() || !mappedInput.hasTouchHardware() ? CONTROL_COUNT : (r3Layout ? 1 : 3);
  showSelection = !mappedInput.hasTouchHardware();
  topIndex = 0;
  gridPageStart = 0;
  gridPercentPage = -1;
  listPercentTop = -1;
  loadedGridPageStart = -1;
  nextGridCoverRow = -1;
  gridProgressRow = -1;
  listNav.reset(selection - CONTROL_COUNT);
  uiReady = false;
  loadGridProgress();
}

void LibraryActivity::reloadAfterBookAction() {
  swipeDelete.close();
  refreshIndexIfNeeded(true);
  selection = std::min(selection, std::max(CONTROL_COUNT, CONTROL_COUNT + rowCount() - 1));
  listNav.selected = selection - CONTROL_COUNT;
  listNav.top = topIndex;
  listNav.follow(rowCount());
  topIndex = listNav.top;
  gridPageStart = ((selection - CONTROL_COUNT) / gridPageSize()) * gridPageSize();
  loadedGridPageStart = -1;
  nextGridCoverRow = -1;
  gridProgressRow = -1;
  gridPercentPage = -1;
  listPercentTop = -1;
  loadGridProgress();
  requestUpdate();
}

void LibraryActivity::openDialog(std::unique_ptr<Activity>&& child, ActivityResultHandler handler) {
  if (!child) {
    LOG_ERR("LIB", "Cannot allocate Library dialog");
    return;
  }
  pendingInput.clear();
  touchTracking = false;
  rowsStale = true;  // it may change a book's status
  app.clearTapFlash();
  recentBadgeWork.reset();
  startActivityForResult(std::move(child), [this, handler = std::move(handler)](const ActivityResult& result) {
    RenderLock lock;
    ignoreConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);
    confirmLongPressCaptured = false;
    uiReady = false;
    handler(result);
    finishedCache.clear();
    forgetFilterCompletion();
    gridPercentPage = -1;
    listPercentTop = -1;
    requestUpdate();
  });
}

void LibraryActivity::openBook(const int row) {
  RecentBook book;
  if (!readBook(row, book)) {
    // The "Book unavailable" row: its index record could not be read, so it offers the
    // rebuild instead of a dead tap (R3-D: a focusable row must do something).
    app.clearTapFlash();
    refreshLibrary();
    return;
  }
  if (!BookSheetActivity::supports(book.path)) {
    app.clearTapFlash();
    recentBadgeWork.reset();
    index.close();
    onSelectBook(book.path);
    return;
  }
  // beta.4: the book's sheet first. It reads the index itself, so ours is closed while it
  // is open (one open handle per file on the card) and opened again on return.
  auto sheet =
      makeUniqueNoThrow<BookSheetActivity>(renderer, mappedInput, book.path, BookSheetActivity::Origin::Library);
  if (!sheet) {
    LOG_ERR("LIB", "Cannot allocate the book sheet; opening the book");
    app.clearTapFlash();
    recentBadgeWork.reset();
    index.close();
    onSelectBook(book.path);
    return;
  }
  const bool indexWasOpen = index.isOpen();
  index.close();
  openDialog(std::move(sheet), [this, indexWasOpen, row](const ActivityResult& result) {
    if (indexWasOpen && !index.isOpen() && !index.open(library::libraryIndexPath()))
      index.openForReconciliation(library::libraryIndexPath());
    // "More" on the detail: the book's actions, run here where the rows are refreshed.
    const auto* menu = std::get_if<MenuResult>(&result.data);
    if (!result.isCancelled && menu && menu->action == BookSheetActivity::kResultBookActions)
      showBookActionMenu(static_cast<size_t>(row));
  });
}

void LibraryActivity::openSortPicker(const int selectedIndex) {
  static constexpr StrId choices[] = {StrId::STR_LIBRARY_DATE_ADDED,
                                      StrId::STR_LIBRARY_ALPHABETICAL,
                                      StrId::STR_LIBRARY_AUTHOR_LAST_NAME,
                                      StrId::STR_LIBRARY_AUTHOR_FIRST_NAME,
                                      StrId::STR_LIBRARY_RECENTLY_OPENED,
                                      StrId::STR_LIBRARY_SERIES,
                                      StrId::STR_LIBRARY_GENRE};
  // R3 has no direction button: its sort list starts with the direction, as on buttons.
  const bool buttonOnly = !mappedInput.hasTouchHardware() || r3Layout;
  // The All tab reads the index in series order: the sort it shares with Books is kept apart.
  const Sort current = grouped() ? booksSort : sort;
  const bool down = grouped() ? booksDescending : descending;
  auto onSelect = [this, buttonOnly](const int selected) {
    Sort& chosen = grouped() ? booksSort : sort;
    bool& direction = grouped() ? booksDescending : descending;
    if (buttonOnly && selected == 0) {
      direction = !direction;
    } else {
      const int method = selected - (buttonOnly ? 1 : 0);
      if (method < 0 || method > static_cast<int>(Sort::Genre)) return;
      chosen = static_cast<Sort>(method);
      if (!buttonOnly) direction = chosen == Sort::DateAdded || chosen == Sort::RecentlyRead;
    }
    SETTINGS.librarySortMethod = static_cast<uint8_t>(chosen);
    SETTINGS.librarySortDescending = direction;
    if (!SETTINGS.saveToFile()) LOG_ERR("LIB", "Cannot save Library sort");
    refreshIndexIfNeeded(true);
    resetViewport();
    if (buttonOnly && selected == 0) openSortPicker(0);
  };
  actionPopup.setDismissOnOutsideTouchDown(true);
  if (buttonOnly) {
    const char* options[] = {tr(STR_SORT_DESCENDING), I18N.get(choices[0]), I18N.get(choices[1]), I18N.get(choices[2]),
                             I18N.get(choices[3]),    I18N.get(choices[4]), I18N.get(choices[5]), I18N.get(choices[6])};
    if (!down) options[0] = tr(STR_SORT_ASCENDING);
    actionPopup.show(tr(STR_LIBRARY_SORT_TITLE), options, 8, static_cast<int>(current) + 1, std::move(onSelect));
    actionPopup.setIcon(ORBITINK_ICON(sort));
    actionPopup.setDividerAfterOption(0);
  } else {
    actionPopup.show(StrId::STR_LIBRARY_SORT_BY, choices, 7, static_cast<int>(current), std::move(onSelect));
  }
  if (index.isOpen() && index.header().formatVersion < 4)
    actionPopup.setDisabledOptions(buttonOnly ? std::vector<bool>{false, false, false, false, false, false, true, true}
                                              : std::vector<bool>{false, false, false, false, false, true, true});
  requestUpdate();
}

void LibraryActivity::openMenu() {
  static constexpr StrId choices[] = {StrId::STR_SEARCH, StrId::STR_LIBRARY_SETTINGS_ENTRY,
                                      StrId::STR_LIBRARY_RESCAN_ENTRY};
  actionPopup.show(StrId::STR_LIBRARY_MENU, choices, 3, -1, [this](const int selected) {
    if (selected == 0) openSearch();
    if (selected == 1) openSettings();
    if (selected == 2) refreshLibrary();
  });
  actionPopup.setIcons({&ORBITINK_ICON(search), &ORBITINK_ICON(controls), &ORBITINK_ICON(refresh)});
  requestUpdate();
}

void LibraryActivity::openSearch() {
  auto keyboard =
      makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_SEARCH), query, 48, InputType::Text);
  if (keyboard) keyboard->forSearch();
  openDialog(std::move(keyboard), [this](const ActivityResult& result) {
    const auto* text = std::get_if<KeyboardResult>(&result.data);
    if (result.isCancelled || !text) return;
    query = text->text;
    applyFilter();
    resetViewport();
  });
}

void LibraryActivity::refreshLibrary() {
  rebuildIndex(true);
  resetViewport();
  requestUpdate();
}

void LibraryActivity::openSettings() {
  const bool useMetadata = SETTINGS.libraryUseMetadata != 0;
  openDialog(makeUniqueNoThrow<LibrarySettingsActivity>(renderer, mappedInput),
             [this, useMetadata](const ActivityResult&) {
               if ((SETTINGS.libraryUseMetadata != 0) != useMetadata) {
                 rebuildIndex(true);
               } else {
                 applyFilter();
               }
               resetViewport();
             });
}

void LibraryActivity::activateControl(const int control) {
  app.clearTapFlash();
  if (r3Layout) {
    // R3 controls: More (Back on a series), Search, Sort (All and Books tabs), status, grid or list.
    if (control == 0) seriesOpen ? closeSeries() : openMenu();
    if (control == 1 && !seriesOpen) openSearch();
    if (control == 2 && view != View::Series) openSortPicker();
    if (control == 3) openStatusPicker();
    if (control == 4) setGridView(!gridEnabled());
    return;
  }
  if (control == 0) refreshLibrary();
  if (control == 1) openSearch();
  if (control == 2) openSettings();
  if (control == 3) openSortPicker();
  if (control == 4) {
    descending = !descending;
    SETTINGS.librarySortDescending = descending;
    if (!SETTINGS.saveToFile()) LOG_ERR("LIB", "Cannot save Library sort direction");
    applyFilter();
    topIndex = 0;
    if (gridEnabled()) resetViewport();
    requestUpdate();
  }
}

void LibraryActivity::onDeleteEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<LibraryActivity*>(user);
  if (event.value < 0 || event.value != self->swipeDelete.index || event.value >= self->rowCount() ||
      self->isStack(event.value))
    return;
  RecentBook book;
  if (!self->readBook(event.value, book)) return;
  self->swipeDelete.close();
  self->app.clearTapFlash();
  self->selection = event.value + CONTROL_COUNT;
  BookActionFlow::confirmDelete(*self, self->renderer, self->mappedInput, book);
}

void LibraryActivity::onRowEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<LibraryActivity*>(user);
  if (event.value < 0 || event.value >= self->rowCount()) return;
  self->selection = event.value + CONTROL_COUNT;
  self->showSelection = false;
  if (event.longPress && !self->isStack(event.value) && !self->missingVolume(event.value))
    self->showBookActionMenu(event.value);
  else
    self->activateRow(event.value);
}

void LibraryActivity::onNavEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<LibraryActivity*>(user);
  self->app.clearTapFlash();
  switch (static_cast<OrbitNavBar::Destination>(event.value)) {
    case OrbitNavBar::Destination::Home:
      self->onGoHome();
      break;
    case OrbitNavBar::Destination::Catalog:
      activityManager.goToBookOrbitHub();
      break;
    case OrbitNavBar::Destination::Settings:
      activityManager.goToSettings();
      break;
    case OrbitNavBar::Destination::Library:
      // The bar is drawn only when this screen is the tab (no Swap Library/Files).
      break;
    default:
      break;
  }
}

void LibraryActivity::onEmptyEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<LibraryActivity*>(user);
  self->app.clearTapFlash();
  if (event.value == EMPTY_ACTION_EDIT_SEARCH) {
    self->openSearch();
    return;
  }
  if (event.value == EMPTY_ACTION_RESET_FILTER) {
    self->query.clear();
    if (SETTINGS.libraryStatusFilter != CrossPointSettings::LIBRARY_STATUS_ALL) {
      SETTINGS.libraryStatusFilter = CrossPointSettings::LIBRARY_STATUS_ALL;
      if (!SETTINGS.saveToFile()) LOG_ERR("LIB", "Cannot save the Library status filter");
    }
    self->finishedCache.clear();
    self->forgetFilterCompletion();
    self->applyFilter();
    self->resetViewport();
    self->requestUpdate();
    return;
  }
  if (event.value == EMPTY_ACTION_BOOKS_TAB) {
    self->setView(View::Books);
    return;
  }
  if (event.value == EMPTY_ACTION_ALL_BOOKS) {
    self->sort = Sort::Title;
    self->descending = false;
    SETTINGS.librarySortMethod = static_cast<uint8_t>(Sort::Title);
    SETTINGS.librarySortDescending = false;
    if (!SETTINGS.saveToFile()) LOG_ERR("LIB", "Cannot save Library sort");
    self->refreshIndexIfNeeded(true);
    self->resetViewport();
    self->requestUpdate();
    return;
  }
  self->index.close();
  activityManager.goToBookOrbitCatalog();
}

void LibraryActivity::onControlEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<LibraryActivity*>(user);
  self->selection = event.value;
  self->showSelection = false;
  self->activateControl(event.value);
}

void LibraryActivity::queueInput(const LibraryInputBuffer::Type type, const int x, const int y) {
  if (inputOverflow) return;
  if (pendingInput.push({type, static_cast<int16_t>(x), static_cast<int16_t>(y)})) return;
  // Never replay a partial gesture or Select after losing its navigation.
  LOG_ERR("LIB", "Input buffer full; cancelling pending input");
  pendingInput.clear();
  pendingInput.push({LibraryInputBuffer::Type::TouchRelease});
  inputOverflow = true;
  int heldX = 0;
  int heldY = 0;
  if (mappedInput.isScreenTouchHeld(heldX, heldY)) mappedInput.suppressCurrentTouchContact();
  touchTracking = false;
  ignoreConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);
}

void LibraryActivity::latchInput() {
  using Type = LibraryInputBuffer::Type;
  // A raw release still cancels row feedback, but must not finish a locked drag.
  if (!mappedInput.hasTouch()) touchTracking = false;
  const bool confirmHeld = mappedInput.isPressed(MappedInputManager::Button::Confirm);
  if (ignoreConfirmRelease || confirmLongPressCaptured) {
    (void)mappedInput.wasReleased(MappedInputManager::Button::Confirm);
    if (!confirmHeld) {
      ignoreConfirmRelease = false;
      confirmLongPressCaptured = false;
    }
    return;
  }
  if (confirmHeld && mappedInput.getHeldTime() >= LONG_PRESS_MS) {
    confirmLongPressCaptured = true;
    queueInput(Type::ConfirmLongPress);
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTouchDown(x, y)) {
    touchTracking = true;
    touchStartX = touchLastX = x;
    touchStartY = touchLastY = y;
  }
  if (touchTracking && mappedInput.isScreenTouchHeld(x, y)) {
    touchLastX = x;
    touchLastY = y;
  }
  const bool released = mappedInput.wasScreenTouchReleased();
  const int travelX = std::abs(touchLastX - touchStartX);
  const int travelY = std::abs(touchLastY - touchStartY);
  constexpr int DRAG_SCROLL_PX = 60;
  auto snap = touchSnapshotFrom(mappedInput);
  if (released && touchTracking && std::max(travelX, travelY) >= DRAG_SCROLL_PX && !snap.longPress) {
    snap.touchX = snap.touchY = -1;
  }
  if (snap.touchPressed) queueInput(Type::TouchPress, snap.touchX, snap.touchY);
  if (snap.touchReleased)
    queueInput(snap.longPress ? Type::TouchLongPress : Type::TouchRelease, snap.touchX, snap.touchY);

  MappedInputManager::SwipeDir swipe = MappedInputManager::SwipeDir::None;
  int swipeX = 0, swipeY = 0, endX = 0, endY = 0;
  mappedInput.wasSwipeWithPoints(swipe, swipeX, swipeY, endX, endY);
  // Preserve the SDK's tap tolerance. Only a genuine vertical drag past its
  // swipe distance scrolls when it is slower than the flick window.
  if (swipe == MappedInputManager::SwipeDir::None && released && touchTracking && travelY >= DRAG_SCROLL_PX &&
      travelY > travelX) {
    swipe = touchLastY < touchStartY ? MappedInputManager::SwipeDir::Up : MappedInputManager::SwipeDir::Down;
  }
  if (released) touchTracking = false;
  switch (swipe) {
    case MappedInputManager::SwipeDir::Up:
      queueInput(Type::SwipeUp);
      break;
    case MappedInputManager::SwipeDir::Down:
      queueInput(Type::SwipeDown);
      break;
    case MappedInputManager::SwipeDir::Left:
      queueInput(Type::SwipeLeft, swipeX, swipeY);
      break;
    case MappedInputManager::SwipeDir::Right:
      queueInput(Type::SwipeRight, swipeX, swipeY);
      break;
    default:
      break;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) queueInput(Type::ConfirmRelease);
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (ignoreBackRelease)
      ignoreBackRelease = false;
    else
      queueInput(Type::BackRelease);
  } else if (ignoreBackRelease && !mappedInput.isPressed(MappedInputManager::Button::Back)) {
    ignoreBackRelease = false;
  }
  if (mappedInput.hasTouchHardware()) {
    buttonNavigator.onNextRelease([&] { queueInput(Type::Next); });
    buttonNavigator.onPreviousRelease([&] { queueInput(Type::Previous); });
    buttonNavigator.onNextContinuous([&] { queueInput(Type::NextPage); });
    buttonNavigator.onPreviousContinuous([&] { queueInput(Type::PreviousPage); });
  } else {
    if (mappedInput.wasReleased(MappedInputManager::Button::Left)) queueInput(Type::LeftRelease);
    if (mappedInput.wasReleased(MappedInputManager::Button::Right)) queueInput(Type::RightRelease);
    buttonNavigator.onRelease({MappedInputManager::Button::Down, MappedInputManager::Button::Down},
                              [&] { queueInput(Type::Next); });
    buttonNavigator.onRelease({MappedInputManager::Button::Up, MappedInputManager::Button::Up},
                              [&] { queueInput(Type::Previous); });
    buttonNavigator.onContinuous({MappedInputManager::Button::Down, MappedInputManager::Button::Down},
                                 [&] { queueInput(Type::NextPage); });
    buttonNavigator.onContinuous({MappedInputManager::Button::Up, MappedInputManager::Button::Up},
                                 [&] { queueInput(Type::PreviousPage); });
  }
}

void LibraryActivity::loop() {
  if (actionPopup.isActive()) {
    pendingInput.clear();
    touchTracking = false;
    RenderLock lock;
    actionPopup.handleInput(mappedInput, [this] { requestUpdate(); });
    if (!actionPopup.isActive() && mappedInput.isPressed(MappedInputManager::Button::Confirm))
      ignoreConfirmRelease = true;
    return;
  }
  latchInput();
  if (RenderLock::peek()) return;
  // Try mode also closes the race if rendering starts after the busy check.
  RenderLock lock(RenderLock::Mode::Try);
  if (!lock.ownsLock()) return;
  inputOverflow = false;
  if (pendingCacheDeletedFeedback && millis() - cacheDeletedFeedbackShowTime >= ACTION_FEEDBACK_MS) {
    pendingCacheDeletedFeedback = false;
    requestUpdate();
  }
  LibraryInputBuffer::Event input;
  if (pendingInput.pop(input)) {
    recentBadgeIdleSince = millis();
    handleInput(input);
    return;
  }
  // Prepare at most one cover between input checks, then repaint the completed page.
  if (paged())
    loadGridPageCovers();
  else
    resolveRecentBadgeWhileIdle();
}

void LibraryActivity::handleInput(const LibraryInputBuffer::Event& input) {
  using Type = LibraryInputBuffer::Type;
  if (!r3Layout && input.type == Type::TouchRelease && input.x >= 0 && input.y >= 0) {
    const auto header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
    const auto back = TouchHeaderBackButton::layout(header).touchRect;
    if (input.y < header.y + header.height && input.x >= back.x && input.x < back.x + back.width && input.y >= back.y &&
        input.y < back.y + back.height) {
      pendingInput.clear();
      onGoHome();
      return;
    }
  }
  if (input.type == Type::TouchRelease && !seriesOpen && nestedScreen()) {
    const Rect back = nestedBackRect();
    if (input.x >= back.x && input.x < back.x + back.width && input.y >= back.y && input.y < back.y + back.height) {
      pendingInput.clear();
      onGoHome();
      return;
    }
  }
  if (input.type == Type::ConfirmLongPress) {
    pendingInput.clear();
    ignoreConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);
    if (selection >= CONTROL_COUNT && rowCount() > 0 && isStack(selection - CONTROL_COUNT))
      openSeries(selection - CONTROL_COUNT);
    else if (selection >= CONTROL_COUNT && rowCount() > 0)
      showBookActionMenu(selection - CONTROL_COUNT, ignoreConfirmRelease);
    else
      activateControl(selection);
    return;
  }
  if (uiReady &&
      (input.type == Type::TouchPress || input.type == Type::TouchRelease || input.type == Type::TouchLongPress)) {
    fui::InputSnapshot snap{};
    snap.touchPressed = input.type == Type::TouchPress;
    snap.touchReleased = !snap.touchPressed;
    snap.longPress = input.type == Type::TouchLongPress;
    snap.touchX = input.x;
    snap.touchY = input.y;
    if (swipeDelete.dismissTap(app, snap, ACTION_DELETE)) {
      requestUpdate();
      return;
    }
    const auto event = app.route(snap);
    if (app.invalidated()) requestUpdate();
    if (event) {
      pendingInput.clear();
      return;
    }
  }
  if (input.type == Type::ConfirmRelease) {
    pendingInput.clear();
    if (selection < CONTROL_COUNT)
      activateControl(selection);
    else if (rowCount() > 0)
      activateRow(selection - CONTROL_COUNT);
    return;
  }
  if (input.type == Type::BackRelease) {
    pendingInput.clear();
    if (seriesOpen) {
      closeSeries();
    } else if (!query.empty()) {
      query.clear();
      applyFilter();
      resetViewport();
      requestUpdate();
    } else
      onGoHome();
    return;
  }
  const auto swipe = input.type == Type::SwipeUp      ? MappedInputManager::SwipeDir::Up
                     : input.type == Type::SwipeDown  ? MappedInputManager::SwipeDir::Down
                     : input.type == Type::SwipeLeft  ? MappedInputManager::SwipeDir::Left
                     : input.type == Type::SwipeRight ? MappedInputManager::SwipeDir::Right
                                                      : MappedInputManager::SwipeDir::None;
  // A stack row has no swipe delete: it stands for several books.
  if (!paged() && uiReady && !(grouped() && !seriesOpen) &&
      (swipe == MappedInputManager::SwipeDir::Left || swipe == MappedInputManager::SwipeDir::Right)) {
    swipeDelete.swipe(app, swipe, input.x, input.y, ACTION_ROW);
    requestUpdate();
    return;
  }
  const bool closedDelete = swipe != MappedInputManager::SwipeDir::None && swipeDelete.close();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down ||
      (paged() && (swipe == MappedInputManager::SwipeDir::Left || swipe == MappedInputManager::SwipeDir::Right))) {
    const bool hadSelection = showSelection;
    if (mappedInput.hasTouchHardware()) showSelection = false;
    if (paged()) {
      const bool nextPage = swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Left;
      // A swipe past either end should not restart thumbnail work or repaint an unchanged page.
      if (!turnPage(nextPage) && hadSelection == showSelection && !closedDelete && uiReady && !app.invalidated()) {
        return;
      }
    } else {
      recentBadgeWork.reset();
      listNav.top = topIndex;
      const int page = listNav.pageRowsFor(rowCount());
      listNav.scrollBy(swipe == MappedInputManager::SwipeDir::Up ? page : -page, rowCount());
      topIndex = listNav.top;
    }
    requestUpdate();
    return;
  }
  if (!mappedInput.hasTouchHardware()) {
    if (input.type == Type::LeftRelease) {
      pendingInput.clear();
      openSortPicker();
      return;
    }
    if (input.type == Type::RightRelease) {
      pendingInput.clear();
      openMenu();
      return;
    }
  }
  const int count = rowCount() + CONTROL_COUNT;
  const auto move = [this](int next) {
    // An open series has one control, Back.
    if (seriesOpen && next > 0 && next < CONTROL_COUNT) next = next > selection ? CONTROL_COUNT : 0;
    recentBadgeWork.reset();
    swipeDelete.close();
    if (!showSelection) {
      showSelection = true;
      loadGridProgress();
      requestUpdate();
      return;
    }
    selection = next;
    if (paged()) {
      if (selection >= CONTROL_COUNT) {
        const int nextPage = ((selection - CONTROL_COUNT) / gridPageSize()) * gridPageSize();
        if (nextPage != gridPageStart) {
          loadedGridPageStart = -1;
          nextGridCoverRow = -1;
        }
        gridPageStart = nextPage;
      }
      loadGridProgress();
    } else if (selection >= CONTROL_COUNT) {
      listNav.selected = selection - CONTROL_COUNT;
      listNav.top = topIndex;
      listNav.follow(rowCount());
      topIndex = listNav.top;
    }
    requestUpdate();
  };
  if (mappedInput.hasTouchHardware()) {
    if (input.type == Type::Next) move(ButtonNavigator::nextIndex(selection, count));
    if (input.type == Type::Previous) move(ButtonNavigator::previousIndex(selection, count));
    const int page = paged() ? gridPageSize() : listNav.pageRowsFor(rowCount());
    if (input.type == Type::NextPage) move(ButtonNavigator::nextPageIndex(selection, count, page));
    if (input.type == Type::PreviousPage) move(ButtonNavigator::previousPageIndex(selection, count, page));
  } else if (rowCount() > 0) {
    const int bookCount = rowCount();
    const int row = selection - CONTROL_COUNT;
    const auto moveBook = [&](const int next) { move(CONTROL_COUNT + next); };
    if (input.type == Type::Next) moveBook(ButtonNavigator::nextIndex(row, bookCount));
    if (input.type == Type::Previous) moveBook(ButtonNavigator::previousIndex(row, bookCount));
    const int page = paged() ? gridPageSize() : listNav.pageRowsFor(bookCount);
    if (input.type == Type::NextPage) moveBook(ButtonNavigator::nextPageIndex(row, bookCount, page));
    if (input.type == Type::PreviousPage) moveBook(ButtonNavigator::previousPageIndex(row, bookCount, page));
  }
}

bool LibraryActivity::isFinishedRow(const int row) {
  // Every recent row passed the same read-only check when the filter was built.
  if (sort == Sort::RecentlyRead && SETTINGS.libraryStatusFilter) {
    return SETTINGS.libraryStatusFilter == CrossPointSettings::LIBRARY_STATUS_FINISHED;
  }
  // Rows are drawn with only the file name (or the full path for recents).
  if (rowScratch.path.empty() || UITheme::getFileIcon(rowScratch.path) != UIIcon::Book) return false;
  const bool recentRow = sort == Sort::RecentlyRead;
  library::ClixRecord record{};
  uint32_t key = 0;
  if (recentRow) {
    key = static_cast<uint32_t>(std::hash<std::string>{}(rowScratch.path));
  } else {
    uint64_t pathHash = 0;
    const uint16_t ordinal = ordinalForRow(row);
    if (ordinal == UINT16_MAX || !index.readRecord(ordinal, record) || !index.readPathHash(record, pathHash)) {
      return false;
    }
    key = static_cast<uint32_t>(pathHash ^ (pathHash >> 32));
  }
  bool finished = false;
  if (finishedCache.lookup(key, finished)) return finished;

  if (recentRow) return false;
  std::string fullPath;
  if (!index.readPath(record, fullPath)) {
    LOG_ERR("LIB", "Cannot read Library book path");
    finishedCache.store(key, false);  // log once, not on every render
    return false;
  }
  finished = BookActions::isBookCompletedForList(fullPath);
  finishedCache.store(key, finished);
  return finished;
}

void LibraryActivity::resolveRecentBadgeWhileIdle() {
  // The pending mask was produced by the last completed list frame. Work
  // stays on the main task and keeps RenderLock for one book, so folder and
  // stats reads never compete with the renderer or outlive this activity.
  if (!uiReady || sort != Sort::RecentlyRead || SETTINGS.libraryStatusFilter || touchTracking ||
      pendingCacheDeletedFeedback || !recentBadgeWork.busy()) {
    return;
  }
  constexpr uint32_t idleDelayMs = 160;
  if (static_cast<uint32_t>(millis() - recentBadgeIdleSince) < idleDelayMs) return;
  if (mappedInput.hasPendingActivity()) return;

  const auto slot = recentBadgeWork.takeNext();
  const auto& books = RECENT_BOOKS.getBooks();
  if (slot && *slot < books.size()) {
    const auto& path = books[*slot].path;
    const auto key = static_cast<uint32_t>(std::hash<std::string>{}(path));
    bool finished = false;
    if (!finishedCache.lookup(key, finished)) {
      finished = BookActions::isBookCompletedForList(path);
      finishedCache.store(key, finished);
      recentBadgeWork.resolved(finished);
    }
  }
  if (recentBadgeWork.consumeRedraw()) requestUpdate();
}

void LibraryActivity::onFrontlightPanelClosed() {
  // The panel's Reading Stats page can set or clear a book's finished date.
  // ActivityManager calls this while it already holds the render lock.
  recentBadgeWork.reset();
  finishedCache.clear();
  rowsStale = true;
  if (sort == Sort::RecentlyRead && SETTINGS.libraryStatusFilter) {
    reloadAfterBookAction();
    return;
  }
  requestUpdate();
}

void LibraryActivity::listScreen(UiApp::ScreenType& screen, void* user) {
  static_cast<LibraryActivity*>(user)->buildListScreen(screen);
}

void LibraryActivity::provideRow(void* user, const uint16_t row, fui::ListItem& item) {
  auto* self = static_cast<LibraryActivity*>(user);
  if (!self->readBook(row, self->rowScratch, false)) {
    // Stays enabled: activating it rebuilds the index (openBook), the one useful action.
    item.label = tr(STR_LIBRARY_UNAVAILABLE);
    item.subtitle = tr(STR_LIBRARY_RESCAN);
    return;
  }
  if (self->isStack(row)) {
    // A series row: its name, then author · volumes · read; a tap opens the series.
    if (!self->readSeriesName(self->baseRowFor(row), self->seriesScratch)) self->seriesScratch.clear();
    char counts[64];
    formatStackCounts(self->stackSize(row), self->finishedInStack(row), counts, sizeof(counts));
    self->subtitleScratch = self->rowScratch.author;
    if (!self->subtitleScratch.empty()) self->subtitleScratch.append(" · ");
    self->subtitleScratch.append(counts);
    item.label = self->seriesScratch.empty() ? self->rowScratch.title.c_str() : self->seriesScratch.c_str();
    item.subtitle = self->subtitleScratch.c_str();
    static const fui::BitmapRef stackIcon = fui::bitmapFromIcon(ORBITINK_ICON(library));
    item.icon = stackIcon;
    item.actionValue = static_cast<int16_t>(row);
    return;
  }
  item.label = self->rowScratch.title.c_str();
  if (self->seriesOpen) {
    // On a series page the header names the author: each row gives its volume instead.
    self->volumeLabel(row, self->groupHeading);
    if (!self->groupHeading.empty()) item.subtitle = self->groupHeading.c_str();
  } else if (!self->rowScratch.author.empty()) {
    item.subtitle = self->rowScratch.author.c_str();
  }
  if (self->sort != Sort::RecentlyRead && SETTINGS.libraryUseMetadata && !self->seriesOpen &&
      (SETTINGS.libraryShowSeries || SETTINGS.libraryShowGenre)) {
    library::ClixRecord record{};
    const uint16_t ordinal = self->ordinalForRow(row);
    if (ordinal != UINT16_MAX && self->index.readRecord(ordinal, record) &&
        self->index.readSeries(record, self->seriesScratch) && self->index.readGenre(record, self->genreScratch) &&
        ((SETTINGS.libraryShowSeries && !self->seriesScratch.empty()) ||
         (SETTINGS.libraryShowGenre && !self->genreScratch.empty()))) {
      self->subtitleScratch = self->rowScratch.author;
      if (!self->subtitleScratch.empty()) self->subtitleScratch.append(" · ");
      if (SETTINGS.libraryShowSeries && !self->seriesScratch.empty()) {
        self->subtitleScratch.append(tr(STR_LIBRARY_SERIES));
        self->subtitleScratch.append(tr(STR_LABEL_COLON));
        self->subtitleScratch.push_back(' ');
        self->subtitleScratch.append(self->seriesScratch);
      }
      if (SETTINGS.libraryShowGenre && !self->genreScratch.empty()) {
        if (SETTINGS.libraryShowSeries && !self->seriesScratch.empty()) self->subtitleScratch.append(" · ");
        self->subtitleScratch.append(tr(STR_LIBRARY_GENRE));
        self->subtitleScratch.append(tr(STR_LABEL_COLON));
        self->subtitleScratch.push_back(' ');
        self->subtitleScratch.append(self->genreScratch);
      }
      item.subtitle = self->subtitleScratch.c_str();
    }
  }
  const bool finished = self->isFinishedRow(row);
  const UIIcon icon = finished ? UIIcon::BookCheck : UITheme::getFileIcon(self->rowScratch.path);
  item.icon = listIconFor(icon, 32);
  // A book started and not finished says how far in it is; the icon already marks a
  // finished one. Only on the R3 list, whose rows were read for the page in view.
  const int slot = static_cast<int>(row) - self->listPercentTop;
  if (self->r3Layout && !finished && self->listPercentTop >= 0 && slot >= 0 && slot < LIST_PAGE_MAX &&
      self->listPercentText[slot][0] != '\0') {
    item.value = self->listPercentText[slot];
  }
  item.actionValue = static_cast<int16_t>(row);
  // Grouped tabs read the index in series order but show no series headings.
  if (!SETTINGS.libraryListExpanded || self->grouped()) return;
  if (self->sort == Sort::DateAdded) {
    const uint16_t date = self->dateGroupForRow(row);
    if (row == 0 || date != self->dateGroupForRow(row - 1)) {
      if (date == 0) {
        self->groupHeading = "?";
      } else {
        char heading[32];
        const char separator = SETTINGS.dateSeparator == CrossPointSettings::DATE_SEPARATOR_PERIOD   ? '.'
                               : SETTINGS.dateSeparator == CrossPointSettings::DATE_SEPARATOR_HYPHEN ? '-'
                                                                                                     : '/';
        self->groupHeading = formatDateParts(heading, sizeof(heading), 1980u + (date >> 9), (date >> 5) & 15u,
                                             date & 31u, SETTINGS.dateFormat, separator)
                                 ? heading
                                 : "?";
      }
      item.sectionHeading = self->groupHeading.c_str();
    }
  } else if (self->sort == Sort::Series || self->sort == Sort::Genre) {
    if (self->metadataGroupForRow(row, self->groupHeading)) {
      library::foldInto(self->groupHeading, self->groupKeyScratch);
      if (row == 0 || !self->metadataGroupForRow(row - 1, self->previousGroupScratch)) {
        item.sectionHeading = self->groupHeading.c_str();
      } else {
        library::foldInto(self->previousGroupScratch, self->previousGroupKeyScratch);
        if (self->groupKeyScratch != self->previousGroupKeyScratch) item.sectionHeading = self->groupHeading.c_str();
      }
    }
  } else if (self->sort != Sort::RecentlyRead) {
    const uint32_t initial = self->groupForRow(row);
    if (row == 0 || initial != self->groupForRow(row - 1)) {
      self->groupHeading.clear();
      utf8AppendCodepoint(initial ? (initial >= 'a' && initial <= 'z' ? initial - 'a' + 'A' : initial) : '#',
                          self->groupHeading);
      item.sectionHeading = self->groupHeading.c_str();
    }
  }
}

bool LibraryActivity::metadataGroupForRow(const int row, std::string& out) {
  library::ClixRecord record{};
  const uint16_t ordinal = ordinalForRow(row);
  if (ordinal == UINT16_MAX || !index.readRecord(ordinal, record)) return false;
  const bool read = sort == Sort::Series ? index.readSeries(record, out) : index.readGenre(record, out);
  if (read && out.empty()) out = "-";
  return read;
}

uint16_t LibraryActivity::dateGroupForRow(const int row) {
  library::ClixRecord record{};
  const uint16_t ordinal = ordinalForRow(row);
  if (!index.readRecord(ordinal, record)) return 0;
  // A failed v5 upgrade may leave a v4 index temporarily visible.
  uint32_t timestamp = record.modificationTime;
  if (index.header().formatVersion >= 5 && !index.readCreationTime(ordinal, timestamp)) return 0;
  const uint16_t date = static_cast<uint16_t>(timestamp >> 16);
  const uint8_t month = static_cast<uint8_t>((date >> 5) & 15u);
  const uint8_t day = static_cast<uint8_t>(date & 31u);
  return month >= 1 && month <= 12 && day >= 1 && day <= 31 ? date : 0;
}

uint32_t LibraryActivity::groupForRow(const int row) {
  library::ClixRecord record{};
  if (!index.readRecord(ordinalForRow(row), record)) return 0;
  std::string key;
  if (sort == Sort::Title) {
    key.assign(record.fold, record.foldLen);
  } else {
    std::string author;
    if (!index.readAuthor(record, author)) return 0;
    key = library::fold(sort == Sort::AuthorLast ? library::surnameKey(author) : author);
  }
  return library::foldedGroupInitial(key);
}

void LibraryActivity::buildSortHeader(UiApp::ScreenType& screen) {
  const int16_t bandHeight = std::max<int16_t>(44, screen.theme().rowHeight);
  const auto band = screen.take(fui::LayoutAnchor::Top, bandHeight);
  const int16_t margin = UITheme::getInstance().getMetrics().contentSidePadding;
  auto labelStyle = screen.theme().bodyText;
  labelStyle.bold = true;
  const int16_t labelWidth = std::min<int16_t>(
      band.width / 3, uiTarget.measureText(labelStyle.font, tr(STR_LIBRARY_SORT_BY), labelStyle).width);
  // The 32px glyph sits inside a wider selection box with even side padding.
  const int16_t iconWidth = 48;
  const int16_t methodWidth = std::min<int16_t>(
      band.width - labelWidth - iconWidth - 4 * margin,
      std::max<int16_t>(
          (sort == Sort::AuthorLast || sort == Sort::AuthorFirst) ? 220 : 0,
          uiTarget.measureText(screen.theme().bodyText.font, sortLabel(sort), screen.theme().bodyText).width + 20));
  const int16_t gap = std::max<int16_t>(0, (band.width - 2 * margin - labelWidth - methodWidth - iconWidth) / 2);
  const fui::Rect label{static_cast<int16_t>(band.x + margin), band.y, labelWidth, band.height};
  const fui::Rect method{static_cast<int16_t>(label.right() + gap), band.y, methodWidth, band.height};
  const fui::Rect direction{static_cast<int16_t>(band.right() - margin - iconWidth), band.y, iconWidth, band.height};
  uiTarget.text(label, tr(STR_LIBRARY_SORT_BY), labelStyle);
  // Each target owns half of the adjacent whitespace. SDK buttons provide
  // their draw/selection state; explicit hit regions avoid enlarged overlap.
  fui::ButtonProps button;
  button.label = sortLabel(sort);
  button.text = screen.theme().bodyText;
  button.styles = fui::plainStyles();
  button.styles.selected = screen.theme().button.selected;
  button.state =
      mappedInput.hasTouchHardware() && showSelection && selection == 3 ? fui::StateSelected : fui::StateNormal;
  screen.button(button, method);
  button.label = nullptr;
  button.icon = fui::bitmapFromIcon(descending ? icon_arrow_down_wide_narrow_32 : icon_arrow_up_narrow_wide_32);
  button.state =
      mappedInput.hasTouchHardware() && showSelection && selection == 4 ? fui::StateSelected : fui::StateNormal;
  screen.button(button, direction);
  const int16_t split = static_cast<int16_t>((method.right() + direction.x) / 2);
  if (mappedInput.hasTouchHardware()) {
    screen.frame().hit(fui::Rect{band.x, band.y, static_cast<int16_t>(split - band.x), band.height}, ACTION_CONTROL, 3,
                       fui::InputTouch);
    screen.frame().hit(fui::Rect{split, band.y, static_cast<int16_t>(band.right() - split), band.height},
                       ACTION_CONTROL, 4, fui::InputTouch);
  }
  uiTarget.fill(fui::Rect{band.x, band.y, band.width, 1}, fui::Paint::solid(fui::Color::Black));
  uiTarget.fill(fui::Rect{band.x, static_cast<int16_t>(band.bottom() - 1), band.width, 1},
                fui::Paint::solid(fui::Color::Black));
}

void LibraryActivity::buildListScreen(UiApp::ScreenType& screen) {
#ifdef SIMULATOR
  simRowRects.clear();
#endif
  if (r3Layout) {
    buildR3Screen(screen);
    return;
  }
  const auto& metrics = UITheme::getInstance().getMetrics();
  int bounds[4]{};
  renderer.getOrientedViewableTRBL(&bounds[0], &bounds[1], &bounds[2], &bounds[3]);
  const int16_t headerBottom = static_cast<int16_t>(TouchHeaderBackButton::contentTop(renderer, mappedInput));
  const int buttonHintsHeight =
      mappedInput.hasTouchHardware() ? 0 : UITheme::getInstance().getMetrics().buttonHintsHeight;
  screen.setContentMarginFromScreen(fui::Insets{headerBottom, static_cast<int16_t>(bounds[1]),
                                                static_cast<int16_t>(FOOTER_HEIGHT + buttonHintsHeight + bounds[2]),
                                                static_cast<int16_t>(bounds[3])});
  // Every header icon owns a 44px touch box, with 10px of clearance.
  const int16_t controlSize = HEADER_CONTROL_SIZE;
  const auto header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  const int16_t right =
      static_cast<int16_t>(renderer.getScreenWidth() - bounds[1] - TouchHeaderBackButton::controlRightInset());
  if (mappedInput.hasTouchHardware()) {
    fui::ButtonProps action;
    action.action = ACTION_CONTROL;
    action.inputMask = fui::InputTouch;
    action.styles = fui::plainStyles();
    action.styles.selected = screen.theme().button.selected;
    action.icon = fui::bitmapFromIcon(icon_refresh_cw_32);
    action.value = 0;
    action.state = showSelection && selection == 0 ? fui::StateSelected : fui::StateNormal;
    screen.button(action,
                  fui::Rect{static_cast<int16_t>(right - 3 * controlSize - 2 * HEADER_CONTROL_GAP),
                            static_cast<int16_t>(header.y + header.height - controlSize), controlSize, controlSize});
    action.icon = fui::bitmapFromIcon(icon_search_32);
    action.value = 1;
    action.state = showSelection && selection == 1 ? fui::StateSelected : fui::StateNormal;
    screen.button(action,
                  fui::Rect{static_cast<int16_t>(right - 2 * controlSize - HEADER_CONTROL_GAP),
                            static_cast<int16_t>(header.y + header.height - controlSize), controlSize, controlSize});
    action.icon = fui::bitmapFromIcon(icon_ellipsis_vertical_32);
    action.value = 2;
    action.state = showSelection && selection == 2 ? fui::StateSelected : fui::StateNormal;
    // Give the small overflow icon a 56px touch target. Keep its bottom edge at
    // the header boundary so the expanded target cannot steal taps from sorting.
    action.hitPadding = fui::Insets{12, 6, 0, 6};
    screen.button(action,
                  fui::Rect{static_cast<int16_t>(right - controlSize),
                            static_cast<int16_t>(header.y + header.height - controlSize), controlSize, controlSize});
  }
  buildSortHeader(screen);
  if (mappedInput.hasTouchHardware()) buildStatusTabs(screen);
  // Status lines share the sort row's side padding instead of touching the bezel.
  const int16_t statusPadding = static_cast<int16_t>(metrics.contentSidePadding);
  const fui::Insets statusInsets{0, statusPadding, 0, statusPadding};
  if (scanFailed || index.ranksDegraded() || filterFailed) {
    const auto warning =
        screen.take(fui::LayoutAnchor::Top, uiTarget.lineHeight(screen.theme().smallText.font) + 8).inset(statusInsets);
    uiTarget.text(warning,
                  filterFailed ? tr(STR_LIBRARY_SEARCH_FAILED)
                  : scanFailed ? I18n::getInstance().get(scanFailureText)
                               : tr(STR_LIBRARY_UNSORTED),
                  screen.theme().smallText);
  }
  if (!query.empty()) {
    const auto search =
        screen.take(fui::LayoutAnchor::Top, uiTarget.lineHeight(screen.theme().smallText.font) + 8).inset(statusInsets);
    uiTarget.text(search, query.c_str(), screen.theme().smallText);
  }
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  if (rowCount() == 0) {
    if (!scanFailed && !filterFailed) {
      const char* message = tr(STR_LIBRARY_EMPTY);
      if (hasActiveFilter())
        message = tr(STR_LIBRARY_NO_RESULTS);
      else if (sort == Sort::RecentlyRead)
        message = tr(STR_NO_RECENT_BOOKS);
      screen.centeredText(message, screen.theme().bodyText);
    }
    return;
  }
  if (gridEnabled()) {
    buildGrid(screen);
    return;
  }
  fui::ListProps props;
  props.rowProvider = &LibraryActivity::provideRow;
  props.rowProviderCtx = this;
  props.count = static_cast<uint16_t>(rowCount());
  props.selectedIndex = showSelection ? static_cast<int16_t>(selection - CONTROL_COUNT) : -1;
  const auto reveal = swipeDelete.reveal(ACTION_DELETE);
  props.reveal = &reveal;
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch | fui::InputLongPress;
  props.iconSize = 28;
  props.labelText = screen.theme().bodyText;
  props.labelText.bold = true;
  props.labelText.maxLines = 1;
  props.headerText = screen.theme().bodyText;
  props.headerText.bold = true;
  props.rtl = I18N.isRightToLeft();
  configureUiList(props, screen.theme(), screen.body(), UiListRowType::WithSubtitle);
  props.subtitleText.maxLines = 3;
  listNav.selected = showSelection ? selection - CONTROL_COUNT : -1;
  listNav.top = topIndex;
  listNav.syncToProps(screen.body(), props.rowHeight, props.rowGap, rowCount(), props);
  topIndex = listNav.top;
  {
    screen.list(props);
  }
#ifdef SIMULATOR
  simRowRects.addList(screen.body(), listNav.top, listNav.drawnRows, props.rowHeight, std::max<int>(0, props.rowGap));
#endif
  queueRecentBadges(props);
}

namespace {
using OrbitInkTokens::r3;
using OrbitInkTokens::r3Span;

// A 76 x 76 reference-px square action at (x, y): filled ink when `active`, else outlined.
// Physical focus adds an inner ring.
void drawSquareAction(const GfxRenderer& renderer, const Rect& box, const freeink::Icon& icon, const bool active,
                      const bool focused) {
  using namespace OrbitInkTokens;
  if (active) {
    renderer.fillRoundedRect(box.x, box.y, box.width, box.height, kButtonRadius, Color::Black);
    if (focused) renderer.drawRoundedRect(box.x + 4, box.y + 4, box.width - 8, box.height - 8, 2, 3, false);
  } else {
    renderer.drawRoundedRect(box.x, box.y, box.width, box.height, kFrame, kButtonRadius, true);
    if (focused) OrbitInkUi::drawFocus(renderer, box);
  }
  drawLucideIcon(renderer, icon, box.x + (box.width - icon.w) / 2, box.y + (box.height - icon.h) / 2, !active);
}

// A header icon without a frame (R3 header-action); focus is the grey band of every list.
void drawHeaderAction(const GfxRenderer& renderer, const Rect& box, const freeink::Icon& icon, const bool focused) {
  if (focused) OrbitInkUi::drawFocus(renderer, box);
  OrbitInkUi::drawHeaderActionIcon(renderer, box, icon);
}

fui::Rect toUi(const Rect& r) {
  return fui::Rect{static_cast<int16_t>(r.x), static_cast<int16_t>(r.y), static_cast<int16_t>(r.width),
                   static_cast<int16_t>(r.height)};
}
}  // namespace

void LibraryActivity::buildR3Screen(UiApp::ScreenType& screen) {
  using namespace OrbitInkTokens;
  const bool focus = showSelection;
  OrbitInkUi::drawStatusBand(renderer);
  // The subtitle carries what the legacy screen printed above the list: a failure, an
  // unsorted index, or the active search.
  const char* subtitle = nullptr;
  if (filterFailed || groupFailed)
    subtitle = tr(STR_LIBRARY_SEARCH_FAILED);
  else if (scanFailed)
    subtitle = I18n::getInstance().get(scanFailureText);
  else if (index.ranksDegraded())
    subtitle = tr(STR_LIBRARY_UNSORTED);
#if !ORBITINK_UI_DENSITY_HIGH  // The Metalio shows the search in its page row.
  else if (!query.empty())
    subtitle = query.c_str();
#endif
  const int screenWidth = renderer.getScreenWidth();
  // The row under the heading: tabs on the Library, the series header on an open series.
  if (seriesOpen) {
    // Interface v10 (series): "Series" as the heading (the Library options stay on its own pages), then the
    // series' name, "Reading order" and its volumes with those finished.
    OrbitInkUi::drawHeader(renderer, tr(STR_LIBRARY_SERIES), true);
    const Rect back = OrbitInkUi::headingBackRect();
    if (focus && selection == 0) OrbitInkUi::drawFocus(renderer, back);
    screen.frame().hit(toUi(back), ACTION_CONTROL, 0, fui::InputTouch);
    const int width = screenWidth - 2 * kMargin;
#if ORBITINK_UI_DENSITY_HIGH
    char counts[64];
    formatStackCounts(seriesLength, seriesFinished, counts, sizeof(counts));
    constexpr int kInset = 18;
    constexpr int kLeadRadius = 4;
    const int extra = (seriesTitleLines() - 1) * kSeriesTitleStep;
    const Rect lead{kMargin, kSeriesTop, width, kSeriesHeader + extra};
    OrbitInkUi::fadeSurface(renderer, lead, 90, kSurface, 0, 95, kLeadRadius);
    const Rect text{kMargin + kInset, lead.y, width - 2 * kInset, lead.height};
    char kicker[64];
    BookOrbitHomeText::copyUppercase(tr(STR_LIBRARY_READING_ORDER), kicker, sizeof(kicker));
    OrbitInkUi::drawText(renderer, OrbitInkType::kicker(), text, lead.y + 36, kicker);
    OrbitInkUi::drawWrapped(renderer, seriesTitleFont(), text, lead.y + 87, kSeriesTitleStep, seriesTitle.c_str(),
                            seriesTitleLines());
    OrbitInkUi::drawText(renderer, OrbitInkType::meta(), text, lead.y + 134 + extra, counts);
#else
    const int extra = (seriesTitleLines() - 1) * kSeriesTitleStep;
    OrbitInkUi::drawWrapped(renderer, seriesTitleFont(), Rect{kMargin, 112, width, 32 + extra}, 136, kSeriesTitleStep,
                            seriesTitle.c_str(), seriesTitleLines(), OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, 146 + extra, width, 20}, 161 + extra,
                         tr(STR_LIBRARY_READING_ORDER));
#endif
  } else {
    if (nestedScreen()) {
      // With Swap Library/Files the Library is reached from the Menu: a nested screen with a
      // back arrow and no navigation bar (R3 interactions: no persistent navigation in a
      // nested screen). The arrow is touch only; Back and the edge swipe return Home too.
      drawLucideIcon(renderer, ORBITINK_ICON(back), kHeaderBackIconX, kHeaderIconY);
      const int textLeft = kTitleAfterBackX;
      const int textRight = OrbitInkUi::headingActionRect(renderer).x - kAction;
      OrbitInkUi::drawTitle(renderer, tr(STR_LIBRARY), textLeft, textRight - textLeft, true);
      if (subtitle && subtitle[0]) {
        OrbitInkUi::drawText(renderer, UI_10_FONT_ID,
                             Rect{textLeft, kSubtitleTop, screenWidth - textLeft - kMargin, kSubtitleHeight}, r3(124),
                             subtitle);
      }
    } else {
      OrbitInkUi::drawHeading(renderer, tr(STR_LIBRARY), subtitle, &ORBITINK_ICON(more));
    }
    // beta.4 reference (library): Search left of More, both 76 px. More holds the options
    // (Library settings, files, rescan) so no existing feature loses its entry.
    const Rect more = OrbitInkUi::headingActionRect(renderer);
    const Rect search = OrbitInkUi::headingSecondActionRect(renderer);
    drawHeaderAction(renderer, search, ORBITINK_ICON(search), focus && selection == 1);
    drawHeaderAction(renderer, more, ORBITINK_ICON(more), focus && selection == 0);
    screen.frame().hit(toUi(more), ACTION_CONTROL, 0, fui::InputTouch);
    screen.frame().hit(toUi(search), ACTION_CONTROL, 1, fui::InputTouch);

    // Text tabs over a rule: All, Books, Series.
    const char* tabs[] = {tr(STR_LIBRARY_VIEW_ALL), tr(STR_LIBRARY_VIEW_BOOKS), tr(STR_LIBRARY_VIEW_SERIES)};
    const Rect bar{kMargin, kTabsTop, screenWidth - 2 * kMargin, kTabsHeight};
    const OrbitInkUi::Tabs row{
        bar, tabs, 3, static_cast<int>(view), ORBITINK_UI_DENSITY_HIGH ? 29 : UI_12_FONT_ID, ORBITINK_UI_DENSITY_HIGH};
    OrbitInkUi::drawTabs(renderer, row);
    for (int i = 0; i < 3; i++) {
      screen.frame().hit(toUi(OrbitInkUi::tabRect(renderer, row, i)), ACTION_STATUS,
                         static_cast<int16_t>(STATUS_TAB_BASE + i), fui::InputTouch);
    }
  }

  // Sort row (an open series has none): Sort and Status, 212 x 56, their label at the left and
  // an icon at the right, then the grid or list switch. Kept when empty so a filter can be
  // reset. A fixed order (Series tab) keeps its button, without an icon or an action.
  if (!seriesOpen) {
    const char* label = tr(STR_LIBRARY_SORT_TITLE_AZ);
    const bool sortable = view != View::Series;
    const Sort shownSort = grouped() ? booksSort : sort;
    if (sortable && shownSort != Sort::Title)
      label = sortLabel(shownSort);
    else if (sortable && (grouped() ? booksDescending : descending))
      label = tr(STR_LIBRARY_SORT_TITLE_ZA);
    // The status button reads "Status" until a filter is on, then names it.
    static constexpr StrId STATUS[] = {StrId::STR_LIBRARY_STATUS_CHIP, StrId::STR_LIBRARY_STATUS_TO_READ,
                                       StrId::STR_IN_PROGRESS, StrId::STR_BOOKORBIT_STATUS_FINISHED};
    const char* status = I18N.get(STATUS[std::min<int>(SETTINGS.libraryStatusFilter, std::size(STATUS) - 1)]);
#if ORBITINK_UI_DENSITY_HIGH
    // Quiet links over one rule, each icon after its word.
    constexpr int kViewWidth = 72;
    const Rect viewBox{screenWidth - kMargin - kViewWidth, kToolbarTop, kViewWidth, kToolbarHeight - kRule};
    const Rect sortBox{kMargin, kToolbarTop, kStatusX - 12 - kMargin, viewBox.height};
    const Rect statusBox{kStatusX, kToolbarTop, viewBox.x - 8 - kStatusX, viewBox.height};
    const auto button = [&](const Rect& box, const char* text, const freeink::Icon* icon, const bool focused) {
      if (focused) OrbitInkUi::drawFocus(renderer, box);
      const int font = OrbitInkType::link();
      const int room = box.width - (icon ? icon->w + 10 : 0);
      const int textWidth = std::min(room, renderer.getTextWidth(font, text));
      OrbitInkUi::drawText(renderer, font, Rect{box.x, box.y, textWidth, box.height},
                           OrbitInkUi::middleBaseline(renderer, font, box.y, box.height), text);
      if (icon) drawLucideIcon(renderer, *icon, box.x + textWidth + 9, box.y + (box.height - icon->h + 1) / 2);
    };
    OrbitInkUi::drawRule(renderer, kMargin, kToolbarTop + kToolbarHeight - kRule, screenWidth - 2 * kMargin);
#else
    const int topRef = sortRowRef;
    const int top = r3(topRef);
    const int height = r3Span(topRef, sortRowHeightRef);
    // The view button against the right margin, the two others share the rest.
    const int gap = r3(8);
    const int viewWidth = r3Span(464, 64);
    const Rect viewBox{screenWidth - kMargin - viewWidth, top, viewWidth, height};
    const int half = (viewBox.x - gap - kMargin - gap) / 2;
    const Rect sortBox{kMargin, top, half, height};
    const Rect statusBox{kMargin + half + gap, top, viewBox.x - gap - (kMargin + half + gap), height};
    const auto button = [&](const Rect& box, const char* text, const freeink::Icon* icon, const bool focused) {
      renderer.drawRoundedRect(box.x, box.y, box.width, box.height, kFrame, kButtonRadius, true);
      if (focused) OrbitInkUi::drawFocus(renderer, box);
      int right = box.x + box.width - r3(8);
      if (icon) {
        right -= icon->w;
        drawLucideIcon(renderer, *icon, right, box.y + (box.height - icon->h + 1) / 2);
        right -= r3(8);
      }
      const int left = box.x + r3(9);
      OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{left, box.y, right - left, box.height}, top + 33, text,
                           OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
    };
#endif
    button(sortBox, label, sortable ? &ORBITINK_LINK_ICON(sort) : nullptr, focus && selection == 2);
    if (sortable) screen.frame().hit(toUi(sortBox), ACTION_CONTROL, 2, fui::InputTouch);
    button(statusBox, status, &ORBITINK_LINK_ICON(chevron_right), focus && selection == 3);
    screen.frame().hit(toUi(statusBox), ACTION_CONTROL, 3, fui::InputTouch);
    // The switch shows the layout it turns to.
#if ORBITINK_UI_DENSITY_HIGH
#define VIEW_ICON(name) ORBITINK_ICON(name)
#else
#define VIEW_ICON(name) ORBITINK_SMALL_ICON(name)
#endif
    const auto& layoutIcon = gridEnabled() ? VIEW_ICON(list) : VIEW_ICON(grid);
#if ORBITINK_UI_DENSITY_HIGH
    if (focus && selection == 4) OrbitInkUi::drawFocus(renderer, viewBox);
    drawLucideIcon(renderer, layoutIcon, viewBox.x + viewBox.width - layoutIcon.w - 12,
                   viewBox.y + (viewBox.height - layoutIcon.h) / 2);
#else
    OrbitInkUi::drawButton(renderer, viewBox, nullptr, false, focus && selection == 4, &layoutIcon);
#endif
    screen.frame().hit(toUi(viewBox), ACTION_CONTROL, 4, fui::InputTouch);
  }

  if (rowCount() == 0) {
    buildR3EmptyState(screen);
  } else {
    const int navTop = contentBottom();
    int bounds[4]{};
    renderer.getOrientedViewableTRBL(&bounds[0], &bounds[1], &bounds[2], &bounds[3]);
    screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(gridTop()), static_cast<int16_t>(bounds[1]),
                                                  static_cast<int16_t>(renderer.getScreenHeight() - navTop),
                                                  static_cast<int16_t>(bounds[3])});
    if (gridEnabled() && !seriesOpen)
      buildR3Grid(screen);
    else
      buildR3List(screen);
    if (!seriesOpen) buildPageRow(screen);
  }

  // Reached from the Menu when the Library tab holds the file browser: a nested screen, no bar.
  if (nestedScreen()) return;
  OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Library);
  for (int i = 0; i < static_cast<int>(OrbitNavBar::Destination::Count); i++) {
    screen.frame().hit(toUi(OrbitNavBar::cell(renderer, i)), ACTION_NAV, static_cast<int16_t>(i), fui::InputTouch);
  }
}

void LibraryActivity::queueRecentBadges(const fui::ListProps& props) {
  if (sort == Sort::RecentlyRead && !SETTINGS.libraryStatusFilter && listNav.trusts(props.count)) {
    // Use the actual full-row count after layout. The row provider can be
    // called for a clipped preview or a row that never appears at all.
    static_assert(RecentBooksStore::MAX_RECENT_BOOKS <= RecentBadgeWork::CAPACITY);
    const auto& books = RECENT_BOOKS.getBooks();
    const int end = std::min<int>(props.count, props.topIndex + listNav.inputPageRows());
    for (int row = props.topIndex; row < end; ++row) {
      const auto slot = library::recentHistoryRow(row, books.size(), recentRows, recentCount, descending);
      if (slot == UINT16_MAX) continue;
      const auto& path = books[slot].path;
      if (UITheme::getFileIcon(path) != UIIcon::Book) continue;
      bool finished = false;
      const auto key = static_cast<uint32_t>(std::hash<std::string>{}(path));
      if (!finishedCache.lookup(key, finished)) recentBadgeWork.queue(slot);
    }
  }
}

void LibraryActivity::buildR3EmptyState(UiApp::ScreenType& screen) {
  // Rendering a failure is not "no books": the subtitle already says what went wrong.
  if (scanFailed || filterFailed || groupFailed) return;
  // R3 02-library-empty: the illustration at y 260 under the filters, then the heading,
  // the explanation and one primary action. A search or status filter offers its reset.
  const bool narrowed = !query.empty() || SETTINGS.libraryStatusFilter != CrossPointSettings::LIBRARY_STATUS_ALL;
  // No series: say what the tab holds, and show the Books tab, where any book is.
  const bool seriesOnly = view == View::Series && !narrowed;
  // With no recent book, the way out is the whole card (sorted by title), not the catalog.
  const bool recentOnly = sort == Sort::RecentlyRead && !narrowed && !seriesOnly;
  // A search that finds nothing is edited; a status filter alone is reset.
  const bool searching = !query.empty();
  const char* heading = searching    ? tr(STR_LIBRARY_NO_RESULTS)
                        : seriesOnly ? tr(STR_LIBRARY_NO_SERIES)
                        : recentOnly ? tr(STR_NO_RECENT_BOOKS)
                                     : tr(STR_LIBRARY_NO_BOOKS);
  const char* explanation = searching    ? tr(STR_LIBRARY_NO_RESULTS_HINT)
                            : narrowed   ? tr(STR_LIBRARY_FILTER_EMPTY_HINT)
                            : seriesOnly ? tr(STR_LIBRARY_SERIES_EMPTY_HINT)
                            : recentOnly ? tr(STR_LIBRARY_RECENT_EMPTY_HINT)
                                         : tr(STR_LIBRARY_EMPTY_HINT);
  const char* action = searching                  ? tr(STR_LIBRARY_EDIT_SEARCH)
                       : narrowed                 ? tr(STR_LIBRARY_RESET_FILTER)
                       : seriesOnly || recentOnly ? tr(STR_LIBRARY_SHOW_ALL_BOOKS)
                                                  : tr(STR_LIBRARY_BROWSE_CATALOG);
  const int actionId = searching    ? EMPTY_ACTION_EDIT_SEARCH
                       : narrowed   ? EMPTY_ACTION_RESET_FILTER
                       : seriesOnly ? EMPTY_ACTION_BOOKS_TAB
                       : recentOnly ? EMPTY_ACTION_ALL_BOOKS
                                    : EMPTY_ACTION_CATALOG;
  LOG_INF("LIB", "Empty state: %s", heading);
  const Rect button = OrbitInkUi::drawEmptyState(
      renderer, ORBITINK_UI_DENSITY_HIGH ? 350 : 259,
      searching ? ORBITINK_LARGE_ICON(search) : ORBITINK_LARGE_ICON(bookshelf), heading, explanation, action);
  if (button.width > 0) screen.frame().hit(toUi(button), ACTION_EMPTY, static_cast<int16_t>(actionId), fui::InputTouch);
}

void LibraryActivity::loadGridPercents() {
  if (gridPercentPage == gridPageStart) return;
  gridPercentPage = gridPageStart;
  const int visible = std::min(gridPageSize(), rowCount() - gridPageStart);
  RecentBook book;
  BookOrbitBookStates::AbandonedBooks abandoned;
  for (int slot = 0; slot < GRID_PAGE_MAX; ++slot) {
    gridPercents[slot] = -1.0f;
    gridClosed[slot] = RecentBookProgress::Closed::No;
    gridFinished[slot] = -1;
    if (slot < visible && isStack(gridPageStart + slot)) {
      // A stack shows its read volumes instead of a progress bar.
      gridFinished[slot] = static_cast<int16_t>(finishedInStack(gridPageStart + slot));
      continue;
    }
    if (slot >= visible || !readBook(gridPageStart + slot, book)) continue;
    // Small records only; the book is not opened.
    const auto state = RecentBookProgress::loadListState(book, abandoned);
    gridPercents[slot] = state.percent;
    gridClosed[slot] = state.closed;
  }
}

void LibraryActivity::loadListPercents(const int top, const int rows) {
  if (!r3Layout || top == listPercentTop) return;
  listPercentTop = top;
  const int visible = std::min({rows, LIST_PAGE_MAX, rowCount() - top});
  RecentBook book;
  for (int slot = 0; slot < LIST_PAGE_MAX; ++slot) {
    listPercents[slot] = -1.0f;
    listPercentText[slot][0] = '\0';
    if (slot >= visible || isStack(top + slot) || !readBook(top + slot, book)) continue;
    listPercents[slot] = FsHelpers::hasEpubExtension(book.path) ? RecentBookProgress::loadCachedEpubPercent(book)
                                                                : RecentBookProgress::loadPercent(book);
    if (!RecentBookProgress::hasPercent(listPercents[slot]) || listPercents[slot] <= 0.0f) continue;
    snprintf(listPercentText[slot], sizeof(listPercentText[slot]), "%s",
             RecentBookProgress::formatPercent(listPercents[slot]).c_str());
  }
}

// On an open series: "Volume 2" ("Tome 2" in French) when the volume number is known.
bool LibraryActivity::volumeNumber(const int row, char* out, const size_t size) {
  library::ClixRecord record{};
  uint32_t bits = library::CLIX_UNKNOWN_SERIES_POSITION;
  const uint16_t ordinal = ordinalForRow(row);
  if (ordinal == UINT16_MAX || !index.readRecord(ordinal, record) || !index.readSeriesPosition(record, bits) ||
      bits == library::CLIX_UNKNOWN_SERIES_POSITION)
    return false;
  return NextBookFinder::formatSeriesPosition(bits, out, size);
}

void LibraryActivity::volumeLabel(const int row, std::string& out) {
  out.clear();
  char number[16];
  if (!volumeNumber(row, number, sizeof(number))) {
    out = tr(STR_LIBRARY_VOLUME_UNKNOWN);
    return;
  }
  char text[48];
  snprintf(text, sizeof(text), tr(STR_LIBRARY_VOLUME_FORMAT), number);
  out = text;
}

void LibraryActivity::buildR3Grid(UiApp::ScreenType& screen) {
  using namespace OrbitInkTokens;
  // 246 x 200 tiles in two columns (x 24 and 282). In a tile: the cover centred at the top, the
  // title (small bold role, centred, two lines at most), then one line with the author and the
  // book's state. A stack shows its series name and its volumes and read count; two outlines
  // peek 3 px right and up behind its first cover.
#if ORBITINK_UI_DENSITY_HIGH
  // Interface v10: 282 x 245 tiles over a shelf that greys towards its edge. The cover is centred
  // in its tile; the title (two lines at most) and the author with the book's state start at
  // the left, the author right under the title's last line.
  constexpr int tileGap = kShelfColumnGap;
  const int tileWidth = (renderer.getScreenWidth() - 2 * kMargin - tileGap) / 2;
  const int tileHeight = gridTileHeight();  // with the gap under it
  const int coverHeight = kShelfCoverHeight - (kShelfHeight + kShelfGap - tileHeight);
  const int coverWidth = coverHeight * kShelfCoverWidth / kShelfCoverHeight;
#else
  const int topRef = gridTop();
  const auto dy = [topRef](const int ref) { return r3(topRef + ref) - r3(topRef); };
  constexpr int tileGap = kGap;
  const int tileWidth = (renderer.getScreenWidth() - 2 * kMargin - tileGap) / 2;
  const int tileHeight = gridTileHeight();  // shorter when a wide calibration keeps a row
  int coverHeight = dy(kGridCoverRef) - std::max(0, dy(kGridTileRef + kGridGapRef) - tileHeight);
  int coverWidth = r3Span(93, kGridCoverWidthRef) * coverHeight / dy(kGridCoverRef);
  const int titleFont = UI_10_FONT_ID;
  const int authorFont = SMALL_FONT_ID;
  // Text lines under the cover, from the fonts' own metrics: where a UI font grows more than
  // the layout scale, the cover gives up the height the text needs, never the text its lines.
  const int titleAscent = renderer.getFontAscenderSize(titleFont);
  const int titleStep = dy(kGridTitleStepRef);
  const auto titleBaselineFor = [&](const int cover) {
    return std::max(cover + dy(kGridTitleBaselineRef) - dy(kGridCoverRef), cover + titleAscent * 9 / 10);
  };
  int titleBaseline = titleBaselineFor(coverHeight);
  const int excess = titleBaseline + titleStep + dy(kGridAuthorStepRef) + r3(6) - tileHeight;
  if (excess > 0) {
    const int fullHeight = coverHeight;
    coverHeight -= excess;
    coverWidth = coverWidth * coverHeight / fullHeight;
    titleBaseline = titleBaselineFor(coverHeight);
  }
#endif
  if (coverWidth != gridCoverWidth || coverHeight != gridCoverHeight) {
    gridCoverWidth = static_cast<int16_t>(coverWidth);
    gridCoverHeight = static_cast<int16_t>(coverHeight);
    loadedGridPageStart = -1;
    nextGridCoverRow = -1;
  }
  if (gridCovers) {
    // A cover is known by its file and its place: those of the last pages stay valid.
    if (gridCoversStale.exchange(false)) gridCovers->invalidate();
    gridCovers->beginPaint();
  }
  loadGridPercents();
  const int selectedRow = showSelection ? selection - CONTROL_COUNT : -1;
  const int visible = std::min(gridPageSize(), rowCount() - gridPageStart);
#if ORBITINK_UI_DENSITY_HIGH
  for (int shelf = 0; shelf < gridRows(); ++shelf) drawShelf(gridTop() + shelf * tileHeight, coverHeight);
#endif
  for (int slot = 0; slot < visible; ++slot) {
    const int row = gridPageStart + slot;
    const Rect tile{(slot % 2) ? kMargin + tileWidth + tileGap : kMargin, gridTop() + (slot / 2) * tileHeight,
                    tileWidth, tileHeight};
    if (!readBook(row, rowScratch)) continue;
    const bool stack = isStack(row);
    const int coverX = tile.x + (tile.width - coverWidth + (ORBITINK_UI_DENSITY_HIGH ? 1 : 0)) / 2;
#if ORBITINK_UI_DENSITY_HIGH
    if (row == selectedRow) OrbitInkUi::drawFocus(renderer, Rect{tile.x, tile.y, tile.width, kShelfHeight});
    constexpr int kShadow = 4;
    renderer.toneSurface(coverX + kShadow, tile.y + kShadow, coverWidth, coverHeight, kSurfaceDeep);
    for (int i = 2; stack && i >= 1; --i) {
      // The other volumes, 6 px to the right and 2 up each.
      const Rect back{coverX + 6 * i, tile.y - 2 * i, coverWidth, coverHeight};
      renderer.fillRect(back.x, back.y, back.width, back.height, false);
      renderer.drawRect(back.x, back.y, back.width, back.height, true);
    }
#else
    const int step = r3(kGridStackStepRef);
    // Focus: the grey band under the cover and its text, drawn first so the cover keeps
    // its own pixels. It stops short of the next row's series stack, which rises
    // 2 steps above that row.
    if (row == selectedRow) {
      OrbitInkUi::drawFocus(renderer, Rect{tile.x, tile.y, tile.width, tile.height - 2 * step});
    }
    for (int i = 2; stack && i >= 1; --i) {
      const Rect back{coverX + i * step, tile.y - i * step, coverWidth, coverHeight};
      renderer.fillRect(back.x, back.y, back.width, back.height, false);
      renderer.drawRect(back.x, back.y, back.width, back.height, true);
    }
#endif
    // drawCoverThumb() frames the picture itself; a missing cover is outlined below.
    if (!drawCoverThumb(rowScratch, coverX, tile.y, coverWidth, coverHeight)) {
      OrbitInkUi::drawMissingCover(renderer, Rect{coverX, tile.y, coverWidth, coverHeight});
    }
    const char* title = rowScratch.title.c_str();
    if (stack && readSeriesName(baseRowFor(row), seriesScratch) && !seriesScratch.empty()) {
      title = seriesScratch.c_str();
    }
#if ORBITINK_UI_DENSITY_HIGH
    constexpr auto kAlign = OrbitInkUi::Align::Start;
    constexpr int kTextInset = 15;
    constexpr int kTitleBaseline = 24;  // under the cover
    constexpr int kTitleStep = 31;
    constexpr int kAuthorStep = 32;
    const int titleTop = tile.y + coverHeight;
    const Rect text{tile.x + kTextInset, titleTop, tile.width - 2 * kTextInset, 2 * kTitleStep};
    const int titleLines =
        OrbitInkUi::drawWrapped(renderer, OrbitInkUi::bookTitleFont(renderer, title, OrbitInkType::strong()), text,
                                titleTop + kTitleBaseline, kTitleStep, title, 2);
    const int authorFont = uiFont(UiFace::Sans530, 23);
    const int baseline = titleTop + kTitleBaseline + (std::max(1, titleLines) - 1) * kTitleStep + kAuthorStep;
    const Rect line{text.x, baseline - 22, text.width, 28};
#else
    // Title and second line centred under the cover (maintainer's review of the grid).
    constexpr auto kAlign = OrbitInkUi::Align::Center;
    const int titleLines = OrbitInkUi::drawWrapped(
        renderer, titleFont, Rect{tile.x, tile.y + titleBaseline - titleAscent, tile.width, 2 * titleStep},
        tile.y + titleBaseline, titleStep, title, 2, kAlign, EpdFontFamily::BOLD);
    const int baseline = tile.y + titleBaseline + (std::max(1, titleLines) - 1) * titleStep + dy(kGridAuthorStepRef);
    const Rect line{tile.x, baseline - r3(18), tile.width, r3(24)};
#endif
    if (stack) {
      char counts[64];
      formatStackCounts(stackSize(row), std::max<int>(0, gridFinished[slot]), counts, sizeof(counts));
      OrbitInkUi::drawText(renderer, authorFont, line, baseline, counts, kAlign);
      OrbitInkUi::toneQuiet(renderer, line);
    } else {
      drawTileState(line, baseline, authorFont, slot);
    }
    screen.frame().hit(toUi(tile), ACTION_ROW, static_cast<int16_t>(row), fui::InputTouch | fui::InputLongPress);
#ifdef SIMULATOR
    simRowRects.add(row, toUi(tile));
#endif
  }
}

void LibraryActivity::drawTileState(const Rect& line, const int baseline, const int font, const int slot) const {
  using namespace OrbitInkTokens;
  // One centred group: the author, then "· Finished" or a mini track and its percentage. The
  // author gives way; the state is never cut.
  const char* const closed = RecentBookProgress::closedLabel(gridClosed[slot]);
  const bool reading = !closed && RecentBookProgress::hasPercent(gridPercents[slot]);
  std::string state;
  if (closed) state = closed;
  if (reading) state = RecentBookProgress::formatPercent(gridPercents[slot]);
  const std::string& author = rowScratch.author;
#if ORBITINK_UI_DENSITY_HIGH
  // The author, then the state in bold; the author gives way.
  constexpr int kStateGap = 7;
  const int stateFont = uiFont(UiFace::Inter700, 23, 0, true);
  const int width = state.empty() ? 0 : renderer.getTextWidth(stateFont, state.c_str());
  const int room = line.width - (width ? width + kStateGap : 0);
  const int used = std::min(room, renderer.getTextWidth(font, author.c_str()));
  const Rect authorBox{line.x, line.y, used, line.height};
  OrbitInkUi::drawText(renderer, font, authorBox, baseline, author.c_str());
  OrbitInkUi::toneQuiet(renderer, authorBox);
  if (width > 0) {
    const int x = line.x + (used > 0 ? used + kStateGap : 0);
    OrbitInkUi::drawText(renderer, stateFont, Rect{x, line.y, width, line.height}, baseline, state.c_str());
  }
#else
  if (state.empty()) {
    OrbitInkUi::drawText(renderer, font, line, baseline, author.c_str(), OrbitInkUi::Align::Center);
    return;
  }
  const char* separator = closed && !author.empty() ? "\xC2\xB7" : "";
  const int gap = r3(kGridTrackGapRef);
  const int trackWidth = reading ? r3(kGridTrackWidthRef) : 0;
  const int stateWidth = renderer.getTextWidth(font, state.c_str(), EpdFontFamily::BOLD);
  const int separatorWidth = separator[0] ? renderer.getTextWidth(font, separator) + 2 * gap : 0;
  const int tail = separatorWidth + stateWidth + (reading ? trackWidth + gap + (author.empty() ? 0 : gap) : 0);
  const int authorWidth =
      author.empty() ? 0 : std::min(renderer.getTextWidth(font, author.c_str()), std::max(0, line.width - tail));
  int x = line.x + (line.width - authorWidth - tail) / 2;
  OrbitInkUi::drawText(renderer, font, Rect{x, line.y, authorWidth, line.height}, baseline, author.c_str());
  x += authorWidth;
  if (separatorWidth > 0) {
    OrbitInkUi::drawText(renderer, font, Rect{x + gap, line.y, separatorWidth, line.height}, baseline, separator);
    x += separatorWidth;
  }
  if (reading) {
    if (!author.empty()) x += gap;
    const int height = r3(kGridTrackHeightRef);
    OrbitInkUi::drawProgress(renderer, Rect{x, baseline - r3(5) - height / 2, trackWidth, height},
                             std::clamp(static_cast<int>(gridPercents[slot] * 10.0f + 0.5f), 0, 1000));
    x += trackWidth + gap;
  }
  OrbitInkUi::drawText(renderer, font, Rect{x, line.y, stateWidth, line.height}, baseline, state.c_str(),
                       OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
#endif
}

void LibraryActivity::buildPageRow(UiApp::ScreenType& screen) {
  using namespace OrbitInkTokens;
  // Under the grid or the list: "Page 1 / 7" between a previous and a next button, each drawn
  // only when it leads somewhere. Swipes turn the pages too.
  const int pageSize = gridPageSize();
  const int pages = std::max(1, (rowCount() + pageSize - 1) / pageSize);
  const int page = std::min(pages - 1, gridPageStart / pageSize);
  const int bottom = contentBottom();
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int width = 68;
  constexpr int height = kPageRow - 5;
  const int top = bottom - kPageRow + 3;
  const Rect previous{kMargin, top, width, height};
  const Rect next{renderer.getScreenWidth() - kMargin - width, top, width, height};
  OrbitInkUi::drawRule(renderer, kMargin, bottom - kPageRow, renderer.getScreenWidth() - 2 * kMargin);
  char text[32];
  snprintf(text, sizeof(text), tr(STR_PAGE_OF_FORMAT), page + 1, pages);
  const int font = uiFont(UiFace::Sans530, 25);
  const int baseline = OrbitInkUi::middleBaseline(renderer, font, top, height);
  const int left = previous.x + width;
  const int room = next.x - left;
  const int pageWidth = renderer.getTextWidth(font, text);
  if (query.empty()) {
    OrbitInkUi::drawText(renderer, font, Rect{left, top, room, height}, baseline, text, OrbitInkUi::Align::Center);
  } else {
    // The search after the page, with the word that clears it.
    constexpr int kQueryGap = 14;
    constexpr int kClearGap = 6;
    const int queryFont = uiFont(UiFace::Sans530, 23);
    const int clearFont = uiFont(UiFace::Sans700, 23);
    const int clearWidth = renderer.getTextWidth(clearFont, tr(STR_LIBRARY_CLEAR_SEARCH));
    const int queryWidth = std::min(renderer.getTextWidth(queryFont, query.c_str()),
                                    room - pageWidth - clearWidth - kQueryGap - kClearGap);
    int x = left + (room - pageWidth - queryWidth - clearWidth - kQueryGap - kClearGap) / 2;
    OrbitInkUi::drawText(renderer, font, Rect{x, top, pageWidth, height}, baseline, text);
    x += pageWidth + kQueryGap;
    const Rect clear{x, top, queryWidth + kClearGap + clearWidth, height};
    OrbitInkUi::drawText(renderer, queryFont, Rect{x, top, queryWidth, height}, baseline, query.c_str());
    x += queryWidth + kClearGap;
    OrbitInkUi::drawText(renderer, clearFont, Rect{x, top, clearWidth, height}, baseline, tr(STR_LIBRARY_CLEAR_SEARCH));
    screen.frame().hit(toUi(clear), ACTION_STATUS, static_cast<int16_t>(STATUS_CLEAR_QUERY), fui::InputTouch);
  }
  const auto arrow = [&](const Rect& box, const freeink::Icon& icon) {
    drawLucideIcon(renderer, icon, box.x + (box.width - icon.w) / 2, box.y + (box.height - icon.h) / 2);
  };
#else
  const int width = r3(kPageButtonWidthRef);
  const int height = r3(kPageButtonHeightRef);
  const int top = bottom - kPageRow + r3(1);
  const Rect previous{kMargin, top, width, height};
  const Rect next{renderer.getScreenWidth() - kMargin - width, top, width, height};
  char text[32];
  snprintf(text, sizeof(text), tr(STR_PAGE_OF_FORMAT), page + 1, pages);
  const int left = previous.x + width;
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{left, top, next.x - left, height}, top + r3(27), text,
                       OrbitInkUi::Align::Center);
  const auto arrow = [&](const Rect& box, const freeink::Icon& icon) {
    OrbitInkUi::drawButton(renderer, box, nullptr, false, false, &icon);
  };
#endif
  // The touch target takes the row's whole height and the screen's margin.
  const auto target = [&](const Rect& button, const int value) {
    const int x = button.x == kMargin ? 0 : button.x - r3(12);
    screen.frame().hit(toUi(Rect{x, top, width + kMargin + r3(12), bottom - top}), ACTION_STATUS,
                       static_cast<int16_t>(value), fui::InputTouch);
  };
  // The Metalio keeps both arrows in place; only those that lead somewhere answer.
  constexpr bool kFixedArrows = ORBITINK_UI_DENSITY_HIGH;
  if (page > 0) target(previous, STATUS_PAGE_PREVIOUS);
  if (page + 1 < pages) target(next, STATUS_PAGE_NEXT);
  if (kFixedArrows || page > 0) arrow(previous, ORBITINK_SMALL_ICON(chevron_left));
  if (kFixedArrows || page + 1 < pages) arrow(next, ORBITINK_SMALL_ICON(chevron_right));
}

void LibraryActivity::buildR3List(UiApp::ScreenType& screen) {
  using namespace OrbitInkTokens;
  // The shared book row without its trailing resume button; the whole row opens the book's detail (or the series).
  // Pages of whole rows, like the grid: a row is never cut by the navigation.
  const int top = gridTop();
  const Rect firstCover = listCoverRect(top, 0);
  if (firstCover.width != gridCoverWidth || firstCover.height != gridCoverHeight) {
    gridCoverWidth = static_cast<int16_t>(firstCover.width);
    gridCoverHeight = static_cast<int16_t>(firstCover.height);
    loadedGridPageStart = -1;
    nextGridCoverRow = -1;
  }
  if (gridCovers) {
    // A cover is known by its file and its place: those of the last pages stay valid.
    if (gridCoversStale.exchange(false)) gridCovers->invalidate();
    gridCovers->beginPaint();
  }
  loadGridPercents();
  const int selectedRow = showSelection ? selection - CONTROL_COUNT : -1;
  const int rows = gridPageSize();
  const int visible = std::min(rows, rowCount() - gridPageStart);
  int rowTop = top;
  const int listBottom =
      contentBottom() - gridBottomGap() - (seriesOpen ? kSeriesContinueGap + kSeriesContinueHeight : 0);
  for (int slot = 0; slot < visible; ++slot) {
    const int row = gridPageStart + slot;
    const int missing = missingVolume(row);
    if (!missing && !readBook(row, rowScratch)) continue;
    const bool stack = isStack(row);
    const char* title = rowScratch.title.c_str();
    if (stack && readSeriesName(baseRowFor(row), seriesScratch) && !seriesScratch.empty())
      title = seriesScratch.c_str();
    char counts[64];
    const char* subtitle = rowScratch.author.c_str();
    if (missing) {
      snprintf(counts, sizeof(counts), tr(STR_LIBRARY_VOLUME_MISSING), missing);
      title = counts;
      subtitleScratch = tr(STR_LIBRARY_SEARCH_CATALOG);
#if !ORBITINK_UI_DENSITY_HIGH
      subtitleScratch.push_back('.');
#endif
      subtitle = subtitleScratch.c_str();
    } else if (stack) {
      formatStackCounts(stackSize(row), std::max<int>(0, gridFinished[slot]), counts, sizeof(counts));
      subtitle = counts;
    } else if (seriesOpen) {
      // "Volume 1 · Mara Ellison".
      volumeLabel(row, subtitleScratch);
      if (!subtitleScratch.empty() && !rowScratch.author.empty()) subtitleScratch.append(" \xC2\xB7 ");
      subtitleScratch.append(rowScratch.author);
      subtitle = subtitleScratch.c_str();
    }
    std::string state;
    const char* const closed = RecentBookProgress::closedLabel(gridClosed[slot]);
    if (!stack && !missing && closed && !(seriesOpen && finishedBaseRow(baseRowFor(row)))) {
      state = closed;
    } else if (seriesOpen && !missing) {
      // The volumes of a series all tell how far they were read, from 0 to 100 %.
      const bool finished = finishedBaseRow(baseRowFor(row));
      state = RecentBookProgress::formatPercent(finished ? 100.0f : std::max(0.0f, gridPercents[slot]));
    } else if (!stack && !missing && RecentBookProgress::hasPercent(gridPercents[slot])) {
      state = RecentBookProgress::formatPercent(gridPercents[slot]);
    }
    // A long title and a long author take two lines each while the page has room for the rows
    // after this one.
    const int spare = listBottom - rowTop - (visible - slot) * (seriesOpen ? kSeriesRow : kListRow);
    const ListRow list = listRow(rowTop, spare, stack || missing, title, subtitle, state.c_str());
    const int rowHeight = missing ? kMissingRow : list.height;
    // The whole row opens the book's sheet, or the series.
    const Rect cover = listCoverRect(rowTop, rowHeight);
    const Rect hit{kMargin, rowTop, renderer.getScreenWidth() - 2 * kMargin, rowHeight};
    drawListRow(list, hit, title, subtitle, state.c_str());
    // Focus: the grey band of every list, before the cover so the cover keeps its pixels.
    if (row == selectedRow) OrbitInkUi::drawFocus(renderer, Rect{hit.x, hit.y, hit.width, hit.height - 1});
    if (stack || missing) {
      // A series, or a volume that is not here: a mark in the cover's place.
      const auto& mark = missing ? ORBITINK_ICON(warning) : ORBITINK_ICON(series);
      drawLucideIcon(renderer, mark, cover.x, rowTop + (rowHeight - OrbitInkTokens::kRule - mark.h) / 2);
    } else if (!drawCoverThumb(rowScratch, cover.x, cover.y, cover.width, cover.height)) {
      OrbitInkUi::drawMissingCover(renderer, cover);
    }
    screen.frame().hit(toUi(hit), ACTION_ROW, static_cast<int16_t>(row), fui::InputTouch | fui::InputLongPress);
#ifdef SIMULATOR
    simRowRects.add(row, toUi(hit));
#endif
    rowTop += rowHeight;
  }
  if (seriesOpen) {
    // The missing volume first: it is never skipped silently. Else "Continue the series", from
    // the earliest volume not finished, or the series is complete.
    const bool gap = missingCount > 0;
    const int next = gap ? missingVolumes[0].row : seriesContinueRow();
    if (next >= 0) {
      const char* label = gap ? tr(STR_LIBRARY_FIND_MISSING) : tr(STR_LIBRARY_CONTINUE_SERIES);
      const freeink::Icon& icon = gap ? ORBITINK_SMALL_ICON(search) : ORBITINK_SMALL_ICON(arrow_right);
      int width = renderer.getScreenWidth() - 2 * kMargin;
#if ORBITINK_UI_DENSITY_HIGH
      width = std::min(width, renderer.getTextWidth(OrbitInkType::action(), label) + 2 * 24 + 12 + icon.w);
#endif
      const Rect button{kMargin, rowTop + kSeriesContinueGap, width, kSeriesContinueHeight};
      OrbitInkUi::drawButton(renderer, button, label, true, false, &icon, true);
      screen.frame().hit(toUi(button), ACTION_RESUME, static_cast<int16_t>(next), fui::InputTouch);
    } else if (seriesFinished >= seriesLength && seriesLength > 0) {
      const Rect line{kMargin, rowTop + kSeriesContinueGap, renderer.getScreenWidth() - 2 * kMargin,
                      ORBITINK_UI_DENSITY_HIGH ? 31 : 24};
      OrbitInkUi::drawText(renderer, OrbitInkType::meta(), line, line.y + (ORBITINK_UI_DENSITY_HIGH ? 24 : 19),
                           tr(STR_LIBRARY_SERIES_COMPLETE));
    }
  }
  // The page row says it for the Library; an open series has none.
  if (!seriesOpen) return;
  const auto& theme = screen.theme();
  fui::drawListScrollIndicator(screen.frame().target(), screen.body(), static_cast<uint32_t>(rowCount()),
                               static_cast<uint32_t>(rows), static_cast<uint32_t>(gridPageStart), theme.listScrollWidth,
                               theme.listScrollSide, theme.listScrollInset);
}

Rect LibraryActivity::listCoverRect(const int rowTop, const int rowHeight) const {
#if ORBITINK_UI_DENSITY_HIGH
  const int width = seriesOpen ? 71 : 44;
  const int height = seriesOpen ? 107 : 66;
  return Rect{OrbitInkTokens::kMargin, rowTop + (rowHeight - OrbitInkTokens::kRule - height + 1) / 2, width, height};
#else
  return Rect{OrbitInkTokens::kMargin, rowTop + (rowHeight - OrbitInkTokens::kRule - 63 + 1) / 2, 42, 63};
#endif
}

int LibraryActivity::seriesTitleFont() const {
#if ORBITINK_UI_DENSITY_HIGH
  if (display_charset::fits(seriesTitle.c_str())) return uiFont(UiFace::Title660, 46, -20);
#else
  if (display_charset::fits(seriesTitle.c_str())) return TITLE_FONT_ID;
#endif
  return UI_12_FONT_ID;
}

int LibraryActivity::seriesTitleLines() const {
  constexpr int kMaxLines = 2;
  const int width = renderer.getScreenWidth() - 2 * (OrbitInkTokens::kMargin + (ORBITINK_UI_DENSITY_HIGH ? 18 : 0));
  if (seriesTitle.empty()) return 1;
  return std::max(
      1, static_cast<int>(renderer.wrappedText(seriesTitleFont(), seriesTitle.c_str(), width, kMaxLines).size()));
}

#if ORBITINK_UI_DENSITY_HIGH
// A row's shelf: a grey that comes up behind the covers' lower half and stops under them.
void LibraryActivity::drawShelf(const int top, const int coverHeight) const {
  using namespace OrbitInkTokens;
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  const auto fade = [&](const int from, const int to, const int first, const int last) {
    OrbitInkUi::fadeSurface(renderer, Rect{kMargin, top + from, width, to - from}, 180, first, last);
  };
  fade(coverHeight - 72, coverHeight - 23, 0, kSurfaceLight);
  fade(coverHeight - 23, coverHeight + 1, kSurfaceLight, kSurface);
  fade(coverHeight + 1, coverHeight + 3, kSurface, 0);
}

#endif

// A row of the list or a volume of an open series: where its texts go, on the lines that fit.
LibraryActivity::ListRow LibraryActivity::listRow(const int top, const int spare, const bool stack, const char* title,
                                                  const char* subtitle, const char* state) const {
  using namespace OrbitInkTokens;
  constexpr int kPadding = ORBITINK_UI_DENSITY_HIGH ? 21 : 4;
  constexpr int kGap = ORBITINK_UI_DENSITY_HIGH ? 17 : 12;
  ListRow row;
  const Rect cover = listCoverRect(top, 0);
  row.x = stack ? kMargin + ORBITINK_ICON(series).w + kGap : cover.x + cover.width + kGap;
  row.right = renderer.getScreenWidth() - kMargin - ORBITINK_SMALL_ICON(chevron_right).w - kGap;
#if ORBITINK_UI_DENSITY_HIGH
  row.titleFont =
      display_charset::fits(title) ? uiFont(UiFace::Title700, seriesOpen ? 32 : 31) : OrbitInkType::strong();
  row.textGap = seriesOpen ? 2 : stack ? 5 : 0;  // a book's title holds the gap in its own leading
#else
  row.titleFont = UI_12_FONT_ID;
  row.textGap = stack || seriesOpen ? 10 : 2;
#endif
  row.subtitleFont = OrbitInkType::meta();
  row.stateWidth = state[0] ? renderer.getTextWidth(OrbitInkType::meta(), state) : 0;
  const int width = row.right - (row.stateWidth ? row.stateWidth + kGap : 0) - row.x;
  const auto lines = [&](const int font, const char* text) {
    const auto style =
        !ORBITINK_UI_DENSITY_HIGH && font == row.titleFont ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
    return text[0] ? static_cast<int>(renderer.wrappedText(font, text, width, 2, style).size()) : 0;
  };
  row.width = width;
  row.titleLines = std::max(1, lines(row.titleFont, title));
  row.subtitleLines = lines(row.subtitleFont, subtitle);
  const int nominal = seriesOpen ? kSeriesRow : kListRow;
  const auto height = [&] {
    return std::max(nominal,
                    row.titleLines * kListTextStep + row.textGap + row.subtitleLines * kListNoteStep + kPadding);
  };
  if (height() > nominal + spare) row.subtitleLines = std::min(row.subtitleLines, 1);
  if (height() > nominal + spare) row.titleLines = 1;
  row.height = height();
  return row;
}

void LibraryActivity::drawListRow(const ListRow& row, const Rect& box, const char* title, const char* subtitle,
                                  const char* state) const {
  using namespace OrbitInkTokens;
  const int textGap = ORBITINK_UI_DENSITY_HIGH ? row.textGap + 4 : row.textGap;
  const int middle = box.y + (box.height - kRule) / 2;
  const freeink::Icon& chevron = ORBITINK_SMALL_ICON(chevron_right);
  drawLucideIcon(renderer, chevron, box.x + box.width - chevron.w, middle - chevron.h / 2);
  if (row.stateWidth > 0) {
    const int font = OrbitInkType::meta();
    OrbitInkUi::drawText(
        renderer, font, Rect{row.right - row.stateWidth, box.y, row.stateWidth, box.height},
        OrbitInkUi::middleBaseline(renderer, font, box.y, box.height - kRule) + (ORBITINK_UI_DENSITY_HIGH ? 0 : 2),
        state);
  }
  const int block = row.titleLines * kListTextStep + row.subtitleLines * kListNoteStep + textGap;
  int y = middle - block / 2;
  OrbitInkUi::drawWrapped(renderer, row.titleFont, Rect{row.x, y, row.width, row.titleLines * kListTextStep}, y + 24,
                          kListTextStep, title, row.titleLines, OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
  y += row.titleLines * kListTextStep + textGap;
#if ORBITINK_UI_DENSITY_HIGH
  const int noteBaseline = OrbitInkUi::middleBaseline(renderer, row.subtitleFont, y, kListNoteStep);
#else
  const int noteBaseline = y + (row.textGap > 2 ? 14 : 16);
#endif
  OrbitInkUi::drawWrapped(renderer, row.subtitleFont, Rect{row.x, y, row.width, row.subtitleLines * kListNoteStep},
                          noteBaseline, kListNoteStep, subtitle, row.subtitleLines);
  OrbitInkUi::drawRule(renderer, box.x, box.y + box.height - kRule, box.width);
}

int LibraryActivity::seriesContinueRow() {
  for (int row = 0; row < rowCount(); ++row) {
    if (!finishedBaseRow(baseRowFor(row))) return row;
  }
  return -1;
}

void LibraryActivity::resumeRow(const int row) {
  RecentBook book;
  if (!readBook(row, book)) return;
  app.clearTapFlash();
  recentBadgeWork.reset();
  index.close();
  onSelectBook(book.path);
}

void LibraryActivity::onResumeEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<LibraryActivity*>(user);
  if (event.value < 0 || event.value >= self->rowCount()) return;
  if (self->missingVolume(event.value))
    self->searchMissingVolume();
  else
    self->resumeRow(event.value);
}

void LibraryActivity::buildGrid(UiApp::ScreenType& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int count = rowCount();
  const int pageCount = (count + gridPageSize() - 1) / gridPageSize();
  const auto title = screen.take(fui::LayoutAnchor::Top,
                                 static_cast<int16_t>(uiTarget.lineHeight(screen.theme().bodyText.font) + GRID_GAP));
  fui::Rect pageIndicator{};
  if (pageCount > 1) pageIndicator = screen.take(fui::LayoutAnchor::Bottom, 16, GRID_GAP);
  const fui::Rect area = screen.body();
  const int16_t cellWidth = std::max<int16_t>(1, (area.width - 2 * GRID_GAP) / GRID_COLUMNS);
  const int16_t cellHeight = std::max<int16_t>(1, (area.height - 2 * GRID_GAP) / GRID_COLUMNS);
  const int16_t coverHeight =
      std::max<int16_t>(1, std::min<int16_t>(cellHeight - 2 * GRID_SELECTION_OUTER_INSET,
                                             (cellWidth - 2 * GRID_SELECTION_OUTER_INSET) * 3 / 2));
  const int16_t coverWidth =
      std::max<int16_t>(1, std::min<int16_t>(cellWidth - 2 * GRID_SELECTION_OUTER_INSET, coverHeight * 2 / 3));
  if (coverWidth != gridCoverWidth || coverHeight != gridCoverHeight) {
    gridCoverWidth = coverWidth;
    gridCoverHeight = coverHeight;
    loadedGridPageStart = -1;
    nextGridCoverRow = -1;
  }

  const int selectedRow = selection - CONTROL_COUNT;
  if (selectedRow >= gridPageStart && selectedRow < gridPageStart + gridPageSize() && selectedRow < count &&
      readBook(selectedRow, rowScratch)) {
    const bool hasProgress = gridProgressRow == selectedRow && RecentBookProgress::hasPercent(gridProgress);
    subtitleScratch.clear();
    if (hasProgress) subtitleScratch.assign("  ·  ").append(RecentBookProgress::formatPercent(gridProgress));
    auto style = screen.theme().bodyText;
    style.maxLines = 1;
    // Center the whole title row between the sort divider and the first cover.
    const int16_t coverTop = static_cast<int16_t>(area.y + (cellHeight - coverHeight) / 2);
    const int16_t bandTop = static_cast<int16_t>(title.y - metrics.verticalSpacing);
    const fui::Rect titleBand{title.x, bandTop, title.width, static_cast<int16_t>(coverTop - bandTop)};
    const fui::Rect textBand = titleBand.inset(fui::Insets{0, static_cast<int16_t>(metrics.contentSidePadding), 0,
                                                           static_cast<int16_t>(metrics.contentSidePadding)});
    const int16_t suffixWidth =
        hasProgress ? uiTarget.measureText(style.font, subtitleScratch.c_str(), style).width : 0;
    const int16_t titleWidth = std::max<int16_t>(0, textBand.width - suffixWidth);
    const std::string visibleTitle =
        renderer.truncatedText(uiScaleSpec().bodyFontId, rowScratch.title.c_str(), titleWidth,
                               style.bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
    const int16_t drawnTitleWidth = uiTarget.measureText(style.font, visibleTitle.c_str(), style).width;
    uiTarget.text(fui::Rect{textBand.x, textBand.y, titleWidth, textBand.height}, visibleTitle.c_str(), style);
    if (hasProgress)
      uiTarget.text(
          fui::Rect{static_cast<int16_t>(textBand.x + drawnTitleWidth), textBand.y, suffixWidth, textBand.height},
          subtitleScratch.c_str(), style);
  }

  if (gridCovers) {
    // A cover is known by its file and its place: those of the last pages stay valid.
    if (gridCoversStale.exchange(false)) gridCovers->invalidate();
    gridCovers->beginPaint();
  }
  const int visible = std::min(gridPageSize(), count - gridPageStart);
  for (int slot = 0; slot < visible; ++slot) {
    const int row = gridPageStart + slot;
    const int col = slot % GRID_COLUMNS;
    const int line = slot / GRID_COLUMNS;
    const fui::Rect cell{static_cast<int16_t>(area.x + col * (cellWidth + GRID_GAP)),
                         static_cast<int16_t>(area.y + line * (cellHeight + GRID_GAP)), cellWidth, cellHeight};
    const int16_t x = static_cast<int16_t>(cell.x + (cell.width - coverWidth) / 2);
    const int16_t y = static_cast<int16_t>(cell.y + (cell.height - coverHeight) / 2);
    const bool available = readBook(row, rowScratch);
    // The legacy grid draws its own rounded frame around the slot.
    const bool drawn = available && drawCoverThumb(rowScratch, x, y, coverWidth, coverHeight, false);
    if (!drawn) {
      renderer.fillRoundedRect(x, y, coverWidth, coverHeight, GRID_COVER_CORNER_RADIUS, Color::White);
      if (coverWidth >= 36 && coverHeight >= 36)
        drawLucideIcon(renderer, icon_book_marked_32, x + (coverWidth - 32) / 2, y + (coverHeight - 32) / 2);
    }
    renderer.maskRoundedRectOutsideCorners(x, y, coverWidth, coverHeight, GRID_COVER_CORNER_RADIUS, Color::White);
    renderer.drawRoundedRect(x, y, coverWidth, coverHeight, 2, GRID_COVER_CORNER_RADIUS, true);
    if (row == selectedRow) {
      renderer.drawRoundedRect(x - GRID_SELECTION_PADDING, y - GRID_SELECTION_PADDING,
                               coverWidth + 2 * GRID_SELECTION_PADDING, coverHeight + 2 * GRID_SELECTION_PADDING, 3,
                               GRID_COVER_CORNER_RADIUS + GRID_SELECTION_PADDING, true);
      renderer.drawRoundedRect(
          x - GRID_SELECTION_OUTER_INSET, y - GRID_SELECTION_OUTER_INSET, coverWidth + 2 * GRID_SELECTION_OUTER_INSET,
          coverHeight + 2 * GRID_SELECTION_OUTER_INSET, 1, GRID_COVER_CORNER_RADIUS + GRID_SELECTION_OUTER_INSET, true);
    }
    if (available) {
      screen.frame().hit(cell, ACTION_ROW, static_cast<int16_t>(row), fui::InputTouch | fui::InputLongPress);
#ifdef SIMULATOR
      simRowRects.add(row, cell);
#endif
    }
  }

  if (pageCount > 1) {
    constexpr int dotSize = 6;
    constexpr int dotGap = 8;
    const int dotsWidth = pageCount * dotSize + (pageCount - 1) * dotGap;
    const int startX = pageIndicator.x + (pageIndicator.width - dotsWidth) / 2;
    for (int page = 0; page < pageCount; ++page) {
      const int x = startX + page * (dotSize + dotGap);
      if (page == gridPageStart / gridPageSize())
        renderer.fillRect(x, pageIndicator.y + 4, dotSize, dotSize, true);
      else
        renderer.drawRect(x, pageIndicator.y + 4, dotSize, dotSize, true);
    }
  }
}

bool LibraryActivity::drawCoverThumb(const RecentBook& book, const int x, const int y, const int width,
                                     const int height, const bool frame) {
  const RecentBook* recent = recentBookForPath(book.path);
  std::string path;
  if (recent && !recent->coverBmpPath.empty()) {
    path = UITheme::getCoverThumbPath(recent->coverBmpPath, width, height);
  } else if (!recent && r3Layout && FsHelpers::hasEpubExtension(book.path)) {
    // A book never opened here (0.1.0-beta.2: series stacks show the real first-volume
    // cover): its thumbnail sits in its EPUB cache, written by loadGridCover().
    path = Epub(book.path, ORBITINK_DATA_DIR).getThumbBmpPath(width, height);
  }
  if (path.empty()) return false;
  const uint32_t key = CoverRegionCache::keyFor(path.c_str(), x, y, width, height);
  if (gridCovers && gridCovers->restore(key)) return true;
  bool drawn = false;
  // A missing thumbnail fails the open quietly: no exists() probe before it.
  HalFile file = Storage.open(path.c_str(), O_RDONLY);
  if (file) {
    Bitmap bitmap(file);
    if (bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() > 0 && bitmap.getHeight() > 0) {
      drawn = renderer.drawBitmap(bitmap, x, y, width, height);
      // The frame sits on the picture's edge, before the region is kept for the next paint.
      if (drawn && frame) OrbitInkUi::drawCoverFrame(renderer, drawnBitmapRect(bitmap, x, y, width, height));
    }
    file.close();
  }
  if (drawn && gridCovers) gridCovers->store(key, x, y, width, height);
  return drawn;
}

void LibraryActivity::loadGridPageCovers() {
  if (!paged() || gridCoverWidth <= 0 || gridCoverHeight <= 0 || gridPageStart == loadedGridPageStart) return;
  const int pageEnd = std::min(gridPageStart + gridPageSize(), rowCount());
  if (nextGridCoverRow < 0) {
    nextGridCoverRow = gridPageStart;
    gridCoverAdded = false;
  }
  if (nextGridCoverRow < pageEnd && loadGridCover(nextGridCoverRow++)) {
    gridCoverAdded = true;
    gridCoversStale = true;  // a thumbnail may have replaced one already drawn under its path
  }
  if (nextGridCoverRow >= pageEnd) {
    loadedGridPageStart = gridPageStart;
    nextGridCoverRow = -1;
    if (gridCoverAdded) requestUpdate();
  }
}

bool LibraryActivity::loadGridCover(const int row) {
  RecentBook book;
  if (!readBook(row, book)) return false;
  const RecentBook* recent = recentBookForPath(book.path);
  if (!FsHelpers::hasEpubExtension(book.path)) return false;
  if (!recent) {
    if (!r3Layout) return false;
    // Not in the reading history: prepare the cover alone in the book's EPUB cache, so the
    // grid shows real covers for every book. Its index waits for the first opening.
    Epub epub(book.path, ORBITINK_DATA_DIR);
    if (hasValidGridThumb(epub.getThumbBmpPath(gridCoverWidth, gridCoverHeight), gridCoverWidth, gridCoverHeight))
      return false;
    return epub.generateThumbBmpFromSource(gridCoverWidth, gridCoverHeight, &renderer, SETTINGS.getReaderFontId());
  }
  if (recent->coverState == RecentBook::CoverState::Missing) return false;
  const std::string thumbPath = UITheme::getCoverThumbPath(recent->coverBmpPath, gridCoverWidth, gridCoverHeight);
  if (hasValidGridThumb(thumbPath, gridCoverWidth, gridCoverHeight)) return false;
  if (FsHelpers::hasEpubExtension(book.path)) {
    Epub epub(book.path, ORBITINK_DATA_DIR);
    if (!epub.load(true, true, Epub::XLocationLoadMode::Skip)) {
      LOG_ERR("LIB", "Cannot load EPUB cover for %s", book.path.c_str());
      return false;
    }
    if (epub.generateThumbBmp(gridCoverWidth, gridCoverHeight, &renderer, SETTINGS.getReaderFontId())) {
      if (!RECENT_BOOKS.updateBook(book.path, recent->title, recent->author, epub.getThumbBmpPath(),
                                   recent->coverState))
        LOG_ERR("LIB", "Cannot update EPUB cover path for %s", book.path.c_str());
      return true;
    }
    if (!epub.hasCoverImage()) {
      if (!RECENT_BOOKS.updateBook(book.path, recent->title, recent->author, "", RecentBook::CoverState::Missing))
        LOG_ERR("LIB", "Cannot mark missing EPUB cover for %s", book.path.c_str());
    }
    return false;
  }
  return false;
}

void LibraryActivity::render(RenderLock&&) {
  uiReady = false;
  recentBadgeWork.reset();
  if (initialScanPending) {
    drawScanScreen(tr(STR_LIBRARY_SCANNING));
    return;
  }
  for (int pass = 0; pass < 8; ++pass) {
    renderer.clearScreen();
    const auto header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
    if (r3Layout) {
      // buildR3Screen() draws its own status band, heading and navigation.
    } else if (mappedInput.hasTouchHardware())
      TouchHeaderBackButton::draw(
          renderer, uiTarget, header, tr(STR_LIBRARY), false,
          3 * HEADER_CONTROL_SIZE + 2 * HEADER_CONTROL_GAP + TouchHeaderBackButton::controlRightInset() + 10);
    else
      GUI.drawHeader(renderer, header, tr(STR_LIBRARY));
    // Only the finally drawn viewport can schedule checks.
    recentBadgeWork.reset();
    renderUiApp(app, uiTarget);
    topIndex = listNav.top;
    if (!listNav.consumeRebuildNeeded()) break;
  }
  uiReady = true;
  if (actionPopup.processRender(renderer, mappedInput)) return;
  if (r3Layout) {
    if (pendingCacheDeletedFeedback)
      GUI.drawPopup(renderer, tr(STR_BOOK_CACHE_DELETED));
    else
      renderer.displayBuffer();
    recentBadgeIdleSince = millis();
    return;
  }
  const char* confirmLabel = !mappedInput.hasTouchHardware() && rowCount() == 0 ? ""
                             : selection < CONTROL_COUNT                        ? tr(STR_SELECT)
                                                                                : tr(STR_OPEN);
  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(query.empty() ? tr(STR_HOME) : tr(STR_BACK)), confirmLabel,
                            mappedInput.hasTouchHardware() ? tr(STR_DIR_UP) : tr(STR_SORT),
                            mappedInput.hasTouchHardware() ? tr(STR_DIR_DOWN) : tr(STR_MENU));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  char footer[32];
  snprintf(footer, sizeof(footer), tr(STR_LIBRARY_FILES_COUNT), static_cast<unsigned>(rowCount()));
  int bounds[4]{};
  renderer.getOrientedViewableTRBL(&bounds[0], &bounds[1], &bounds[2], &bounds[3]);
  const int buttonHintsHeight =
      mappedInput.hasTouchHardware() ? 0 : UITheme::getInstance().getMetrics().buttonHintsHeight;
  renderer.drawCenteredText(SMALL_FONT_ID,
                            renderer.getScreenHeight() - bounds[2] - buttonHintsHeight -
                                (FOOTER_HEIGHT + renderer.getLineHeight(SMALL_FONT_ID)) / 2,
                            footer);
  // drawPopup() refreshes the panel itself; avoid repeating the same frame.
  if (pendingCacheDeletedFeedback) {
    GUI.drawPopup(renderer, tr(STR_BOOK_CACHE_DELETED));
  } else {
    renderer.displayBuffer();
  }
  recentBadgeIdleSince = millis();
}

void LibraryActivity::showBookActionMenu(const size_t bookIndex, const bool ignoreInitialConfirmRelease) {
  RecentBook book;
  if (!readBook(static_cast<int>(bookIndex), book)) return;
  BookActionFlow::show(*this, renderer, mappedInput, book, ignoreInitialConfirmRelease);
}

void LibraryActivity::onBookActionDone(const std::string&, const BookActionFlow::Outcome outcome) {
  if (outcome == BookActionFlow::Outcome::Deleted) {
    // The card changed, so a cancelled scan must not keep showing this book.
    scanCancelledThisVisit = false;
  } else if (outcome == BookActionFlow::Outcome::CacheDeleted) {
    pendingCacheDeletedFeedback = true;
    cacheDeletedFeedbackShowTime = millis();
  }
  reloadAfterBookAction();
}
