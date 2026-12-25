// The R3 catalog root (interface v10): the OrbitInk theme's touch layout of the root listing.
// The rows BookOrbitCatalogRows::appendRoot() built stay the model; this draws the recently
// added books, the search and, behind "...", every section of the root. The download page and
// the listings' cover grid follow.
#include <Bitmap.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#ifndef SIMULATOR
#include <InputWake.h>
#endif
#include <Logging.h>
#include <WiFi.h>

#include <algorithm>
#include <cstdio>

#include "BookOrbitCatalogBrowserActivity.h"
#include "BookOrbitCatalogDownload.h"
#include "BookOrbitCatalogListCache.h"
#include "BookOrbitCatalogRows.h"
#include "BookOrbitCredentialStore.h"
#include "BookOrbitHomeStore.h"
#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "activities/home/BookSheetActivity.h"
#include "components/MenuPage.h"
#include "components/OptionPopup.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkType.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/UiAppHelpers.h"
#include "components/themes/BaseTheme.h"
#include "fontIds.h"
#include "util/ButtonNavigator.h"

namespace {
using namespace OrbitInkTokens;
using EntryType = BookOrbitCatalogEntry::Type;

// The section line, the first book row and the rows' step, as the two mockups place them.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kSectionTop = 188, kSectionBase = 217, kRowsTop = 243;
#else
constexpr int kSectionTop = 126, kSectionBase = 149, kRowsTop = 165;
#endif
constexpr int kStateTop = OrbitInkTokens::kEmptyTop;
constexpr int kMaxRootRows = 24;

int contentWidth(const GfxRenderer& renderer) { return renderer.getScreenWidth() - 2 * kMargin; }

Rect recentRowRect(const GfxRenderer& renderer, const int k) {
  return Rect{kMargin, kRowsTop + k * MenuPage::detailRowHeight(), contentWidth(renderer), MenuPage::detailRowHeight()};
}
// The shared book row's cover size, so the BookOrbit tab draws the files fetched here.
int shelfCoverWidth() { return r3Span(24, 47); }
int shelfCoverHeight() { return r3Span(406, 66); }

// How many book rows fit above the navigation (six on the A4, nine on the 4 Plus).
int recentRowsThatFit(const GfxRenderer& renderer, const int books) {
  return std::clamp((OrbitNavBar::top(renderer) - kRowsTop) / MenuPage::detailRowHeight(), 0, books);
}

// The running download, under the heading: its title, the book, the figure and Cancel; the A4 has
// a bar over the figure, the 4 Plus a grey band like its BookOrbit tab.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kBandTop = 164;
constexpr int kBandInset = 18;
constexpr int kBandColumn = 414;  // the book and the figure, from the band's left
constexpr int kBandStateBase = 65, kBandStateStep = 41;
Rect downloadBand(const GfxRenderer& renderer) { return Rect{kMargin, kBandTop, contentWidth(renderer), 252}; }
Rect downloadCancelRect(const GfxRenderer& renderer) {
  const Rect band = downloadBand(renderer);
  return Rect{band.x, band.y + 164, kBandColumn, 72};
}
// A stopped download: a shorter band, with the book over Retry in its right column.
constexpr int kErrorBandHeight = 208;
Rect downloadRetryRect(const GfxRenderer& renderer) {
  constexpr int width = 184;
  const Rect band = downloadBand(renderer);
  return Rect{band.x + band.width - kBandInset - width, band.y + 119, width, 69};
}
#else
constexpr int kDownloadTitleBase = 136, kDownloadBookBase = 174, kDownloadBar = 192, kDownloadFigureBase = 227;
Rect downloadCancelRect(const GfxRenderer& renderer) { return Rect{kMargin, 244, contentWidth(renderer), 59}; }
Rect downloadRetryRect(const GfxRenderer& renderer) {
  return OrbitInkUi::emptyStateButtonRect(renderer, kStateTop, tr(STR_CATALOG_DOWNLOAD_STOPPED),
                                          tr(STR_CATALOG_DOWNLOAD_STOPPED_HINT));
}
#endif

bool contains(const Rect& rect, const int x, const int y) {
  return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

const freeink::Icon& facetIcon(const std::string& sectionId) {
  if (sectionId == "authors") return ORBITINK_ICON(authors);
  if (sectionId == "series") return ORBITINK_ICON(series);
  if (sectionId == "collections") return ORBITINK_ICON(collections);
  if (sectionId == "smart-scopes") return ORBITINK_ICON(smartscopes);
  if (sectionId == "recent" || sectionId == "all-books" || sectionId == "continue-reading") return ORBITINK_ICON(book);
  return ORBITINK_ICON(library);
}

void drawFocus(const GfxRenderer& renderer, const Rect& rect) {
  renderer.drawRoundedRect(rect.x - 3, rect.y - 3, rect.width + 6, rect.height + 6, 2,
                           OrbitInkTokens::kButtonRadius + 3, true);
}

// The book's cover the loop decoded (Home's file for this size), in a 1 px frame; false
// when the file does not open or read.
bool drawCover(const GfxRenderer& renderer, const BookOrbitCatalogBook& shelfBook, const Rect& rect) {
  BookOrbitHomeBook book;
  book.id = static_cast<int32_t>(shelfBook.id);
  book.coverVersion = shelfBook.coverVersion;
  char path[64];
  BookOrbitHomeStore::coverPath(book, rect.width, rect.height, path, sizeof(path));
  HalFile file = Storage.open(path, O_RDONLY);
  if (!file) return false;
  Bitmap bitmap(file);
  bool drawn = false;
  if (bitmap.parseHeaders() == BmpReaderError::Ok) {
    const Rect fitted = fittedBitmapRect(bitmap, rect);
    renderer.drawBitmap(bitmap, fitted.x, fitted.y, fitted.width, fitted.height);
    // The frame sits on the picture's edge; drawCoverPlaceholder() outlines a missing one.
    OrbitInkUi::drawCoverFrame(renderer, drawnBitmapRect(bitmap, fitted.x, fitted.y, fitted.width, fitted.height));
    drawn = true;
  }
  file.close();
  return drawn;
}

// The 1 px outlined placeholder R3 draws for a book without a cover on the card.
void drawCoverPlaceholder(const GfxRenderer& renderer, const Rect& rect) {
  renderer.drawRect(rect.x, rect.y, rect.width, rect.height, true);
  const auto& mark = ORBITINK_ICON(book);
  drawLucideIcon(renderer, mark, rect.x + (rect.width - mark.w) / 2, rect.y + (rect.height - mark.h) / 2);
}
}  // namespace

bool BookOrbitCatalogBrowserActivity::r3RootShown() const {
  if (!r3Layout || navLevel != NavLevel::Root) return false;
  return state == BrowserState::BROWSING || state == BrowserState::ERROR;
}

void BookOrbitCatalogBrowserActivity::loadRecentShelf(const bool allowNetwork) {
  // Only what the list cache holds, or what this root load fetches anyway: R3 fetches
  // other listings on demand, and an empty shelf is hidden.
  BookOrbitBookPage page;
  const BookOrbitBookQuery query = BookOrbitCatalogClient::sectionBookQuery("recent");
  bool loaded = BookOrbitCatalogListCache::loadBooksPage(query, 1, page);
  if (!loaded && allowNetwork && BookOrbitCatalogClient::fetchBooks(query, 1, page)) {
    BookOrbitCatalogListCache::saveBooksPage(query, 1, page);
    loaded = true;
  }
  std::vector<BookOrbitCatalogBook> shelf;
  if (loaded) {
    const size_t count = std::min<size_t>(page.books.size(), R3_RECENT_MAX);
    shelf.reserve(count);
    for (size_t i = 0; i < count; i++) shelf.push_back(std::move(page.books[i]));
  }
  // Which shelf books are already on the card: one pass over the download index, as a
  // listing page does.
  std::vector<std::string> paths(shelf.size());
  if (!shelf.empty()) BookOrbitCatalogDownload::findOnDevice(shelf, paths.data());
  RenderLock lock(*this);  // the render task reads the shelf
  recentShelf = std::move(shelf);
  recentPaths = std::move(paths);
  recentCoverTried = 0;
  recentCoverRetryAt = 0;
  recentCoverRetries = 0;
}

bool BookOrbitCatalogBrowserActivity::coverFetchInterrupted() {
  if (coverInputSeen) return true;
  // Looked at, not taken: the next loop pass reads the press or touch whole, as the
  // reader's idle work does (EpubReaderActivity idleFontInputWakePending).
#ifndef SIMULATOR
  coverInputSeen = InputWake::hasPendingEdge() || InputWake::hasPendingButtons();
#endif
  // The touch state only moves when the loop runs, and neither the A4's GSLX680 nor
  // the 4 Plus's FT6336U raises an edge InputWake sees: ask the controller itself
  // (n° 11), so a tap stops the download instead of waiting for the cover.
  coverInputSeen = coverInputSeen || mappedInput.hasPendingActivity() || mappedInput.touchContactNow();
  return coverInputSeen;
}

bool BookOrbitCatalogBrowserActivity::loadNextRecentCover() {
  if (recentCoverRetryAt != 0) {
    if (static_cast<long>(millis() - recentCoverRetryAt) < 0) return false;
    recentCoverRetryAt = 0;
  }
  const int covers = std::min(R3_SHELF_COVERS, static_cast<int>(recentShelf.size()));
  for (int k = 0; k < covers; k++) {
    const uint8_t bit = static_cast<uint8_t>(1u << k);
    if (recentCoverTried & bit) continue;
    const BookOrbitCatalogBook& book = recentShelf[k];
    auto result = BookOrbitHomeStore::CatalogCover::None;
    // A book the server says has no cover costs no request. A listing that did not say
    // (cached by an older release) keeps the frame until the next catalog session.
    const bool online = WiFi.status() == WL_CONNECTED;
    if (book.coverKnown && book.hasCover && !coverTransfersFailed) {
      coverInputSeen = false;
      result = BookOrbitHomeStore::ensureCatalogCover(static_cast<int32_t>(book.id), book.coverVersion,
                                                      shelfCoverWidth(), shelfCoverHeight(), online,
                                                      [this] { return coverFetchInterrupted(); });
    }
    if (result == BookOrbitHomeStore::CatalogCover::Later && online) {
      // Input stopped it: asked again once the screen has answered. Short of heap: twice
      // more at most, 5 s apart, then the frame stays.
      const bool interrupted = coverInputSeen;
      if (interrupted || recentCoverRetries < 2) {
        if (!interrupted) recentCoverRetries++;
        recentCoverRetryAt = millis() + (interrupted ? 2000 : 5000);
        if (recentCoverRetryAt == 0) recentCoverRetryAt = 1;
        return true;
      }
    }
    recentCoverTried |= bit;
    // A failed transfer (no connection, a server error) ends the shelf's covers for this
    // visit: the next would likely wait as long, up to a connection timeout, for nothing.
    if (result == BookOrbitHomeStore::CatalogCover::Failed) {
      recentCoverTried = 0xFF;
      coverTransfersFailed = true;
    }
    return true;
  }
  return false;
}

const char* BookOrbitCatalogBrowserActivity::errorHeading() const {
  return BOOKORBIT_STORE.hasCredentials() ? tr(STR_BOOKORBIT_OFFLINE) : tr(STR_BOOKORBIT_NOT_SET_UP);
}

const char* BookOrbitCatalogBrowserActivity::errorExplanation() const {
  if (!BOOKORBIT_STORE.hasCredentials()) return tr(STR_BOOKORBIT_SETUP_EXPLAIN);
  // A bad reply keeps its own explanation, which says what to check.
  return BookOrbitCatalogClient::lastFetchBadResponse ? errorMessage.c_str() : tr(STR_BOOKORBIT_OFFLINE_HINT);
}

int BookOrbitCatalogBrowserActivity::r3Targets(R3Target* out, const int max) const {
  int n = 0;
  const auto add = [&](const Rect& rect, const R3Action action, const int value) {
    if (n < max) out[n++] = R3Target{rect, action, static_cast<int16_t>(value)};
  };
  if (state == BrowserState::ERROR) {
    add(OrbitInkUi::headingActionRect(renderer), R3Action::Search, 0);
    add(OrbitInkUi::emptyStateButtonRect(renderer, kStateTop, errorHeading(), errorExplanation()), R3Action::Retry, 0);
  } else {
    add(OrbitInkUi::headingSecondActionRect(renderer), R3Action::Search, 0);
    add(OrbitInkUi::headingActionRect(renderer), R3Action::More, 0);
    const int rows = recentRowsThatFit(renderer, static_cast<int>(recentShelf.size()));
    for (int k = 0; k < rows; k++) add(recentRowRect(renderer, k), R3Action::RecentBook, k);
  }
  add(OrbitInkUi::headingBackRect(), R3Action::Back, 0);
  for (int i = 0; i < static_cast<int>(OrbitNavBar::Destination::Count); i++) {
    add(OrbitNavBar::cell(renderer, i), R3Action::Nav, i);
  }
  return n;
}

int BookOrbitCatalogBrowserActivity::r3FocusableCount() const {
  R3Target targets[R3_TARGETS_MAX];
  const int n = r3Targets(targets, R3_TARGETS_MAX);
  return n - static_cast<int>(OrbitNavBar::Destination::Count);
}

void BookOrbitCatalogBrowserActivity::renderR3Root() {
  // "...": its page covers the root and pushes the frame itself.
  if (listOptions && listOptions->processRender(renderer, mappedInput)) return;
  R3Target targets[R3_TARGETS_MAX];
  const int count = r3Targets(targets, R3_TARGETS_MAX);
  const int focusable = count - static_cast<int>(OrbitNavBar::Destination::Count);
  const bool showFocus = !mappedInput.hasTouchHardware() || r3FocusVisible;
  const int focus = std::clamp(r3Focus, 0, std::max(0, focusable - 1));

  OrbitInkUi::drawStatusBand(renderer);
  if (state == BrowserState::ERROR) {
    OrbitInkUi::drawHeader(renderer, tr(STR_HUB_CATALOG), true, &ORBITINK_ICON(search));
  } else {
    OrbitInkUi::drawHeader(renderer, tr(STR_HUB_CATALOG), true, &ORBITINK_ICON(more), &ORBITINK_ICON(search));
  }

  if (state == BrowserState::ERROR) {
    // No account yet opens the BookOrbit settings, any other failure offers a retry.
    const bool account = BOOKORBIT_STORE.hasCredentials();
    OrbitInkUi::drawEmptyState(renderer, kStateTop,
                               account ? ORBITINK_LARGE_ICON(wifi_off) : ORBITINK_LARGE_ICON(catalog), errorHeading(),
                               errorExplanation(), account ? tr(STR_RETRY) : tr(STR_BOOKORBIT_SET_UP_ACCOUNT));
  } else if (recentShelf.empty()) {
    OrbitInkUi::drawEmptyState(renderer, kStateTop, ORBITINK_LARGE_ICON(catalog), tr(STR_CATALOG_NO_BOOK),
                               tr(STR_CATALOG_NO_BOOK_HINT), nullptr);
  } else {
    const int right = kMargin + contentWidth(renderer);
#if ORBITINK_UI_DENSITY_HIGH
    const int sectionFont = OrbitInkType::dialogTitle();
#else
    constexpr int sectionFont = TITLE_FONT_ID;
#endif
    OrbitInkUi::drawText(renderer, sectionFont, Rect{kMargin, kSectionTop, right - kMargin, kRowsTop - kSectionTop},
                         kSectionBase, tr(STR_HOME_RECENTLY_ADDED), OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
    for (int i = 0; i < count; i++) {
      if (targets[i].action != R3Action::RecentBook) continue;
      const auto& book = recentShelf[targets[i].value];
      MenuPage::Row row;
      row.label = book.title.c_str();
      row.detail = book.author.c_str();
      row.value = recentPaths[targets[i].value].empty() ? tr(STR_CATALOG_TO_DOWNLOAD) : tr(STR_CATALOG_ON_READER);
      row.icon = &ORBITINK_ICON(book);
      row.strongValue = false;
      MenuPage::drawRow(renderer, targets[i].rect, row);
    }
  }

  if (showFocus && focusable > 0) drawFocus(renderer, targets[focus].rect);
  OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Catalog);
  renderer.displayBuffer();
}

void BookOrbitCatalogBrowserActivity::handleR3RootInput(const bool backRequested) {
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    R3Target targets[R3_TARGETS_MAX];
    const int focusable = r3Targets(targets, R3_TARGETS_MAX) - static_cast<int>(OrbitNavBar::Destination::Count);
    if (focusable > 0) activateR3(targets[std::clamp(r3Focus, 0, focusable - 1)]);
    return;
  }
  if (backRequested) {
    if (state == BrowserState::ERROR) {
      handleErrorBack();
    } else {
      navigateBack();
    }
    return;
  }
  int tapX = 0;
  int tapY = 0;
  if (mappedInput.wasScreenTapped(tapX, tapY)) {
    R3Target targets[R3_TARGETS_MAX];
    const int count = r3Targets(targets, R3_TARGETS_MAX);
    for (int i = 0; i < count; i++) {
      const Rect& rect = targets[i].rect;
      if (tapX >= rect.x && tapX < rect.x + rect.width && tapY >= rect.y && tapY < rect.y + rect.height) {
        activateR3(targets[i]);
        return;
      }
    }
    return;
  }
  const int focusable = r3FocusableCount();
  if (focusable <= 0) return;
  buttonNavigator.onNextRelease([&] {
    if (r3FocusVisible) r3Focus = ButtonNavigator::nextIndex(std::clamp(r3Focus, 0, focusable - 1), focusable);
    r3FocusVisible = true;
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([&] {
    if (r3FocusVisible) r3Focus = ButtonNavigator::previousIndex(std::clamp(r3Focus, 0, focusable - 1), focusable);
    r3FocusVisible = true;
    requestUpdate();
  });
}

void BookOrbitCatalogBrowserActivity::activateR3(const R3Target& target) {
  switch (target.action) {
    case R3Action::Search:
      launchSearch();
      return;
    case R3Action::More:
      showRootMenu();
      return;
    case R3Action::RecentBook: {
      if (target.value < 0 || target.value >= static_cast<int>(recentShelf.size())) return;
      // Copies: the detail's fetch and a download may free the shelf.
      const std::string path = recentPaths[target.value];
      if (!path.empty()) {
        auto sheet =
            makeUniqueNoThrow<BookSheetActivity>(renderer, mappedInput, path, BookSheetActivity::Origin::Catalog);
        if (sheet) {
          startChild(std::move(sheet), [this](const ActivityResult&) { requestUpdate(); });
        } else {
          openLocalBook(path);
        }
        return;
      }
      const BookOrbitCatalogBook& book = recentShelf[target.value];
      BookOrbitCatalogEntry entry;
      entry.type = EntryType::BOOK;
      entry.bookId = book.id;
      entry.title = book.title;
      entry.subtitle = book.author;
      entry.coverVersion = book.coverVersion;
      entry.hasCover = book.hasCover;
      entry.coverKnown = book.coverKnown;
      openRemoteDetail(entry, target.value);
      return;
    }
    case R3Action::Retry:
      if (!BOOKORBIT_STORE.hasCredentials()) {
        openAccountSetup();
        return;
      }
      showLoadingBeforeFetch();
      loadRoot(/*allowNetwork=*/true);
      return;
    case R3Action::Back:
      leaveToHub();
      return;
    case R3Action::Nav:
      break;
  }
  leaveToDestination(target.value);
}

void BookOrbitCatalogBrowserActivity::leaveToDestination(const int value) {
  const auto destination = static_cast<OrbitNavBar::Destination>(value);
  if (destination == OrbitNavBar::Destination::Catalog) {
    leaveToHub();
    return;
  }
  if (destination == OrbitNavBar::Destination::Home) {
    leaveCatalog();
    return;
  }
  const bool library = destination == OrbitNavBar::Destination::Library;
  // With Wi-Fi up (or after a network boot) leaving restarts the reader: the restart
  // lands on the destination. Otherwise go there directly.
  if (WiFi.getMode() != WIFI_MODE_NULL || networkBoot) {
    exitLanding = static_cast<uint32_t>(library ? SilentLanding::Library : SilentLanding::Settings);
    onGoHome();
  } else if (library) {
    activityManager.goToLibraryTab();
  } else {
    activityManager.goToSettings();
  }
}

void BookOrbitCatalogBrowserActivity::enterRecentListing(const int row) {
  // As a Home shelf link does: the download returns to the Recently added listing the
  // shelf shows the start of, on that book, and Back from there to this root.
  RenderLock lock(*this);
  navLevel = NavLevel::Books;
  bookList.query = BookOrbitCatalogClient::sectionBookQuery("recent");
  bookList.defaultReadStatus.clear();
  bookList.title = tr(STR_HOME_RECENTLY_ADDED);
  bookList.page = 1;
  bookList.fromFacet = false;
  bookList.local = false;
  selectorIndex = row;
  topIndex = 0;
}

void BookOrbitCatalogBrowserActivity::showRootMenu() {
  auto popup = makeUniqueNoThrow<OptionPopup>();
  if (!popup) {
    LOG_ERR("BookOrbit", "Cannot allocate the catalog's menu");
    return;
  }
  // Every root row but the first (the search, in the heading), in the root's order.
  std::vector<std::string> labels;
  std::vector<std::string> values;
  std::vector<const freeink::Icon*> icons;
  for (int row = window.start() + 1; row < window.end() && static_cast<int>(labels.size()) < kMaxRootRows; row++) {
    const Entry* entry = window.at(row);
    if (!entry) break;
    const char* count = BookOrbitCatalogRows::rootCount(*entry);
    labels.push_back(BookOrbitCatalogRows::titleWithoutBadge(*entry));
    values.emplace_back(count ? count : "");
    icons.push_back(&facetIcon(entry->sectionId));
  }
  labels.emplace_back(tr(STR_BOOKORBIT_DOWNLOAD_MISSING));
  values.emplace_back();
  icons.push_back(&ORBITINK_ICON(download));
  // Only records the pick: opening a section fetches it, which must not run inside the
  // menu's input handling (it holds the render lock).
  popup->show(tr(STR_BOOKORBIT_CATALOG), labels, OptionPopup::startAt(0),
              [this](const int choice) { pendingListChoice = choice; });
  popup->setIcons(std::move(icons));
  popup->setRowValues(std::move(values));
  popup->setDismissOnOutsideTouchDown(true);
  {
    RenderLock lock(*this);  // the render task draws the menu
    rootMenuOpen = true;
    pendingListChoice = -1;
    listOptions = std::move(popup);
  }
  requestUpdate();
}

void BookOrbitCatalogBrowserActivity::applyRootMenuChoice(const int choice) {
  const int row = window.start() + 1 + choice;
  if (row < window.end() && choice < kMaxRootRows) {
    selectorIndex = row;
    activateSelected();
    return;
  }
  // As the listing's sort picker does: the All books listing, then its missing books.
  openBookListing(BookOrbitCatalogClient::sectionBookQuery("all-books"), tr(STR_BOOKORBIT_SECTION_ALL_BOOKS),
                  /*fromFacet=*/false);
  if (state == BrowserState::BROWSING && navLevel == NavLevel::Books) downloadMissingBooks();
}

void BookOrbitCatalogBrowserActivity::renderR3Download() {
  const Rect cancel = downloadCancelRect(renderer);
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeader(renderer, tr(STR_HUB_CATALOG), true);
  char figure[64] = "";
  int permille = 0;
  if (downloadTotal > 0) {
    permille = static_cast<int>(std::min<uint64_t>(uint64_t{downloadProgress} * 1000 / downloadTotal, 1000));
    snprintf(figure, sizeof(figure), tr(STR_MENU_PERCENT_FORMAT), permille / 10);
  }
#if ORBITINK_UI_DENSITY_HIGH
  const Rect band = downloadBand(renderer);
  const freeink::Icon& icon = ORBITINK_ICON(download);
  const int stateX = band.x + kBandInset + icon.w + 13;
  const int columnX = band.x + kBandColumn;
  const int note = OrbitInkType::note();
  const Rect column{columnX, band.y, band.x + band.width - kBandInset - columnX, band.height};
  OrbitInkUi::fadeSurface(renderer, band, 105, kSurface, 0, 88, kButtonRadius);
  drawLucideIcon(renderer, icon, band.x + kBandInset, band.y + 48);
  OrbitInkUi::drawWrapped(renderer, OrbitInkType::sectionTitle(),
                          Rect{stateX, band.y, columnX - 14 - stateX, 2 * kBandStateStep}, band.y + kBandStateBase,
                          kBandStateStep, tr(STR_CATALOG_DOWNLOADING), 2);
  OrbitInkUi::drawWrapped(renderer, renderer.filenameFontId(note), column, band.y + 75, 28, statusMessage.c_str(), 2);
  OrbitInkUi::drawText(renderer, note, column, band.y + 147, figure);
  if (!batchLabel.empty()) OrbitInkUi::drawText(renderer, note, column, band.y + 175, batchLabel.c_str());
  OrbitInkUi::drawArrowLink(
      renderer, OrbitInkType::link(), Rect{band.x + kBandInset, cancel.y, cancel.width - kBandInset, cancel.height},
      OrbitInkUi::middleBaseline(renderer, OrbitInkType::link(), cancel.y, cancel.height), tr(STR_CANCEL));
#else
  const int width = contentWidth(renderer);
  const Rect line{kMargin, kDownloadTitleBase, width, 28};
  OrbitInkUi::drawText(renderer, TITLE_FONT_ID, line, kDownloadTitleBase, tr(STR_CATALOG_DOWNLOADING),
                       OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, renderer.filenameFontId(SMALL_FONT_ID), line, kDownloadBookBase,
                       statusMessage.c_str());
  if (downloadTotal > 0) OrbitInkUi::drawProgress(renderer, Rect{kMargin, kDownloadBar, width, kTrack}, permille);
  // "Book 3 of 12" while Download missing books runs, at the figure's right.
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, line, kDownloadFigureBase, figure);
  if (!batchLabel.empty())
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, line, kDownloadFigureBase, batchLabel.c_str(),
                         OrbitInkUi::Align::End);
  OrbitInkUi::drawButton(renderer, cancel, tr(STR_CANCEL), false);
#endif
  OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Catalog);
  renderer.displayBuffer();
}

