#include "BookOrbitHubActivity.h"

#include <Bitmap.h>
#include <BookOrbitCredentialStore.h>
#include <DisplayCharset.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <vector>

#include "BookOrbitHomeStore.h"
#include "MappedInputManager.h"
#include "RecentBooksStore.h"
#include "SilentRestart.h"
#include "activities/ActivityManager.h"
#include "activities/browser/bookorbit/BookOrbitCatalogDownload.h"
#include "activities/browser/bookorbit/BookOrbitCatalogLink.h"
#include "activities/browser/bookorbit/BookOrbitCatalogListCache.h"
#include "activities/home/BookSheetActivity.h"
#include "activities/home/RecentBookProgress.h"
#include "activities/settings/BookOrbitSettingsActivity.h"
#include "activities/settings/SyncHistoryActivity.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/UiAppHelpers.h"
#include "components/icons/orbitInkIcons.h"
#include "components/icons/orbitInkSmallIcons.h"
#include "fontIds.h"
#include "network/BookOrbitCatalogClient.h"
#include "util/LocalTime.h"

namespace {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

// From the top: the account band (119 to 203), the book being read, then
// "Recently added" and its book rows down to the two buttons above the navigation.
constexpr int kAccountTop = 119;
constexpr int kAccountBottom = 203;
constexpr int kLinkGap = 8;
constexpr int kLinksBottom = 12;  // under the buttons
#if ORBITINK_UI_DENSITY_HIGH
// Native px from here (interface v10): the two links follow the last row.
constexpr int kAccountEnd = 288;
constexpr int kSectionTop = 14;  // the section line, from the end of the block above
constexpr int kSectionHeight = 68;
constexpr int kLinkHeight = 64;
#else
constexpr int kAccountEnd = r3(kAccountBottom);
constexpr int kSectionTop = 6;
constexpr int kSectionHeight = 42;  // a section line and the gap above it
constexpr int kLinkHeight = 72;
#endif

// "14:30" today, "16/12 14:30" another day, in local time.
void formatMoment(const uint32_t unixTime, const char* todayFormat, char* out, const size_t size) {
  const time_t at = static_cast<time_t>(unixTime) + LocalTime::offsetSecondsAt(static_cast<time_t>(unixTime));
  const time_t now = time(nullptr) + LocalTime::offsetSecondsAt(time(nullptr));
  struct tm when = {};
  gmtime_r(&at, &when);
  char clock[8];
  snprintf(clock, sizeof(clock), "%02d:%02d", when.tm_hour, when.tm_min);
  const time_t daysAgo = now / 86400 - at / 86400;
  if (daysAgo == 0) {
    snprintf(out, size, todayFormat, clock);
  } else if (daysAgo == 1) {
    snprintf(out, size, tr(STR_HUB_YESTERDAY_FORMAT), clock);
  } else {
    snprintf(out, size, "%02d/%02d %02d:%02d", when.tm_mday, when.tm_mon + 1, when.tm_hour, when.tm_min);
  }
}

bool drawCoverBmp(const GfxRenderer& renderer, const std::string& path, const Rect& rect) {
  if (path.empty()) return false;
  FsFile file;
  if (!Storage.openFileForRead("HUB", path, file)) return false;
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
}  // namespace

void BookOrbitHubActivity::onEnter() {
  Activity::onEnter();
  load();
  requestUpdate();
}

void BookOrbitHubActivity::load() {
  hasAccount = BOOKORBIT_STORE.hasCredentials();
  syncedAt = 0;
  if (hasAccount) {
    // Heap, only while it is read: the snapshot carries Home's shelves (~2 KB) and only
    // its time is kept.
    auto snapshot = makeUniqueNoThrow<BookOrbitHomeSnapshot>();
    if (snapshot && BookOrbitHomeStore::load(*snapshot)) syncedAt = snapshot->generatedAt;
  }

  // The newest books on the server that are not on the card: the catalog's cached
  // "Recently added" page, as its own shelf reads it, so this needs no network.
  downloadCount = 0;
  recentState = hasAccount ? RecentState::NoListing : RecentState::NoAccount;
  if (hasAccount) {
    BookOrbitBookPage page;
    if (BookOrbitCatalogListCache::loadBooksPage(BookOrbitCatalogClient::sectionBookQuery("recent"), 1, page) &&
        !page.books.empty()) {
      recentState = RecentState::AllOnCard;  // unless a book below is not on the card
      const size_t count = std::min<size_t>(page.books.size(), 12);
      page.books.resize(count);
      downloadsSavedAt = page.savedAt;
      std::vector<std::string> paths(count);  // once per visit, freed with the page
      BookOrbitCatalogDownload::findOnDevice(page.books, paths.data());
      const Rect cover = OrbitInkUi::bookRowRects(renderer, 0).cover;
      const int coverWidth = cover.width;
      const int coverHeight = cover.height;
      for (size_t i = 0; i < count && downloadCount < MAX_DOWNLOADS; i++) {
        if (!paths[i].empty()) continue;
        recentState = RecentState::Listed;
        const BookOrbitCatalogBook& book = page.books[i];
        Download& entry = downloads[downloadCount++];
        entry.id = book.id;
        entry.title = book.title;
        entry.author = book.author;
        entry.cover.clear();
        if (book.coverKnown && book.hasCover &&
            BookOrbitHomeStore::ensureCatalogCover(static_cast<int32_t>(book.id), book.coverVersion, coverWidth,
                                                   coverHeight, /*fetch=*/false,
                                                   [] { return false; }) == BookOrbitHomeStore::CatalogCover::Ready) {
          BookOrbitHomeBook homeBook;
          homeBook.id = static_cast<int32_t>(book.id);
          homeBook.coverVersion = book.coverVersion;
          char path[64];
          BookOrbitHomeStore::coverPath(homeBook, coverWidth, coverHeight, path, sizeof(path));
          entry.cover = path;
        }
      }
    }
  }

  // The book being read: the most recent one.
  currentPath.clear();
  currentTitle.clear();
  currentCover.clear();
  currentPercent = -1.0f;
  const auto& recent = RECENT_BOOKS.getBooks();
  if (!recent.empty()) {
    const RecentBook& book = recent.front();
    currentPath = book.path;
    currentTitle = book.title;
    currentPercent = RecentBookProgress::loadPercent(book);
    const Rect cover = OrbitInkUi::bookRowRects(renderer, 0).cover;
    currentCover = BookSheetActivity::smallCover(renderer, book.path, cover.width, cover.height);
  }
}

int BookOrbitHubActivity::linksTop() const {
#if ORBITINK_UI_DENSITY_HIGH
  const int rows = downloadRowsThatFit();
  // Without a row, the note's three lines at most.
  return recentTop() + kSectionHeight + (rows > 0 ? rows * kBookRow : r3(3 * 26)) + 15;
#else
  return OrbitNavBar::top(renderer) - kLinksBottom - kLinkHeight;
#endif
}

int BookOrbitHubActivity::recentTop() const {
  return kAccountEnd + (currentPath.empty() ? 0 : kSectionHeight + kBookRow);
}

int BookOrbitHubActivity::downloadRowsThatFit() const {
#if ORBITINK_UI_DENSITY_HIGH
  const int room = OrbitNavBar::top(renderer) - kLinkHeight - 15 - recentTop() - kSectionHeight;
#else
  const int room = linksTop() - kLinkGap - recentTop() - kSectionHeight;
#endif
  return std::clamp(room / kBookRow, 0, downloadCount);
}

void BookOrbitHubActivity::render(RenderLock&&) {
  if (menu.processRender(renderer, mappedInput)) return;
  renderer.clearScreen();
  const int width = renderer.getScreenWidth();
  const int right = width - kMargin;
  const int lineWidth = width - 2 * kMargin;
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeading(renderer, tr(STR_BOOKORBIT), nullptr, &ORBITINK_ICON(more));
  hitCount = 0;
  const auto addHit = [this](const Rect& rect, const Target target, const int arg = 0) {
    if (hitCount >= MAX_HITS) return -1;
    hits[hitCount] = Hit{rect, target, static_cast<uint8_t>(arg)};
    return hitCount++;
  };
  const auto focused = [this](const int index) { return index >= 0 && index == focus; };
  const Rect menuBox = OrbitInkUi::headingActionRect(renderer);
  if (focused(addHit(menuBox, Target::Menu))) OrbitInkUi::drawFocus(renderer, menuBox);

  // The account: its state in the book-title role with the last sync under it, and the Sync
  // button (or the set-up button while no account is configured).
  {
#if ORBITINK_UI_DENSITY_HIGH
    // Inside the mockup's card, whose gray has no monochrome counterpart.
    const auto at = [](const int reference) { return r3(reference) + 34; };
    constexpr int inset = 18;
#else
    const auto at = [](const int reference) { return r3(reference); };
    constexpr int inset = 0;
#endif
    const int hit = addHit(Rect{0, at(kAccountTop), width, kAccountEnd - at(kAccountTop)}, Target::Sync);
    const char* label = hasAccount ? tr(STR_SYNC) : tr(STR_HUB_SET_UP);
#if ORBITINK_UI_DENSITY_HIGH
    const freeink::Icon* buttonIcon = hasAccount ? &icon_oi_refresh_26 : nullptr;
    const int buttonWidth = renderer.getTextWidth(SMALL_FONT_ID, label, EpdFontFamily::BOLD) + 2 * 20 +
                            (buttonIcon ? buttonIcon->w + r3(8) : 0);
    const Rect button{right - inset - buttonWidth, 191, buttonWidth, 69};
#else
    const freeink::Icon* buttonIcon = nullptr;
    const int buttonWidth =
        std::max(r3(136), renderer.getTextWidth(UI_10_FONT_ID, label, EpdFontFamily::BOLD) + 2 * r3(12));
    const Rect button{right - buttonWidth, at(122), buttonWidth, r3Span(122, 72)};
#endif
    OrbitInkUi::drawButton(renderer, button, label, true, focused(hit), buttonIcon, true);
    const int textLeft = kMargin + inset;
    const int textWidth = button.x - r3(12) - textLeft;
    const bool synced = hasAccount && syncedAt != 0;
    const freeink::Icon& icon = synced ? ORBITINK_ICON(check) : ORBITINK_ICON(cloud);
    drawLucideIcon(renderer, icon, textLeft, at(147) - icon.h / 2);
    const char* state = synced       ? tr(STR_HUB_SYNCED)
                        : hasAccount ? tr(STR_SETTINGS_ROOT_CONNECTED)
                                     : tr(STR_HUB_NOT_CONNECTED);
    const int stateX = textLeft + icon.w + r3(8);
    OrbitInkUi::drawText(renderer, display_charset::fits(state) ? TITLE_FONT_ID : UI_12_FONT_ID,
                         Rect{stateX, at(131), textLeft + textWidth - stateX, r3Span(131, 34)}, at(155), state,
                         Align::Start, EpdFontFamily::BOLD);
    char status[80];
    if (!hasAccount) {
      snprintf(status, sizeof(status), "%s", tr(STR_HUB_SET_UP_HINT));
    } else if (syncedAt == 0) {
      snprintf(status, sizeof(status), "%s", tr(STR_HOME_NOT_SYNCED));
    } else {
      char moment[24];
      formatMoment(syncedAt, tr(STR_HOME_TODAY_AT_FORMAT), moment, sizeof(moment));
      snprintf(status, sizeof(status), tr(STR_HOME_LAST_SYNC_FORMAT), moment);
    }
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{textLeft, at(165), textWidth, r3Span(165, 24)}, at(183), status);
#if !ORBITINK_UI_DENSITY_HIGH
    OrbitInkUi::drawRule(renderer, kMargin, at(kAccountBottom) - kRule, lineWidth);
#endif
  }

