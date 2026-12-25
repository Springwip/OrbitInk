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
#include "components/OrbitInkType.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#include "network/BookOrbitCatalogClient.h"
#include "network/WifiUtils.h"
#include "util/LocalTime.h"

namespace {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

// From the top: the account band (119 to 203), the book being read, then
// "Recently added" and its book rows down to the two buttons above the navigation.
#if ORBITINK_UI_DENSITY_HIGH
// Native px (interface v10): the two links follow the last row.
constexpr int kBandTop = 164;
constexpr int kStateStep = 41;
constexpr int kDetailStep = 28;
constexpr int kBandPadding = 24;
constexpr int kReadingHeading = 52;  // baseline, from the band's end
constexpr int kReadingTop = 73;
constexpr int kReadingRow = 96;
constexpr int kRecentHeading = 49;  // baseline, from the end of the row above
constexpr int kRecentRows = 70;
constexpr int kLinksGap = 15;
constexpr int kLinkHeight = 64;
constexpr int kSectionPixels = 35;
#else
constexpr int kAccountTop = 119;
constexpr int kAccountEnd = 203;
constexpr int kReadingHeading = 36;  // baseline, from the account's end
constexpr int kReadingTop = 52;
constexpr int kReadingRow = 74;
constexpr int kReadingPercent = 115;  // the percentage's column
constexpr int kRecentHeading = 31;    // baseline, from the end of the row above
constexpr int kRecentRows = 44;
constexpr int kRecentShown = 2;
constexpr int kLinksGap = 8;
constexpr int kLinkHeight = 72;
#endif

// "14:30" today, `yesterdayFormat` the day before, "16/12 14:30" another day, in local time.
void formatMoment(const uint32_t unixTime, const char* todayFormat, const char* yesterdayFormat, char* out,
                  const size_t size) {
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
    snprintf(out, size, yesterdayFormat, clock);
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
  // Without an account the A4 keeps its page to setting one up; Home has the book.
  if (!recent.empty() && (ORBITINK_UI_DENSITY_HIGH || hasAccount)) {
    const RecentBook& book = recent.front();
    currentPath = book.path;
    currentTitle = book.title;
    currentPercent = RecentBookProgress::loadPercent(book);
    const Rect cover = readingCover(0);
    currentCover = BookSheetActivity::smallCover(renderer, book.path, cover.width, cover.height);
  }
}

#if ORBITINK_UI_DENSITY_HIGH
Rect BookOrbitHubActivity::readingCover(const int top) const {
  return Rect{kMargin, top + (kReadingRow - 73) / 2 + 1, 48, 72};
}

int BookOrbitHubActivity::recentTop() const {
  const Rect band = accountBand();
  return band.y + band.height + (currentPath.empty() ? 0 : kReadingTop + kReadingRow);
}

int BookOrbitHubActivity::rowHeight(const int index) const {
  return OrbitInkUi::bookRowHeight(renderer, downloads[index].title.c_str(), downloads[index].author.c_str(), nullptr,
                                   true);
}

int BookOrbitHubActivity::downloadRowsThatFit() const {
  int room = OrbitNavBar::top(renderer) - kLinkHeight - kLinksGap - recentTop() - kRecentRows;
  int rows = 0;
  while (rows < downloadCount && (room -= rowHeight(rows)) >= 0) rows++;
  return rows;
}

int BookOrbitHubActivity::linksTop() const {
  if (recentState == RecentState::NoAccount) return recentTop() + kLinksGap;
  // Without a row, the note's three lines at most.
  constexpr int kNoteHeight = 108;
  const int rows = downloadRowsThatFit();
  int bottom = recentTop() + kRecentRows + (rows > 0 ? 0 : kNoteHeight);
  for (int i = 0; i < rows; i++) bottom += rowHeight(i);
  return bottom + kLinksGap;
}

BookOrbitHubActivity::AccountText BookOrbitHubActivity::accountText() const {
  AccountText text;
  const bool offline = !hasActiveStationWifiConnection();
  text.icon = !hasAccount ? &ORBITINK_ICON(cloud) : offline ? &ORBITINK_ICON(wifi_off) : &ORBITINK_ICON(check);
  text.state = !hasAccount     ? tr(STR_HUB_ACCOUNT_MISSING)
               : offline       ? tr(STR_HUB_OFFLINE)
               : syncedAt != 0 ? tr(STR_HUB_SYNCED)
                               : tr(STR_SETTINGS_ROOT_CONNECTED);
  text.label = hasAccount ? tr(STR_SYNC) : tr(STR_HUB_SET_UP);
  text.labelIcon = hasAccount ? &ORBITINK_SMALL_ICON(sync) : &ORBITINK_SMALL_ICON(controls);
  if (!hasAccount) {
    snprintf(text.detail, sizeof(text.detail), "%s", tr(STR_HUB_SET_UP_HINT));
  } else if (syncedAt == 0) {
    snprintf(text.detail, sizeof(text.detail), "%s", tr(STR_HOME_NOT_SYNCED));
  } else {
    char moment[24];
    formatMoment(syncedAt, tr(STR_HOME_TODAY_AT_FORMAT), tr(STR_HUB_YESTERDAY_FORMAT), moment, sizeof(moment));
    snprintf(text.detail, sizeof(text.detail), offline ? tr(STR_HUB_SYNC_FORMAT) : tr(STR_HOME_LAST_SYNC_FORMAT),
             moment);
  }
  const int font = uiFont(UiFace::Sans700, 24);
  text.buttonWidth = renderer.getTextWidth(font, text.label) + 2 * 14 + 12 + text.labelIcon->w;
  text.textWidth = renderer.getScreenWidth() - 2 * kMargin - 2 * 18 - text.buttonWidth - 14;
  text.stateLines = static_cast<int>(
      renderer.wrappedText(OrbitInkType::sectionTitle(), text.state, text.textWidth - text.icon->w - 13, 2).size());
  text.detailLines =
      static_cast<int>(renderer.wrappedText(OrbitInkType::note(), text.detail, text.textWidth, 3).size());
  return text;
}

Rect BookOrbitHubActivity::accountBand() const {
  const AccountText text = accountText();
  return Rect{kMargin, kBandTop, renderer.getScreenWidth() - 2 * kMargin,
              2 * kBandPadding + 2 + text.stateLines * kStateStep + text.detailLines * kDetailStep};
}

void BookOrbitHubActivity::drawAccount(const bool isFocused) const {
  const AccountText text = accountText();
  const Rect band = accountBand();
  constexpr int kInset = 18;
  OrbitInkUi::fadeSurface(renderer, band, 105, kSurface, 0, 88, kSurfaceRadius);
  const int x = band.x + kInset;
  const int stateX = x + text.icon->w + 13;
  int y = band.y + kBandPadding;
  drawLucideIcon(renderer, *text.icon, x, y + (text.stateLines * kStateStep - text.icon->h) / 2);
  OrbitInkUi::drawWrapped(renderer, OrbitInkType::sectionTitle(),
                          Rect{stateX, y, x + text.textWidth - stateX, text.stateLines * kStateStep}, y + 28,
                          kStateStep, text.state, text.stateLines);
  y += text.stateLines * kStateStep;
  OrbitInkUi::drawWrapped(renderer, OrbitInkType::note(), Rect{x, y, text.textWidth, text.detailLines * kDetailStep},
                          y + 28, kDetailStep, text.detail, text.detailLines);
  const Rect button{band.x + band.width - kInset - text.buttonWidth, band.y + (band.height - 69) / 2 + 2,
                    text.buttonWidth, 69};
  renderer.fillRoundedRect(button.x, button.y, button.width, button.height, kButtonRadius, Color::Black);
  if (isFocused) OrbitInkUi::drawFocus(renderer, button, true);
  OrbitInkUi::drawButtonFace(renderer, button, text.label, text.labelIcon, true, false, uiFont(UiFace::Sans700, 24));
}

void BookOrbitHubActivity::drawReading(const int top) const {
  const int right = renderer.getScreenWidth() - kMargin;
  const int middle = top + (kReadingRow - kRule) / 2;
  const Rect cover = readingCover(top);
  if (!BookSheetActivity::drawCoverFile(renderer, currentCover, cover.x, cover.y, cover.width, cover.height))
    OrbitInkUi::drawMissingCover(renderer, cover);
  const freeink::Icon& play = ORBITINK_SMALL_ICON(play);
  drawLucideIcon(renderer, play, right - play.w, middle - play.h / 2);
  int textRight = right - play.w - 14;
  const std::string percent = RecentBookProgress::formatPercent(currentPercent);
  if (!percent.empty()) {
    const int font = OrbitInkType::meta();
    const int width = renderer.getTextWidth(font, percent.c_str());
    textRight -= width;
    OrbitInkUi::drawText(renderer, font, Rect{textRight, top, width, kReadingRow},
                         OrbitInkUi::middleBaseline(renderer, font, top, kReadingRow - kRule), percent.c_str());
    textRight -= 14;
  }
  const int x = cover.x + cover.width + 14;
  constexpr int kTitleStep = 36;
  constexpr int kProgressGap = 10;
  const int font = renderer.filenameFontId(uiFont(UiFace::Sans650, 30));
  const int lines =
      std::max(1, static_cast<int>(renderer.wrappedText(font, currentTitle.c_str(), textRight - x, 2).size()));
  const int height = lines * kTitleStep + (percent.empty() ? 0 : kProgressGap + kTrack);
  const Rect title{x, middle - height / 2, textRight - x, lines * kTitleStep};
  OrbitInkUi::drawWrapped(renderer, font, title, OrbitInkUi::middleBaseline(renderer, font, title.y, kTitleStep),
                          kTitleStep, currentTitle.c_str(), lines);
  if (!percent.empty()) {
    OrbitInkUi::drawProgress(renderer, Rect{x, title.y + title.height + kProgressGap, textRight - x, kTrack},
                             static_cast<int>(currentPercent * 10.0f + 0.5f));
  }
  OrbitInkUi::drawRule(renderer, kMargin, top + kReadingRow - kRule, right - kMargin);
}
#else
Rect BookOrbitHubActivity::readingCover(const int top) const { return Rect{kMargin, top + 5, 42, 63}; }

int BookOrbitHubActivity::linksTop() const {
  if (recentState == RecentState::NoAccount) return recentTop() + kLinksGap;
  const int rows = std::max(1, downloadRowsThatFit());
  return recentTop() + kRecentRows + rows * kBookRow + kLinksGap;
}

int BookOrbitHubActivity::recentTop() const {
  return kAccountEnd + (currentPath.empty() ? 0 : kReadingTop + kReadingRow);
}

int BookOrbitHubActivity::downloadRowsThatFit() const {
  const int room = OrbitNavBar::top(renderer) - kLinkHeight - kLinksGap - recentTop() - kRecentRows;
  return std::clamp(room / kBookRow, 0, std::min(downloadCount, kRecentShown));
}
#endif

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

#if ORBITINK_UI_DENSITY_HIGH
  const Rect band = accountBand();
  drawAccount(focused(addHit(band, Target::Sync)));
  if (!currentPath.empty()) {
    const int bandEnd = band.y + band.height;
    OrbitInkUi::drawSectionLine(renderer, bandEnd + kReadingHeading, tr(STR_HOME_READING), nullptr, kSectionPixels);
    const Rect row{0, bandEnd + kReadingTop, width, kReadingRow};
    if (focused(addHit(row, Target::Progress)))
      OrbitInkUi::drawFocus(renderer, Rect{kMargin, row.y, lineWidth, kReadingRow - kRule});
    drawReading(row.y);
  }
#else
  // The account: its state in the book-title role with the last sync under it, and the Sync
  // button (or the set-up button while no account is configured).
  {
    const int hit = addHit(Rect{0, kAccountTop, width, kAccountEnd - kAccountTop}, Target::Sync);
    const char* label = hasAccount ? tr(STR_SYNC) : tr(STR_HUB_SET_UP);
    const int buttonWidth = renderer.getTextWidth(SMALL_FONT_ID, label, EpdFontFamily::BOLD) + 2 * 13;
    const Rect button{right - buttonWidth, 122, buttonWidth, 72};
    OrbitInkUi::drawButton(renderer, button, label, true, focused(hit));
    const int textRight = button.x - 12;
    const bool synced = hasAccount && syncedAt != 0;
    const bool offline = hasAccount && !hasActiveStationWifiConnection();
    const freeink::Icon& icon = offline  ? ORBITINK_SMALL_ICON(wifi_off)
                                : synced ? ORBITINK_SMALL_ICON(check)
                                         : ORBITINK_SMALL_ICON(cloud);
    drawLucideIcon(renderer, icon, kMargin, 148 - icon.h / 2);
    const char* state = !hasAccount ? tr(STR_HUB_ACCOUNT_MISSING)
                        : offline   ? tr(STR_HUB_OFFLINE)
                        : synced    ? tr(STR_HUB_SYNCED)
                                    : tr(STR_SETTINGS_ROOT_CONNECTED);
    const int stateX = kMargin + icon.w + 8;
    OrbitInkUi::drawText(renderer, display_charset::fits(state) ? TITLE_FONT_ID : UI_12_FONT_ID,
                         Rect{stateX, 129, textRight - stateX, 34}, 153, state, Align::Start, EpdFontFamily::BOLD);
    char status[80];
    if (!hasAccount) {
      snprintf(status, sizeof(status), "%s", tr(STR_HUB_SET_UP_SHORT));
    } else if (syncedAt == 0) {
      snprintf(status, sizeof(status), "%s", tr(STR_HOME_NOT_SYNCED));
    } else {
      char moment[24];
      formatMoment(syncedAt, tr(STR_HOME_TODAY_AT_FORMAT), tr(STR_HUB_YESTERDAY_FORMAT), moment, sizeof(moment));
      snprintf(status, sizeof(status), tr(STR_HOME_LAST_SYNC_FORMAT), moment);
    }
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, 163, textRight - kMargin, 24}, 181, status);
    OrbitInkUi::drawRule(renderer, kMargin, kAccountEnd - kRule, lineWidth);
  }

  // The book being read: its cover, title and progress; the row resumes it.
  if (!currentPath.empty()) {
    OrbitInkUi::drawSectionLine(renderer, kAccountEnd + kReadingHeading, tr(STR_HOME_READING));
    const int top = kAccountEnd + kReadingTop;
    const int hit = addHit(Rect{0, top, width, kReadingRow}, Target::Progress);
    if (focused(hit)) OrbitInkUi::drawFocus(renderer, Rect{kMargin, top, lineWidth, kReadingRow - kRule});
    const Rect cover = readingCover(top);
    if (!BookSheetActivity::drawCoverFile(renderer, currentCover, cover.x, cover.y, cover.width, cover.height))
      OrbitInkUi::drawMissingCover(renderer, cover);
    const freeink::Icon& play = ORBITINK_SMALL_ICON(play);
    int textRight = right - play.w;
    drawLucideIcon(renderer, play, textRight, top + 25);
    textRight -= 12;
    const std::string percent = RecentBookProgress::formatPercent(currentPercent);
    const bool known = !percent.empty();
    if (known) {
      OrbitInkUi::drawText(renderer, SMALL_FONT_ID,
                           Rect{textRight - kReadingPercent, top, kReadingPercent, kReadingRow}, top + 44,
                           percent.c_str(), Align::End);
      textRight -= kReadingPercent + 12;
    }
    const int textX = cover.x + cover.width + 12;
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{textX, top, textRight - textX, 45}, top + (known ? 41 : 45),
                         currentTitle.c_str(), Align::Start, EpdFontFamily::BOLD);
    if (known) {
      OrbitInkUi::drawProgress(renderer, Rect{textX, top + 50, textRight - textX, 6},
                               static_cast<int>(currentPercent * 10.0f + 0.5f));
    }
    OrbitInkUi::drawRule(renderer, kMargin, top + kReadingRow - kRule, lineWidth);
  }