bool BookOrbitCatalogBrowserActivity::r3DownloadTapped(const int x, const int y) {
  if (contains(downloadCancelRect(renderer), x, y) || contains(OrbitInkUi::headingBackRect(), x, y)) return true;
  for (int i = 0; i < static_cast<int>(OrbitNavBar::Destination::Count); i++) {
    const auto destination = static_cast<OrbitNavBar::Destination>(i);
    if (destination == OrbitNavBar::Destination::Catalog || !contains(OrbitNavBar::cell(renderer, i), x, y)) continue;
    // Another tab stops the transfer, which resumes from there next time, and opens.
    if (destination == OrbitNavBar::Destination::Library)
      exitLanding = static_cast<uint32_t>(SilentLanding::Library);
    else if (destination == OrbitNavBar::Destination::Settings)
      exitLanding = static_cast<uint32_t>(SilentLanding::Settings);
    goHomeAfterCancel = true;
    return true;
  }
  return false;
}

void BookOrbitCatalogBrowserActivity::renderR3DownloadError() {
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeader(renderer, tr(STR_HUB_CATALOG), true);
#if ORBITINK_UI_DENSITY_HIGH
  Rect band = downloadBand(renderer);
  band.height = kErrorBandHeight;
  const freeink::Icon& icon = ORBITINK_ICON(warning);
  const Rect retry = downloadRetryRect(renderer);
  const int left = band.x + kBandInset;
  const int stateX = left + icon.w + 13;
  const int note = OrbitInkType::note();
  OrbitInkUi::fadeSurface(renderer, band, 105, kSurface, 0, 88, kButtonRadius);
  drawLucideIcon(renderer, icon, left, band.y + 48);
  OrbitInkUi::drawWrapped(renderer, OrbitInkType::sectionTitle(),
                          Rect{stateX, band.y, retry.x - 14 - stateX, 2 * kBandStateStep}, band.y + kBandStateBase,
                          kBandStateStep, tr(STR_CATALOG_DOWNLOAD_STOPPED), 2);
  OrbitInkUi::drawText(renderer, renderer.filenameFontId(note), Rect{retry.x, band.y, retry.width, band.height},
                       band.y + 75, downloadTitle.c_str());
  OrbitInkUi::drawWrapped(renderer, note, Rect{left, band.y, retry.x - 14 - left, band.height}, band.y + 151, 28,
                          tr(STR_CATALOG_DOWNLOAD_STOPPED_HINT), 2);
  renderer.fillRoundedRect(retry.x, retry.y, retry.width, retry.height, kButtonRadius, Color::Black);
  OrbitInkUi::drawButtonFace(renderer, retry, tr(STR_RETRY), &ORBITINK_SMALL_ICON(download), true, false,
                             uiFont(UiFace::Sans700, 24));
#else
  OrbitInkUi::drawEmptyState(renderer, kStateTop, ORBITINK_LARGE_ICON(error), tr(STR_CATALOG_DOWNLOAD_STOPPED),
                             tr(STR_CATALOG_DOWNLOAD_STOPPED_HINT), tr(STR_RETRY));
#endif
  OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Catalog);
  renderer.displayBuffer();
}