  // The book being read: its cover, title and progress; the row resumes it.
  if (!currentPath.empty()) {
    OrbitInkUi::drawSectionLine(renderer, kAccountEnd + kSectionTop, tr(STR_HOME_READING));
    const int top = kAccountEnd + kSectionHeight;
    const int hit = addHit(Rect{0, top, width, kBookRow}, Target::Progress);
    if (focused(hit)) OrbitInkUi::drawFocus(renderer, Rect{kMargin, top, lineWidth, kBookRow - kRule});
    const Rect cover = OrbitInkUi::bookRowRects(renderer, top).cover;
    if (!BookSheetActivity::drawCoverFile(renderer, currentCover, cover.x, cover.y, cover.width, cover.height))
      OrbitInkUi::drawCoverPlaceholderFrame(renderer, cover);
    const freeink::Icon& play = ORBITINK_ICON(play);
    int textRight = right - play.w;
    drawLucideIcon(renderer, play, textRight, top + (kBookRow - play.h) / 2);
    textRight -= r3(12);
    const std::string percent = RecentBookProgress::formatPercent(currentPercent);
    const bool known = !percent.empty();
    if (known) {
      const int percentWidth = renderer.getTextWidth(SMALL_FONT_ID, percent.c_str());
      textRight -= percentWidth;
      OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{textRight, top, percentWidth, kBookRow}, top + r3(43),
                           percent.c_str());
      textRight -= r3(16);
    }
    const int textX = cover.x + cover.width + r3(12);
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{textX, top, textRight - textX, r3(40)},
                         top + r3(known ? 38 : 46), currentTitle.c_str(), Align::Start, EpdFontFamily::BOLD);
    if (known) {
      OrbitInkUi::drawProgress(renderer, Rect{textX, top + r3(51), textRight - textX, r3(7)},
                               static_cast<int>(currentPercent * 10.0f + 0.5f));
    }
    OrbitInkUi::drawRule(renderer, kMargin, top + kBookRow - kRule, lineWidth);
  }

  // Recently added: as many books as fit, or a short note saying why there are none (A4
  // physical review: states for every case).
  {
    const int headingTop = recentTop() + kSectionTop;
    OrbitInkUi::drawSectionLine(renderer, headingTop, tr(STR_HUB_TO_DOWNLOAD));
    const int listTop = recentTop() + kSectionHeight;
    const int rows = downloadRowsThatFit();
    if (rows > 0) {
      // These rows come from the catalog's card cache, not from the server now: say so,
      // and how old the cached listing is when its time is known.
      char cacheNote[48];
      if (downloadsSavedAt != 0) {
        char moment[24];
        formatMoment(downloadsSavedAt, "%s", moment, sizeof(moment));
        snprintf(cacheNote, sizeof(cacheNote), tr(STR_HUB_CACHED_FORMAT), moment);
      } else {
        snprintf(cacheNote, sizeof(cacheNote), "%s", tr(STR_HUB_CACHED));
      }
      OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{width / 2, headingTop, right - width / 2, r3(34)},
                           headingTop + r3(23), cacheNote, Align::End);
      for (int k = 0; k < rows; k++) {
        const Download& book = downloads[k];
        const int top = listTop + k * kBookRow;
        const int hit = addHit(Rect{0, top, width, kBookRow}, Target::Download, k);
        const OrbitInkUi::BookRowRects rects = OrbitInkUi::bookRowRects(renderer, top);
        if (focused(hit)) OrbitInkUi::drawFocus(renderer, rects.detail);
        if (!drawCoverBmp(renderer, book.cover, rects.cover)) {
          OrbitInkUi::drawCoverPlaceholderFrame(renderer, rects.cover);
        }
        OrbitInkUi::drawBookRow(renderer, top, book.title.c_str(), book.author.c_str(), nullptr,
                                &ORBITINK_ICON(download));
      }
    } else {
      StrId note = StrId::STR_HUB_RECENT_NO_ACCOUNT;
      if (recentState == RecentState::NoListing) note = StrId::STR_HUB_RECENT_NO_LISTING;
      if (recentState == RecentState::AllOnCard) note = StrId::STR_HUB_RECENT_ALL_ON_CARD;
      OrbitInkUi::drawWrapped(renderer, UI_10_FONT_ID, Rect{kMargin, listTop, lineWidth, r3(3 * 26)}, listTop + r3(22),
                              r3(26), I18N.get(note), 3);
    }
  }

  // Catalog and sync history: above the navigation on the A4, under the rows on the Metalio.
  {
    const int half = (lineWidth - r3(kLinkGap)) / 2;
    const Rect catalog{kMargin, linksTop(), half, kLinkHeight};
    const Rect history{right - half, linksTop(), half, kLinkHeight};
    const int catalogHit = addHit(catalog, Target::Catalog);
    const int historyHit = addHit(history, Target::Positions);
#if ORBITINK_UI_DENSITY_HIGH
    const auto link = [&](const Rect& box, const char* label, const bool isFocused) {
      const freeink::Icon& chevron = ORBITINK_SMALL_ICON(chevron_right);
      const int chevronX = box.x + box.width - chevron.w - r3(5);
      OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{box.x, box.y, chevronX - box.x - r3(6), box.height},
                           box.y + 41, label, Align::Start, EpdFontFamily::BOLD);
      drawLucideIcon(renderer, chevron, chevronX, box.y + (box.height - chevron.h) / 2);
      if (isFocused) OrbitInkUi::drawFocus(renderer, box);
    };
    link(catalog, tr(STR_HUB_CATALOG), focused(catalogHit));
    link(history, tr(STR_HUB_HISTORY), focused(historyHit));
