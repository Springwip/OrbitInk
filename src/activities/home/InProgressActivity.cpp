#include "InProgressActivity.h"

#include <Arduino.h>
#include <DisplayCharset.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>
#include <ctime>

#include "BookActions.h"
#include "BookOrbitBookStates.h"
#include "BookOrbitCredentialStore.h"
#include "BookOrbitDownloadIndex.h"
#include "BookSheetActivity.h"
#include "MappedInputManager.h"
#include "RecentBookProgress.h"
#include "RecentBooksStore.h"
#include "activities/ActivityManager.h"
#include "activities/browser/bookorbit/BookOrbitCatalogLink.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/UiAppHelpers.h"
#include "components/icons/orbitInkIcons.h"
#include "fontIds.h"
#include "util/LocalTime.h"

namespace {
using OrbitInkTokens::kBookRow;
using OrbitInkTokens::kMargin;
using OrbitInkTokens::r3;
using OrbitInkTokens::r3Span;

// beta4.json `in-progress` (A4 px): the filters (24, 128) and (276, 128), 252 x 58; the
// section line at 194; the first row from 232; the cache line (24, 568) and the offline
// note (24, 599), both 30 high in the small role, above the navigation bar.
constexpr int kFilterTop = 128;
constexpr int kSectionTop = 194;
constexpr int kRowsTop = 232;
constexpr int kFooterHeight = 30;
constexpr int kFooterGap = 1;  // between the cache line and the offline note (568 + 30 + 1)

Rect filterRect(const GfxRenderer& renderer, const bool local) {
  const int half = (renderer.getScreenWidth() - 2 * kMargin) / 2;
  return Rect{kMargin + (local ? half : 0), r3(kFilterTop), half, r3Span(kFilterTop, 58)};
}

// After the last row (568 for four rows ending at 552), the cache line and the offline note,
// 31 apart; the rows a page holds leave room for both above the navigation bar.
constexpr int kFooterAfterRows = 568 - 552;
constexpr int kFooterBlock = 599 + 30 - 568;

int percentPermille(const float progress) { return static_cast<int>(progress * 10.0f + 0.5f); }

void formatPercent(const float progress, char* out, const size_t size) {
  // "42 %" with the no-break space of the shared style (RecentBookProgress::shownPercent).
  snprintf(out, size, "%d\xC2\xA0%%", RecentBookProgress::shownPercent(progress));
}
}  // namespace

void InProgressActivity::onEnter() {
  Activity::onEnter();
  load();
  page = 0;
  focus = -1;
  requestUpdate();
}