bool BookOrbitCatalogBrowserActivity::handleR3DownloadError() {
  bool retry = mappedInput.wasReleased(MappedInputManager::Button::Confirm);
  int x = 0;
  int y = 0;
  if (!retry && mappedInput.wasScreenTapped(x, y)) {
    retry = contains(downloadRetryRect(renderer), x, y);
    for (int i = 0; !retry && i < static_cast<int>(OrbitNavBar::Destination::Count); i++) {
      if (!contains(OrbitNavBar::cell(renderer, i), x, y)) continue;
      retryBookId = 0;
      leaveToDestination(i);
      return true;
    }
  }
  if (!retry) return false;
  // Copies: the download screen clears the retry.
  const int64_t bookId = retryBookId;
  const std::string title = downloadTitle;
  const std::string path = retryPath;
  openAfterDownload = retryOpens;
  detailAfterDownload = retryShowsDetail;
  downloadBook(bookId, title, path);
  openAfterDownload = false;
  detailAfterDownload = false;
  return true;
}

// --- R3 cover grid ------------------------------------------------------------------

namespace {
constexpr int kGridColumns = 3;
constexpr int kGridMaxLines = 3;

// One grid book's places on screen.
struct GridCell {
  Rect cover;
  Rect text;    // title over author, under the cover and as wide
  Rect button;  // download or open, on the cover's bottom right corner
};

struct GridLayout {
  int lines = 1;
  int coverWidth = 1;
  int coverHeight = 1;
  int columnWidth = 1;
  int cellHeight = 1;
  int left = 0;
  int top = 0;
  int gap = 1;
  int textHeight = 1;
  int lineHeight = 1;

