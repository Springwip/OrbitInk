// The R3 catalog root (02 BookOrbit mockup, design reference e08d8d7): the BookOrbit
// theme's touch layout of the root listing. The rows BookOrbitCatalogRows::appendRoot()
// built stay the model; this draws them as a search field, four category cards, the
// recently added books and "All categories", which shows the full root list.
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
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/UiAppHelpers.h"
#include "components/themes/BaseTheme.h"
#include "fontIds.h"
#include "util/ButtonNavigator.h"

namespace {
using OrbitInkTokens::r3;
using OrbitInkTokens::r3Span;
using EntryType = BookOrbitCatalogEntry::Type;

// The "All categories" button sits on the navigation: 94 px above it on the A4 (594),
// 107 on the Metalio (1010), as the two mockups place it.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kAllCategoriesFromNav = 107;
#else
constexpr int kAllCategoriesFromNav = 94;
#endif

Rect searchRect() { return Rect{r3(24), r3(142), r3Span(24, 504), r3Span(142, 76)}; }

Rect cardRect(const int card) {
  const int x = (card % 2) ? 282 : 24;
  const int y = 230 + 88 * (card / 2);
  return Rect{r3(x), r3(y), r3Span(x, 246), r3Span(y, 76)};
}

Rect allCategoriesRect(const GfxRenderer& renderer) {
  const int top = OrbitNavBar::top(renderer) - kAllCategoriesFromNav;
  return Rect{r3(24), top, r3Span(24, 504), r3Span(594, 76)};
}

// Recent book k: the row at y 452 + 90 k (Metalio 560 + 112 k), its download square at x 452.
int recentTop(const int k) { return r3(452) + k * r3Span(452, 90); }
Rect recentRowRect(const int k) { return Rect{r3(24), recentTop(k), r3Span(24, 416), r3Span(452, 76)}; }
Rect recentDownloadRect(const int k) { return Rect{r3(452), recentTop(k), r3Span(452, 76), r3Span(452, 76)}; }
Rect recentCoverRect(const int k) { return Rect{r3(24), recentTop(k), r3Span(24, 54), r3Span(452, 76)}; }

// How many shelf rows fit above "All categories" (one on the A4, three on the Metalio).
int recentRowsThatFit(const GfxRenderer& renderer, const int books) {
  const int limit = allCategoriesRect(renderer).y - r3(12);
  int rows = 0;
  while (rows < books && rows < 3 && recentTop(rows) + r3Span(452, 76) <= limit) rows++;
  return rows;
}

const freeink::Icon& facetIcon(const std::string& sectionId) {
  if (sectionId == "authors") return ORBITINK_ICON(authors);
  if (sectionId == "series") return ORBITINK_ICON(series);
  if (sectionId == "collections") return ORBITINK_ICON(collections);
  if (sectionId == "smart-scopes") return ORBITINK_ICON(smartscopes);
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
    renderer.drawRect(fitted.x, fitted.y, fitted.width, fitted.height, true);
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
  if (!r3Layout || navLevel != NavLevel::Root || rootAllCategories) return false;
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
  // listing page does. At most R3_RECENT_MAX paths, on the stack.
  uint8_t onDevice = 0;
  if (!shelf.empty()) {
    std::string paths[R3_RECENT_MAX];
    BookOrbitCatalogDownload::findOnDevice(shelf, paths);
    for (size_t i = 0; i < shelf.size(); i++)
      if (!paths[i].empty()) onDevice |= static_cast<uint8_t>(1u << i);
  }
  RenderLock lock(*this);  // the render task reads the shelf
  recentShelf = std::move(shelf);
  recentOnDevice = onDevice;
  recentCoverReady = 0;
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
  coverInputSeen = coverInputSeen || mappedInput.hasPendingActivity();
  return coverInputSeen;
}

bool BookOrbitCatalogBrowserActivity::loadNextRecentCover() {
  if (recentCoverRetryAt != 0) {
    if (static_cast<long>(millis() - recentCoverRetryAt) < 0) return false;
    recentCoverRetryAt = 0;
  }
  const int rows = recentRowsThatFit(renderer, static_cast<int>(recentShelf.size()));
  for (int k = 0; k < rows; k++) {
    const uint8_t bit = static_cast<uint8_t>(1u << k);
    if (recentCoverTried & bit) continue;
    const BookOrbitCatalogBook& book = recentShelf[k];
    auto result = BookOrbitHomeStore::CatalogCover::None;
    // A book the server says has no cover costs no request. A listing that did not say
    // (cached by an older release) keeps the frame until the next catalog session.
    const bool online = WiFi.status() == WL_CONNECTED;
    if (book.coverKnown && book.hasCover) {
      const Rect slot = recentCoverRect(k);
      coverInputSeen = false;
      result = BookOrbitHomeStore::ensureCatalogCover(static_cast<int32_t>(book.id), book.coverVersion, slot.width,
                                                      slot.height, online, [this] { return coverFetchInterrupted(); });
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
    RenderLock lock(*this);  // the render task reads the bits
    recentCoverTried |= bit;
    // A failed transfer (no connection, a server error) ends the shelf's covers for this
    // visit: the next would likely wait as long, up to a connection timeout, for nothing.
    if (result == BookOrbitHomeStore::CatalogCover::Failed) recentCoverTried = 0xFF;
    const bool ready = result == BookOrbitHomeStore::CatalogCover::Ready;
    if (ready) recentCoverReady |= bit;
    lock.unlock();
    if (ready) requestUpdate();
    return true;
  }
  return false;
}

int BookOrbitCatalogBrowserActivity::r3Targets(R3Target* out, const int max) const {
  int n = 0;
  const auto add = [&](const Rect& rect, const R3Action action, const int value) {
    if (n < max) out[n++] = R3Target{rect, action, static_cast<int16_t>(value)};
  };
  add(searchRect(), R3Action::Search, 0);
  // The heading's action: download every book of the library that is not on the card.
  if (state != BrowserState::ERROR) add(OrbitInkUi::headingActionRect(renderer), R3Action::DownloadMissing, 0);
  if (state == BrowserState::ERROR) {
    // drawEmptyState() puts its button 190 px under the illustration's top (266).
    const int top = r3(266) + r3(358) - r3(168);
    add(Rect{r3(76), top, renderer.getScreenWidth() - 2 * r3(76), OrbitInkTokens::kAction}, R3Action::Retry, 0);
  } else {
    int card = 0;
    for (int row = window.start(); row < window.end() && card < 4; row++) {
      const auto* entry = window.at(row);
      if (!entry || entry->type != EntryType::FACET_SECTION) continue;
      add(cardRect(card++), R3Action::Category, row);
    }
    const int rows = recentRowsThatFit(renderer, static_cast<int>(recentShelf.size()));
    for (int k = 0; k < rows; k++) {
      add(recentRowRect(k), R3Action::RecentList, k);
      add(recentDownloadRect(k), R3Action::RecentDownload, k);
    }
    add(allCategoriesRect(renderer), R3Action::AllCategories, 0);
  }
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
  using namespace OrbitInkTokens;
  R3Target targets[R3_TARGETS_MAX];
  const int count = r3Targets(targets, R3_TARGETS_MAX);
  const int focusable = count - static_cast<int>(OrbitNavBar::Destination::Count);
  const bool showFocus = !mappedInput.hasTouchHardware() || r3FocusVisible;
  const int focus = std::clamp(r3Focus, 0, std::max(0, focusable - 1));

  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeading(renderer, "BookOrbit", tr(STR_BOOKORBIT_TAGLINE),
                          state == BrowserState::ERROR ? nullptr : &ORBITINK_ICON(download));

  // Search field (catalog-search-bg): the outline, the icon and the hint in UI 12 bold.
  const Rect search = searchRect();
  renderer.drawRoundedRect(search.x, search.y, search.width, search.height, kFrame, kButtonRadius, true);
  drawLucideIcon(renderer, ORBITINK_ICON(search), r3(38), r3(167));
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{r3(72), search.y, r3Span(72, 446), search.height}, r3(186),
                       tr(STR_BOOKORBIT_SEARCH_HINT), OrbitInkUi::Align::Start, EpdFontFamily::BOLD);

  if (state == BrowserState::ERROR && !BOOKORBIT_STORE.hasCredentials()) {
    // No account yet: say so and open the BookOrbit settings, rather than an offline retry.
    OrbitInkUi::drawEmptyState(renderer, r3(266), ORBITINK_LARGE_ICON(catalog), tr(STR_BOOKORBIT_NOT_SET_UP),
                               tr(STR_BOOKORBIT_SETUP_EXPLAIN), tr(STR_BOOKORBIT_SET_UP_ACCOUNT));
  } else if (state == BrowserState::ERROR) {
    // R3 03-catalog-offline: the failure under the search field, with a retry. A bad reply
    // keeps its own explanation, which says what to check.
    const char* explanation =
        BookOrbitCatalogClient::lastFetchBadResponse ? errorMessage.c_str() : tr(STR_BOOKORBIT_OFFLINE_HINT);
    OrbitInkUi::drawEmptyState(renderer, r3(266), ORBITINK_LARGE_ICON(wifi_off), tr(STR_BOOKORBIT_OFFLINE), explanation,
                               tr(STR_RETRY));
  } else {
    for (int i = 0; i < count; i++) {
      const auto& target = targets[i];
      if (target.action != R3Action::Category) continue;
      const auto* entry = window.at(target.value);
      if (!entry) continue;
      // category-card: 246 x 76, 7 px radius; icon at +12/+24, title at +48 (baseline
      // +28), the count under it (+60, a dash when the server gave none), the chevron.
      const Rect& card = target.rect;
      renderer.drawRoundedRect(card.x, card.y, card.width, card.height, kFrame, 7, true);
      drawLucideIcon(renderer, facetIcon(entry->sectionId), card.x + r3(12), card.y + r3(24));
      const std::string title = BookOrbitCatalogRows::titleWithoutBadge(*entry);
      const int textX = card.x + r3(48);
      OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{textX, card.y, card.x + card.width - textX - r3(10), r3(35)},
                           card.y + r3(258) - r3(230), title.c_str(), OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
      const char* countText = BookOrbitCatalogRows::rootCount(*entry);
      OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{textX, card.y + r3(40), r3Span(72, 145), r3(29)},
                           card.y + r3(290) - r3(230), countText ? countText : "-");
      const auto& chevron = ORBITINK_SMALL_ICON(chevron_right);
      drawLucideIcon(renderer, chevron, card.x + r3(212), card.y + r3(43));
    }

    const int rows = recentRowsThatFit(renderer, static_cast<int>(recentShelf.size()));
    if (rows > 0) {
      OrbitInkUi::drawText(renderer, TITLE_FONT_ID, Rect{r3(24), r3(408), r3Span(24, 504), r3Span(408, 40)}, r3(436),
                           tr(STR_HOME_RECENTLY_ADDED));
    }
    for (int k = 0; k < rows; k++) {
      const auto& book = recentShelf[k];
      const int top = recentTop(k);
      const int dy = top - r3(452);
      const Rect cover = recentCoverRect(k);
      if (!(recentCoverReady & (1u << k)) || !drawCover(renderer, book, cover)) drawCoverPlaceholder(renderer, cover);
      const int textWidth = r3Span(91, 343);
      const int titleFont = renderer.filenameFontId(UI_12_FONT_ID);
      OrbitInkUi::drawText(renderer, titleFont, Rect{r3(91), top, textWidth, r3(32)}, r3(479) + dy, book.title.c_str(),
                           OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
      if (!book.author.empty())
        OrbitInkUi::drawText(renderer, renderer.filenameFontId(UI_10_FONT_ID),
                             Rect{r3(91), top + r3(38), textWidth, r3(28)}, r3(510) + dy, book.author.c_str());
      const Rect download = recentDownloadRect(k);
      renderer.drawRoundedRect(download.x, download.y, download.width, download.height, kFrame, kButtonRadius, true);
      // A book already on the card shows a check: its button opens it instead.
      const auto& icon = (recentOnDevice & (1u << k)) ? ORBITINK_ICON(check) : ORBITINK_ICON(download);
      drawLucideIcon(renderer, icon, download.x + (download.width - icon.w) / 2,
                     download.y + (download.height - icon.h) / 2);
    }

    const Rect all = allCategoriesRect(renderer);
    renderer.drawRoundedRect(all.x, all.y, all.width, all.height, kFrame, kButtonRadius, true);
    drawLucideIcon(renderer, ORBITINK_ICON(list), r3(38), all.y + (all.height - kIcon) / 2);
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{r3(72), all.y, r3Span(72, 446), all.height},
                         all.y + r3(638) - r3(594), tr(STR_BOOKORBIT_ALL_CATEGORIES), OrbitInkUi::Align::Start,
                         EpdFontFamily::BOLD);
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
    case R3Action::Category:
      selectorIndex = target.value;
      activateSelected();
      return;
    case R3Action::RecentList:
      openBookListing(BookOrbitCatalogClient::sectionBookQuery("recent"), tr(STR_HOME_RECENTLY_ADDED),
                      /*fromFacet=*/false);
      return;
    case R3Action::RecentDownload: {
      if (target.value < 0 || target.value >= static_cast<int>(recentShelf.size())) return;
      // Copies: the download frees the listing, and the shelf with it on a failure path.
      const int64_t bookId = recentShelf[target.value].id;
      const std::string title = recentShelf[target.value].title;
      // As a Home shelf link does: the download returns to the Recently added listing the
      // shelf shows the start of, on that book, and Back from there to this root.
      {
        RenderLock lock(*this);
        navLevel = NavLevel::Books;
        bookList.query = BookOrbitCatalogClient::sectionBookQuery("recent");
        bookList.defaultReadStatus.clear();
        bookList.title = tr(STR_HOME_RECENTLY_ADDED);
        bookList.page = 1;
        bookList.fromFacet = false;
        bookList.local = false;
        selectorIndex = target.value;
        topIndex = 0;
      }
      downloadBook(bookId, title, "", /*openExisting=*/true);
      return;
    }
    case R3Action::DownloadMissing:
      // As the listing's sort picker does: the All books listing, then its missing books.
      openBookListing(BookOrbitCatalogClient::sectionBookQuery("all-books"), tr(STR_BOOKORBIT_SECTION_ALL_BOOKS),
                      /*fromFacet=*/false);
      if (state == BrowserState::BROWSING && navLevel == NavLevel::Books) downloadMissingBooks();
      return;
    case R3Action::AllCategories:
      rootAllCategories = true;
      requestUpdate();
      return;
    case R3Action::Retry:
      if (!BOOKORBIT_STORE.hasCredentials()) {
        openAccountSetup();
        return;
      }
      showLoadingBeforeFetch();
      loadRoot(/*allowNetwork=*/true);
      return;
    case R3Action::Nav:
      break;
  }
  const auto destination = static_cast<OrbitNavBar::Destination>(target.value);
  if (destination == OrbitNavBar::Destination::Catalog) return;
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