void InProgressActivity::load() {
  entries.clear();
  localCount = 0;
  // The card's books, most recent first. A finished book is left out; an unknown state is
  // kept (RFC-0001: not silently classified).
  const auto& recent = RECENT_BOOKS.getBooks();
  entries.reserve(recent.size() + BookOrbitHomeSnapshot::CONTINUE_COUNT);
  for (const RecentBook& book : recent) {
    if (RecentBooksStore::isMissing(book)) continue;
    if (fromReader && book.path == openBook) continue;
    if (BookActions::isBookCompletedForList(book.path)) continue;
    if (FsHelpers::hasEpubExtension(book.path) && BookOrbitBookStates::isAbandoned(book.path)) continue;
    Entry entry;
    entry.path = book.path;
    entry.title = book.title.empty() ? book.path.substr(book.path.find_last_of('/') + 1) : book.title;
    entry.author = book.author;
    entry.progress = FsHelpers::hasEpubExtension(book.path) ? RecentBookProgress::loadCachedEpubPercent(book)
                                                            : RecentBookProgress::loadPercent(book);
    entry.thumb = BookSheetActivity::smallCover(renderer, book.path, r3Span(24, 47), r3Span(406, 66));
    entries.push_back(std::move(entry));
  }
  localCount = static_cast<int>(entries.size());

  // The last sync's books being read elsewhere that are not on the card (the cache: no
  // network here).
  hasAccount = BOOKORBIT_STORE.hasCredentials();
  cacheTime = 0;
  if (!hasAccount) return;
  auto snapshot = makeUniqueNoThrow<BookOrbitHomeSnapshot>();
  if (!snapshot) {
    LOG_ERR("PROG", "Cannot allocate the BookOrbit snapshot (%u bytes)", static_cast<unsigned>(sizeof(*snapshot)));
    return;
  }
  if (!BookOrbitHomeStore::load(*snapshot)) return;
  cacheTime = snapshot->generatedAt;
  const int count = std::min<int>(snapshot->continueCount, BookOrbitHomeSnapshot::CONTINUE_COUNT);
  for (int i = 0; i < count; i++) {
    const BookOrbitHomeBook& book = snapshot->continueReading[i];
    std::string onCard;
    if (BookOrbitDownloadIndex::lookup(book.id, onCard)) continue;  // listed above, or finished
    bool known = false;
    for (int j = 0; j < localCount && !known; j++) known = entries[static_cast<size_t>(j)].title == book.title;
    if (known) continue;
    Entry entry;
    entry.title = book.title;
    entry.author = tr(STR_BOOKORBIT);
    entry.remoteId = book.id;
    if (book.progress != BookOrbitHomeBook::NO_PROGRESS) entry.progress = static_cast<float>(book.progress);
    char cover[64];
    BookOrbitHomeStore::coverPath(book, r3Span(24, 47), r3Span(406, 66), cover, sizeof(cover));
    entry.thumb = cover;
    entries.push_back(std::move(entry));
  }
}

int InProgressActivity::shownCount() const { return localOnly ? localCount : static_cast<int>(entries.size()); }

const InProgressActivity::Entry& InProgressActivity::shown(const int index) const {
  return entries[static_cast<size_t>(index)];
}

int InProgressActivity::listTop() const { return r3(kRowsTop); }

int InProgressActivity::rowsPerPage() const {
  const int room = OrbitNavBar::top(renderer) - r3(kFooterAfterRows) - r3(kFooterBlock) - listTop();
  return std::max(1, room / kBookRow);
}

void InProgressActivity::setFilter(const bool local) {
  if (localOnly == local) return;
  localOnly = local;
  page = 0;
  focus = -1;
  requestUpdate();
}

void InProgressActivity::activate(const int index, const Part part) {
  if (index < 0 || index >= shownCount()) return;
  const Entry& entry = shown(index);
  if (entry.path.empty()) {
    // Only on the server: its catalog page, which downloads it (and reads it).
    BookOrbitCatalogLink link;
    link.bookId = entry.remoteId;
    link.title = entry.title;
    activityManager.goToBookOrbitCatalog(std::move(link));
    return;
  }
  if (part == Part::Action || !BookSheetActivity::supports(entry.path)) {
    activityManager.openBook(entry.path);
    return;
  }
  auto sheet = makeUniqueNoThrow<BookSheetActivity>(renderer, mappedInput, entry.path);
  if (!sheet) {
    LOG_ERR("PROG", "Cannot allocate the book sheet; opening the book");
    activityManager.openBook(entry.path);
    return;
  }
  startActivityForResult(std::move(sheet), [this, path = entry.path](const ActivityResult& result) {
    mappedInput.suppressNextConfirmRelease();
    const auto* menu = std::get_if<MenuResult>(&result.data);
    if (!result.isCancelled && menu && menu->action == BookSheetActivity::kResultBookActions)
      BookActionFlow::show(*this, renderer, mappedInput, BookActionFlow::bookForPath(path));
    requestUpdate();
  });
}

void InProgressActivity::openBookDialog(std::unique_ptr<Activity>&& child, ActivityResultHandler handler) {
  if (!child) {
    LOG_ERR("PROG", "Cannot allocate a book dialog");
    return;
  }
  startActivityForResult(std::move(child), [this, handler = std::move(handler)](const ActivityResult& result) {
    RenderLock lock;
    mappedInput.suppressNextConfirmRelease();
    handler(result);
    requestUpdate();
  });
}