  int perPage() const { return kGridColumns * lines; }
  GridCell cell(const int slot) const {
    const int col = slot % kGridColumns;
    const int line = slot / kGridColumns;
    const int x = left + col * (columnWidth + gap);
    const int y = top + line * (cellHeight + gap);
    GridCell c;
    c.cover = Rect{x + (columnWidth - coverWidth) / 2, y, coverWidth, coverHeight};
    const int buttonSize = std::min(r3(48), coverWidth / 2);
    c.button =
        Rect{c.cover.x + coverWidth - buttonSize - r3(6), y + coverHeight - buttonSize - r3(6), buttonSize, buttonSize};
    c.text = Rect{c.cover.x, y + coverHeight + r3(6), coverWidth, textHeight};  // inside the focus outline
    return c;
  }
};

// As many lines of three as fit with covers at least three quarters of their full 2:3
// height (two on the A4), the covers then as tall as the lines allow.
GridLayout gridLayout(const GfxRenderer& renderer, const freeink::ui::Rect& body) {
  GridLayout g;
  g.gap = r3(12);
  g.left = body.x + kMargin;
  g.top = body.y + r3(8);
  const int width = std::max(1, body.width - 2 * kMargin);
  const int height = std::max(1, body.height - r3(8));
  g.columnWidth = std::max(1, (width - (kGridColumns - 1) * g.gap) / kGridColumns);
  g.lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  g.textHeight = 3 * g.lineHeight + r3(4);  // the title on up to two lines, the author
  const int fullCover = g.columnWidth * 3 / 2;
  const int minCell = fullCover * 3 / 4 + r3(6) + g.textHeight;
  g.lines = std::clamp((height + g.gap) / (minCell + g.gap), 1, kGridMaxLines);
  g.cellHeight = (height + g.gap) / g.lines - g.gap;
  g.coverHeight = std::max(1, std::min(fullCover, g.cellHeight - r3(6) - g.textHeight));
  g.coverWidth = std::max(1, std::min(g.columnWidth, g.coverHeight * 2 / 3));
  return g;
}

BookOrbitCatalogBook coverBook(const BookOrbitCatalogEntry& entry) {
  BookOrbitCatalogBook book;
  book.id = entry.bookId;
  book.coverVersion = entry.coverVersion;
  return book;
}
}  // namespace