#endif

  // Recently added: as many books as fit, or a short note saying why there are none (A4
  // physical review: states for every case). Without an account the band above says it all.
  if (recentState != RecentState::NoAccount) {
#if ORBITINK_UI_DENSITY_HIGH
    const int headingBase = recentTop() + kRecentHeading;
    const int listTop = recentTop() + kRecentRows;
    OrbitInkUi::drawSectionLine(renderer, headingBase, tr(STR_HUB_TO_DOWNLOAD), nullptr, kSectionPixels);
    const int noteFont = OrbitInkType::meta();
#else
    const int headingBase = recentTop() + kRecentHeading;
    const int listTop = recentTop() + kRecentRows;
    OrbitInkUi::drawSectionLine(renderer, headingBase, tr(STR_HUB_TO_DOWNLOAD));
    constexpr int noteFont = SMALL_FONT_ID;
#endif
    const int rows = downloadRowsThatFit();
    if (rows > 0) {
      // These rows come from the catalog's card cache, not from the server now: say so,
      // and how old the cached listing is when its time is known.
      char cacheNote[48];
      if (downloadsSavedAt != 0) {
        char moment[24];
        formatMoment(downloadsSavedAt, "%s",
                     ORBITINK_UI_DENSITY_HIGH ? tr(STR_HUB_YESTERDAY) : tr(STR_HUB_YESTERDAY_SHORT_FORMAT), moment,
                     sizeof(moment));
        snprintf(cacheNote, sizeof(cacheNote), tr(STR_HUB_CACHED_FORMAT), moment);
      } else {
        snprintf(cacheNote, sizeof(cacheNote), "%s", tr(STR_HUB_CACHED));
      }
      const Rect noteBox{width / 2, headingBase - 28, right - width / 2, 40};
      OrbitInkUi::drawText(renderer, noteFont, noteBox, headingBase + (ORBITINK_UI_DENSITY_HIGH ? 1 : -1), cacheNote,
                           Align::End);
      OrbitInkUi::toneQuiet(renderer, noteBox);
      int top = listTop;
      for (int k = 0; k < rows; k++) {
        const Download& book = downloads[k];
#if ORBITINK_UI_DENSITY_HIGH
        const int height = rowHeight(k);
#else
        constexpr int height = kBookRow;
#endif
        const int hit = addHit(Rect{0, top, width, height}, Target::Download, k);
        const OrbitInkUi::BookRowRects rects = OrbitInkUi::bookRowRects(renderer, top, height);
        if (focused(hit)) OrbitInkUi::drawFocus(renderer, rects.detail);
        if (!drawCoverBmp(renderer, book.cover, rects.cover)) {
          OrbitInkUi::drawMissingCover(renderer, rects.cover);
        }
        OrbitInkUi::drawBookRow(renderer, top, height, book.title.c_str(), book.author.c_str(), nullptr,
                                &ORBITINK_SMALL_ICON(download), false, true);
#if ORBITINK_UI_DENSITY_HIGH
        // The rule before the action, as tall as the row.
        renderer.fillRect(rects.action.x, top, kRule, height - kRule);
        renderer.toneInk(rects.action.x, top, kRule, height - kRule, kToneRule);
        // Quiet while nothing can be downloaded.
        if (!hasActiveStationWifiConnection())
          OrbitInkUi::toneQuiet(renderer,
                                Rect{rects.action.x + kRule, top, rects.action.width - kRule, height - kRule});
#endif
        top += height;
      }
    } else {
      const StrId note =
          recentState == RecentState::AllOnCard ? StrId::STR_HUB_RECENT_ALL_ON_CARD : StrId::STR_HUB_RECENT_NO_LISTING;
#if ORBITINK_UI_DENSITY_HIGH
      constexpr int kNoteStep = 36;
      const int font = OrbitInkType::meta();
#else
      constexpr int kNoteStep = 26;
      constexpr int font = UI_10_FONT_ID;
#endif
      OrbitInkUi::drawWrapped(renderer, font, Rect{kMargin, listTop, lineWidth, 3 * kNoteStep}, listTop + kNoteStep - 4,
                              kNoteStep, I18N.get(note), 3);
    }
  }

  // Catalog and sync history, under the rows.
  {
    constexpr int kGapBetween = ORBITINK_UI_DENSITY_HIGH ? 15 : 8;
    const int half = (lineWidth - kGapBetween) / 2;
    const Rect catalog{kMargin, linksTop(), half, kLinkHeight};
    const Rect history{right - half, linksTop(), half, kLinkHeight};
    const int catalogHit = addHit(catalog, Target::Catalog);
    const int historyHit = addHit(history, Target::Positions);
#if ORBITINK_UI_DENSITY_HIGH
    const auto link = [&](const Rect& box, const char* label, const bool isFocused) {
      const int font = OrbitInkType::link();
      const freeink::Icon& chevron = ORBITINK_LINK_ICON(chevron_right);
      const int chevronX = box.x + box.width - chevron.w - 7;
      OrbitInkUi::drawText(renderer, font, Rect{box.x, box.y, chevronX - box.x - 10, box.height},
                           OrbitInkUi::middleBaseline(renderer, font, box.y, box.height), label);
      drawLucideIcon(renderer, chevron, chevronX, box.y + (box.height - chevron.h + 1) / 2);
      if (isFocused) OrbitInkUi::drawFocus(renderer, box);
    };
    link(catalog, tr(STR_HUB_CATALOG), focused(catalogHit));
    link(history, tr(STR_HUB_HISTORY), focused(historyHit));
#else
    OrbitInkUi::drawButton(renderer, catalog, tr(STR_HUB_CATALOG), false, focused(catalogHit),
                           &ORBITINK_SMALL_ICON(catalog));
    OrbitInkUi::drawButton(renderer, history, tr(STR_HUB_HISTORY), false, focused(historyHit),
                           &ORBITINK_SMALL_ICON(clock));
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