void InProgressActivity::onBookActionDone(const std::string&, const BookActionFlow::Outcome outcome) {
  if (outcome == BookActionFlow::Outcome::CacheDeleted) {
    BookActions::drawToast(renderer, tr(STR_BOOK_CACHE_DELETED));
    delay(1000);
  }
  // A deleted or finished book leaves the list: read it again, on the same page if it exists.
  load();
  const int perPage = std::max(1, rowsPerPage());
  page = std::min(page, std::max(0, (shownCount() - 1) / perPage));
  focus = -1;
}

void InProgressActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  const int perPage = rowsPerPage();
  const int first = page * perPage;
  const int visible = std::max(0, std::min(perPage, shownCount() - first));
  const int pages = std::max(1, (shownCount() + perPage - 1) / perPage);
  const auto turn = [this, pages](const int delta) {
    const int next = std::clamp(page + delta, 0, pages - 1);
    if (next == page) return;
    page = next;
    focus = -1;
    requestUpdate();
  };

  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (focus >= 0) {
      focus = -1;
      requestUpdate();
    }
    if (y >= OrbitNavBar::top(renderer)) {
      for (int i = 0; i < static_cast<int>(OrbitNavBar::Destination::Count); i++) {
        const Rect cell = OrbitNavBar::cell(renderer, i);
        if (x < cell.x || x >= cell.x + cell.width) continue;
        switch (static_cast<OrbitNavBar::Destination>(i)) {
          case OrbitNavBar::Destination::Home:
            // Over the reader, Home closes the book as Exit book does.
            if (fromReader) {
              activityManager.goHome();
            } else {
              finish();
            }
            return;
          case OrbitNavBar::Destination::Library:
            activityManager.goToLibraryTab();
            return;
          case OrbitNavBar::Destination::Catalog:
            activityManager.goToBookOrbitHub();
            return;
          case OrbitNavBar::Destination::Settings:
            activityManager.goToSettings();
            return;
          case OrbitNavBar::Destination::Count:
            return;
        }
      }
      return;
    }
    const Rect back = OrbitInkUi::headingBackRect();
    if (x >= back.x && x < back.x + back.width && y >= back.y && y < back.y + back.height) {
      finish();
      return;
    }
    for (const bool local : {false, true}) {
      const Rect filter = filterRect(renderer, local);
      if (x >= filter.x && x < filter.x + filter.width && y >= filter.y && y < filter.y + filter.height) {
        setFilter(local);
        return;
      }
    }
    for (int row = 0; row < visible; row++) {
      const OrbitInkUi::BookRowRects rects = OrbitInkUi::bookRowRects(renderer, listTop() + row * kBookRow);
      const Rect& action = rects.action;
      if (x >= action.x && x < action.x + action.width && y >= action.y && y < action.y + action.height) {
        activate(first + row, Part::Action);
        return;
      }
      const Rect& detail = rects.detail;
      if (x >= detail.x && x < detail.x + detail.width && y >= detail.y && y < detail.y + detail.height) {
        activate(first + row, Part::Detail);
        return;
      }
    }
    return;
  }
  switch (mappedInput.wasSwipe()) {
    case MappedInputManager::SwipeDir::Up:
      turn(1);
      return;
    case MappedInputManager::SwipeDir::Down:
      turn(-1);
      return;
    case MappedInputManager::SwipeDir::Left:
    case MappedInputManager::SwipeDir::Right:
    case MappedInputManager::SwipeDir::None:
      break;
  }

  // Physical buttons: Up and Down walk each row's detail then its button, and the pages;
  // Left and Right switch the filter; Confirm acts.
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (focus >= 0) activate(first + focus / 2, focus % 2 == 0 ? Part::Detail : Part::Action);
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Left)) {
    setFilter(false);
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Right)) {
    setFilter(true);
    return;
  }
  if (visible == 0) return;
  buttonNavigator.onNextRelease([this, visible, pages, turn] {
    if (focus + 1 >= 2 * visible) {
      if (page + 1 < pages) {
        turn(1);
        focus = 0;
      }
      return;
    }
    focus++;
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([this, turn] {
    if (focus <= 0) {
      if (page > 0) turn(-1);
      return;
    }
    focus--;
    requestUpdate();
  });
}

void InProgressActivity::render(RenderLock&&) {
  renderer.clearScreen();
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeader(renderer, tr(STR_IN_PROGRESS), true);
  OrbitInkUi::drawButton(renderer, filterRect(renderer, false), tr(STR_FILTER_ALL), !localOnly);
  OrbitInkUi::drawButton(renderer, filterRect(renderer, true), tr(STR_FILTER_ON_READER), localOnly);
  OrbitInkUi::drawSectionLine(renderer, r3(kSectionTop), tr(STR_RESUME_A_BOOK));

  const int perPage = rowsPerPage();
  const int first = page * perPage;
  const int visible = std::max(0, std::min(perPage, shownCount() - first));
  if (shownCount() == 0) {
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID,
                         Rect{kMargin, listTop(), renderer.getScreenWidth() - 2 * kMargin, r3Span(404, 30)},
                         listTop() + r3(425) - r3(401), tr(STR_IN_PROGRESS_NONE));
  }
  for (int row = 0; row < visible; row++) {
    const Entry& entry = shown(first + row);
    const int top = listTop() + row * kBookRow;
    const OrbitInkUi::BookRowRects rects = OrbitInkUi::bookRowRects(renderer, top);
    if (!BookSheetActivity::drawCoverFile(renderer, entry.thumb, rects.cover.x, rects.cover.y, rects.cover.width,
                                          rects.cover.height)) {
      OrbitInkUi::drawCoverPlaceholderFrame(renderer, rects.cover);
    }
    char percent[16] = "";
    int permille = -1;
    if (RecentBookProgress::hasPercent(entry.progress)) {
      formatPercent(entry.progress, percent, sizeof(percent));
      permille = percentPermille(entry.progress);
    }
    char author[96];
    if (entry.path.empty()) {
      snprintf(author, sizeof(author), "%s", tr(STR_BOOKORBIT));
    } else {
      snprintf(author, sizeof(author), "%s", entry.author.c_str());
    }
    const bool actionFocused = focus == 2 * row + 1;
    OrbitInkUi::drawBookRow(renderer, top, entry.title.c_str(), author, permille, percent,
                            entry.path.empty() ? &ORBITINK_ICON(download) : &ORBITINK_ICON(play), actionFocused);
    if (focus == 2 * row) OrbitInkUi::drawFocus(renderer, rects.detail);
  }

  // The cache's age and the offline promise (beta4.json `cache` / `offline`).
  const int footer = listTop() + std::max(1, visible) * kBookRow + r3(kFooterAfterRows);
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  const int height = r3Span(568, kFooterHeight);
  int line = footer;
  if (hasAccount && cacheTime != 0) {
    const time_t at = static_cast<time_t>(cacheTime) + LocalTime::offsetSecondsAt(static_cast<time_t>(cacheTime));
    struct tm when = {};
    gmtime_r(&at, &when);
    char clock[8];
    snprintf(clock, sizeof(clock), "%02d:%02d", when.tm_hour, when.tm_min);
    char text[64];
    snprintf(text, sizeof(text), tr(STR_BOOKORBIT_CACHE_FORMAT), clock);
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, line, width, height}, line + r3(589) - r3(568), text);
    line += height + r3(kFooterGap);
  }
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, line, width, height}, line + r3(589) - r3(568),
                       tr(STR_LOCAL_BOOKS_OFFLINE));

  OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Home);
  renderer.displayBuffer();
}