#else
    OrbitInkUi::drawButton(renderer, catalog, tr(STR_HUB_CATALOG), false, focused(catalogHit), &ORBITINK_ICON(catalog));
    OrbitInkUi::drawButton(renderer, history, tr(STR_HUB_HISTORY), false, focused(historyHit), &ORBITINK_ICON(clock));
#endif
  }

  OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Catalog);
  renderer.displayBuffer();
}

void BookOrbitHubActivity::activate(const Target target, const int arg) {
  switch (target) {
    case Target::Sync:
      if (hasAccount) {
        silentRestartToNetwork(NetworkBootTarget::BOOKORBIT_HOME_REFRESH);
      } else {
        activityManager.goToBookOrbitCatalog();  // its first screen sets the account up
      }
      return;
    case Target::Download: {
      if (arg < 0 || arg >= downloadCount) return;
      BookOrbitCatalogLink link;
      link.bookId = downloads[arg].id;
      link.title = downloads[arg].title;
      activityManager.goToBookOrbitCatalog(std::move(link));
      return;
    }
    case Target::Progress:
      if (!currentPath.empty()) activityManager.openBook(currentPath);
      return;
    case Target::Positions: {
      auto history = makeUniqueNoThrow<SyncHistoryActivity>(renderer, mappedInput);
      if (!history) {
        LOG_ERR("HUB", "OOM: sync history");
        return;
      }
      startActivityForResult(std::move(history), [this](const ActivityResult&) { requestUpdate(); });
      return;
    }
    case Target::Catalog:
      activityManager.goToBookOrbitCatalog();
      return;
    case Target::Menu:
      openMenu();
      return;
  }
}

