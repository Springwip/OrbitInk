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
#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "RecentBookProgress.h"
#include "RecentBooksStore.h"
#include "activities/ActivityManager.h"
#include "activities/browser/bookorbit/BookOrbitCatalogLink.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkType.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/UiAppHelpers.h"
#include "components/themes/bookorbit/BookOrbitHomeCovers.h"
#include "fontIds.h"

namespace {
using OrbitInkTokens::kBookRow;
using OrbitInkTokens::kMargin;
using OrbitInkTokens::r3Span;

// The two filter tabs, the rows right under them, then a note of two lines above the
// navigation bar.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kFilterTop = OrbitInkTokens::kTabsTop;
constexpr int kFilterHeight = 56;
constexpr int kNoteHeight = 117, kNoteBase = 54, kNoteStep = 31;
constexpr int kEmptyTop = 268, kEmptyNoteGap = 48;
#else
constexpr int kFilterTop = 113;
constexpr int kFilterHeight = 51;
constexpr int kNoteHeight = 74, kNoteBase = 35, kNoteStep = 20;
constexpr int kEmptyTop = 190, kEmptyNoteGap = 26;
#endif
constexpr int kRowsTop = kFilterTop + kFilterHeight;

OrbitInkUi::Tabs filterTabs(const GfxRenderer& renderer, const bool local) {
  static const char* labels[2];
  labels[0] = tr(STR_FILTER_ALL);
  labels[1] = tr(STR_FILTER_ON_READER);
  return OrbitInkUi::Tabs{Rect{kMargin, kFilterTop, renderer.getScreenWidth() - 2 * kMargin, kFilterHeight}, labels, 2,
                          local ? 1 : 0, ORBITINK_UI_DENSITY_HIGH ? 30 : UI_12_FONT_ID};
}

bool contains(const Rect& rect, const int x, const int y) {
  return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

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
  const FrameHold hold;  // render() reads what is rebuilt here
  entries.clear();
  localCount = 0;
  // The card's books, most recent first. A finished book is left out; an unknown state is
  // kept (RFC-0001: not silently classified).
  const auto& recent = RECENT_BOOKS.getBooks();
  entries.reserve(recent.size() + BookOrbitHomeSnapshot::CONTINUE_COUNT);
  const Rect cover = OrbitInkUi::bookRowRects(renderer, 0).cover;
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
    entry.thumb = BookSheetActivity::smallCover(renderer, book.path, cover.width, cover.height);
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
  // The sync fetched their covers in the size of Home's rows.
  auto plan = makeUniqueNoThrow<BookOrbitHomeStore::CoverPlan>();
  if (!plan) {
    LOG_ERR("PROG", "Cannot allocate the cover sizes (%u bytes)", static_cast<unsigned>(sizeof(*plan)));
    return;
  }
  BookOrbitHomeCovers::forSync(renderer, SETTINGS.shouldTrackReadingStats(), *plan);
  const auto* sizes = plan->sizes.data();
  const auto* fetched = std::find_if(sizes, sizes + plan->count, [](const auto& size) {
    return size.list == BookOrbitHomeStore::CoverPlan::List::Rows;
  });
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
    if (fetched != sizes + plan->count) {
      char path[64];
      BookOrbitHomeStore::coverPath(book, fetched->width, fetched->height, path, sizeof(path));
      entry.thumb = path;
    }
    entries.push_back(std::move(entry));
  }
}

int InProgressActivity::shownCount() const { return localOnly ? localCount : static_cast<int>(entries.size()); }

const InProgressActivity::Entry& InProgressActivity::shown(const int index) const {
  return entries[static_cast<size_t>(index)];
}

int InProgressActivity::listTop() const { return kRowsTop; }

int InProgressActivity::rowTop(const int row) const {
  // The Metalio's rows are 94.5 px apart (interface v10).
  return listTop() + row * kBookRow - (ORBITINK_UI_DENSITY_HIGH ? row / 2 : 0);
}

int InProgressActivity::rowsPerPage() const {
  const int room = OrbitNavBar::top(renderer) - kNoteHeight - listTop();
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
      if (contains(OrbitInkUi::tabRect(renderer, filterTabs(renderer, localOnly), local ? 1 : 0), x, y)) {
        setFilter(local);
        return;
      }
    }
    if (visible == 0 && contains(OrbitInkUi::emptyStateButtonRect(renderer, kEmptyTop, tr(STR_IN_PROGRESS_NONE),
                                                                  tr(STR_IN_PROGRESS_NONE_TEXT)),
                                 x, y)) {
      activityManager.goToLibraryTab();
      return;
    }
    for (int row = 0; row < visible; row++) {
      const OrbitInkUi::BookRowRects rects = OrbitInkUi::bookRowRects(renderer, rowTop(row));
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
    if (visible == 0) {
      activityManager.goToLibraryTab();
      return;
    }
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
  OrbitInkUi::drawTabs(renderer, filterTabs(renderer, localOnly));

  const int perPage = rowsPerPage();
  const int first = page * perPage;
  const int visible = std::max(0, std::min(perPage, shownCount() - first));
  int footer = rowTop(visible);
  if (shownCount() == 0) {
    const Rect button =
        OrbitInkUi::drawEmptyState(renderer, kEmptyTop, ORBITINK_LARGE_ICON(book), tr(STR_IN_PROGRESS_NONE),
                                   tr(STR_IN_PROGRESS_NONE_TEXT), tr(STR_IN_PROGRESS_OPEN_BOOKS));
    footer = button.y + button.height + kEmptyNoteGap;
  }
  for (int row = 0; row < visible; row++) {
    const Entry& entry = shown(first + row);
    const int top = rowTop(row);
    const OrbitInkUi::BookRowRects rects = OrbitInkUi::bookRowRects(renderer, top);
    if (!BookSheetActivity::drawCoverFile(renderer, entry.thumb, rects.cover.x, rects.cover.y, rects.cover.width,
                                          rects.cover.height)) {
      OrbitInkUi::drawMissingCover(renderer, rects.cover);
    }
    char percent[16] = "";
    if (RecentBookProgress::hasPercent(entry.progress)) formatPercent(entry.progress, percent, sizeof(percent));
    char author[96];
    if (entry.path.empty()) {
      snprintf(author, sizeof(author), "%s", tr(STR_BOOKORBIT));
    } else {
      snprintf(author, sizeof(author), "%s", entry.author.c_str());
    }
    const bool actionFocused = focus == 2 * row + 1;
    OrbitInkUi::drawBookRow(renderer, top, kBookRow, entry.title.c_str(), author, percent,
                            entry.path.empty() ? &ORBITINK_SMALL_ICON(download) : &ORBITINK_SMALL_ICON(play),
                            actionFocused);
    if (focus == 2 * row) OrbitInkUi::drawFocus(renderer, rects.detail);
  }

  // Where the remote rows come from; without a cache, the offline promise.
  const Rect note{kMargin, footer, renderer.getScreenWidth() - 2 * kMargin, kNoteHeight};
  OrbitInkUi::drawWrapped(renderer, OrbitInkType::meta(), note, note.y + kNoteBase, kNoteStep,
                          hasAccount && cacheTime != 0 ? tr(STR_IN_PROGRESS_CACHE) : tr(STR_LOCAL_BOOKS_OFFLINE), 2);
  OrbitInkUi::drawRule(renderer, note.x, note.y + note.height - OrbitInkTokens::kRule, note.width);

  OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Home);
  renderer.displayBuffer();
}