bool BookOrbitCatalogBrowserActivity::gridShown() const {
  // Server book listings only: the on-device ones have no server covers. The grid has no
  // headings: sectionsShown() is false while it shows.
  return r3Layout && state == BrowserState::BROWSING && navLevel == NavLevel::Books && !bookList.local;
}

void BookOrbitCatalogBrowserActivity::buildGridScreen(UiApp::ScreenType& screen) {
  namespace fui = freeink::ui;
  const GridLayout grid = gridLayout(renderer, screen.body());
  visibleRows = grid.perPage();
  gridCoverWidth = static_cast<int16_t>(grid.coverWidth);
  gridCoverHeight = static_cast<int16_t>(grid.coverHeight);
  // The page holding topIndex; a listing switched from the list view can bring any row.
  const int page = grid.perPage();
  int top = std::max(0, topIndex) / page * page;
  if (top < window.start()) top = window.start();
  const bool showFocus = !mappedInput.hasTouchHardware() || r3FocusVisible;
  const int titleFont = renderer.filenameFontId(UI_10_FONT_ID);

  for (int slot = 0; slot < page; slot++) {
    const int row = top + slot;
    const Entry* entry = window.at(row);
    if (!entry) break;
    const GridCell cell = grid.cell(slot);
    if (entry->coverState != Entry::CoverReady || !drawCover(renderer, coverBook(*entry), cell.cover))
      drawCoverPlaceholder(renderer, cell.cover);
    const int titleLines = OrbitInkUi::drawWrapped(
        renderer, titleFont, Rect{cell.text.x, cell.text.y, cell.text.width, 2 * grid.lineHeight},
        cell.text.y + grid.lineHeight * 3 / 4, grid.lineHeight, entry->title.c_str(), 2, OrbitInkUi::Align::Start,
        EpdFontFamily::BOLD);
    if (!entry->subtitle.empty()) {
      const int authorTop = cell.text.y + std::max(1, titleLines) * grid.lineHeight;
      OrbitInkUi::drawText(renderer, titleFont, Rect{cell.text.x, authorTop, cell.text.width, grid.lineHeight},
                           authorTop + grid.lineHeight * 3 / 4, entry->subtitle.c_str());
    }
    // A book already on the card shows a check: its button opens it instead.
    renderer.fillRoundedRect(cell.button.x, cell.button.y, cell.button.width, cell.button.height,
                             OrbitInkTokens::kButtonRadius, Color::White);
    renderer.drawRoundedRect(cell.button.x, cell.button.y, cell.button.width, cell.button.height,
                             OrbitInkTokens::kFrame, OrbitInkTokens::kButtonRadius, true);
    const auto& icon = entry->onDevice ? ORBITINK_ICON(check) : ORBITINK_ICON(download);
    drawLucideIcon(renderer, icon, cell.button.x + (cell.button.width - icon.w) / 2,
                   cell.button.y + (cell.button.height - icon.h) / 2);
    if (row == selectorIndex && showFocus) {
      const Rect focus{cell.cover.x, cell.cover.y, cell.cover.width, cell.text.y + cell.text.height - cell.cover.y};
      drawFocus(renderer, focus);
    }
    const int16_t value = static_cast<int16_t>(row - window.start());
    // The button acts at once; the rest of the cover and the text open the book's actions.
    // The button's corner is cut out of the cover's areas, so no touch falls in two of
    // them: above the button, left of it, the corner, then the text.
    const auto hitRect = [&screen, value](const int x, const int y, const int w, const int h, const uint16_t action,
                                          const uint16_t input) {
      if (w <= 0 || h <= 0) return;
      screen.frame().hit(
          fui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(w), static_cast<int16_t>(h)},
          action, value, input);
    };
    const uint16_t actions = fui::InputTouch | fui::InputLongPress;
    const int cutTop = cell.button.y - r3(6);
    const int cutLeft = cell.button.x - r3(6);
    const int coverBottom = cell.cover.y + cell.cover.height;
    hitRect(cell.cover.x, cell.cover.y, cell.cover.width, cutTop - cell.cover.y, ACTION_ID_ROW, actions);
    hitRect(cell.cover.x, cutTop, cutLeft - cell.cover.x, coverBottom - cutTop, ACTION_ID_ROW, actions);
    hitRect(cutLeft, cutTop, cell.cover.x + cell.cover.width - cutLeft, coverBottom - cutTop, ACTION_ID_GRID_BUTTON,
            fui::InputTouch);
    hitRect(cell.text.x, cell.text.y, cell.text.width, cell.text.height, ACTION_ID_ROW, actions);
  }
}