void BookOrbitHubActivity::openMenu() {
  static constexpr StrId rows[] = {StrId::STR_HUB_VIEW,    StrId::STR_HUB_CATALOG, StrId::STR_SYNC_HISTORY,
                                   StrId::STR_HUB_ACCOUNT, StrId::STR_HUB_POLICY,  StrId::STR_HUB_FOLDER};
  menu.show(StrId::STR_HUB_MENU, rows, static_cast<int>(std::size(rows)), -1, [this](const int index) {
    const auto openSettings = [this](const int row) {
      auto settings = makeUniqueNoThrow<BookOrbitSettingsActivity>(renderer, mappedInput, row);
      if (!settings) {
        LOG_ERR("HUB", "OOM: BookOrbit settings");
        return;
      }
      startActivityForResult(std::move(settings), [this](const ActivityResult&) {
        load();  // the account may have changed
        requestUpdate();
      });
    };
    if (index == 1) activate(Target::Catalog, 0);
    if (index == 2) activate(Target::Positions, 0);
    if (index == 3) openSettings(BookOrbitSettingsActivity::kAccountRow);
    if (index == 4) openSettings(BookOrbitSettingsActivity::kSyncPolicyRow);
    if (index == 5) openSettings(BookOrbitSettingsActivity::kDownloadFolderRow);
  });
  menu.setIcons({&ORBITINK_ICON(bookorbit), &ORBITINK_ICON(catalog), &ORBITINK_ICON(clock), &ORBITINK_ICON(cloud),
                 &ORBITINK_ICON(sync), &ORBITINK_ICON(download)});
  menu.hideFocusWhenTouchOpened();
  requestUpdate();
}

void BookOrbitHubActivity::loop() {
  if (menu.handleInput(mappedInput, [this] { requestUpdate(); })) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    onGoHome();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (focus >= 0 && focus < hitCount) activate(hits[focus].target, hits[focus].arg);
    return;
  }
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
            onGoHome();
            return;
          case OrbitNavBar::Destination::Library:
            activityManager.goToLibraryTab();
            return;
          case OrbitNavBar::Destination::Settings:
            activityManager.goToSettings();
            return;
          default:
            return;
        }
      }
      return;
    }
    for (int i = 0; i < hitCount; i++) {
      const Rect& rect = hits[i].rect;
      if (x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height) {
        activate(hits[i].target, hits[i].arg);
        return;
      }
    }
    return;
  }
  if (hitCount == 0) return;
  buttonNavigator.onNextRelease([this] {
    focus = focus < 0 ? 0 : (focus + 1) % hitCount;
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([this] {
    focus = focus <= 0 ? hitCount - 1 : focus - 1;
    requestUpdate();
  });
}