void BookOrbitCatalogBrowserActivity::onGridButtonEvent(const freeink::ui::ActionEvent& event, void* user) {
  auto* self = static_cast<BookOrbitCatalogBrowserActivity*>(user);
  const int row = self->window.start() + event.value;
  const Entry* entry = self->window.at(row);
  if (!entry || entry->type != EntryType::BOOK) return;
  self->selectorIndex = row;
  self->app.clearTapFlash();
  LOG_DBG("BookOrbit", "Grid button on book %lld", static_cast<long long>(entry->bookId));
  // The button is the explicit download (or open): the cover opens the book's detail.
  if (!entry->onDevice) {
    self->downloadBook(entry->bookId, entry->title, "", /*openExisting=*/true);
    return;
  }
  self->activateSelected();
}

bool BookOrbitCatalogBrowserActivity::loadNextGridCover() {
  if (gridCoverRetryAt != 0) {
    if (static_cast<long>(millis() - gridCoverRetryAt) < 0) return false;
    gridCoverRetryAt = 0;
  }
  int width = 0;
  int height = 0;
  int page = 0;
  {
    RenderLock lock(*this);
    width = gridCoverWidth;
    height = gridCoverHeight;
    page = std::max(1, visibleRows);
  }
  if (width <= 0 || height <= 0) return false;  // no grid frame drawn yet
  const int top = std::max(window.start(), topIndex / page * page);
  const bool online = WiFi.status() == WL_CONNECTED;
  for (int row = top; row < top + page; row++) {
    const Entry* entry = window.at(row);
    if (!entry) return false;
    if (entry->type != EntryType::BOOK || entry->coverState != Entry::CoverUnknown) continue;
    auto result = BookOrbitHomeStore::CatalogCover::None;
    // A book the server says has no cover costs no request, nor does any once a transfer
    // failed this visit.
    if (entry->coverKnown && entry->hasCover && !coverTransfersFailed) {
      coverInputSeen = false;
      result = BookOrbitHomeStore::ensureCatalogCover(static_cast<int32_t>(entry->bookId), entry->coverVersion, width,
                                                      height, online, [this] { return coverFetchInterrupted(); });
    }
    if (result == BookOrbitHomeStore::CatalogCover::Later && online) {
      // Input stopped it: asked again once the screen has answered. Short of heap: twice
      // more at most, 5 s apart, then the frame stays.
      const bool interrupted = coverInputSeen;
      if (interrupted || gridCoverRetries < 2) {
        if (!interrupted) gridCoverRetries++;
        gridCoverRetryAt = millis() + (interrupted ? 2000 : 5000);
        if (gridCoverRetryAt == 0) gridCoverRetryAt = 1;
        return true;
      }
    }
    RenderLock lock(*this);  // the render task reads the states
    Entry* mutableEntry = window.at(row);
    if (!mutableEntry) return true;
    const bool ready = result == BookOrbitHomeStore::CatalogCover::Ready;
    mutableEntry->coverState = ready ? Entry::CoverReady : Entry::CoverNone;
    // A failed transfer (no connection, a server error) ends the visit's covers: the next
    // would likely wait as long, up to a connection timeout, for nothing.
    if (result == BookOrbitHomeStore::CatalogCover::Failed) {
      coverTransfersFailed = true;
      for (int other = row + 1; other < top + page; other++) {
        Entry* next = window.at(other);
        if (next && next->coverState == Entry::CoverUnknown) next->coverState = Entry::CoverNone;
      }
    }
    lock.unlock();
    if (ready) requestUpdate();
    return true;
  }
  return false;
}
