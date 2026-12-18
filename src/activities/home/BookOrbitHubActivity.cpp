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
#include "activities/home/RecentBookProgress.h"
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

// A4 reference px; the Metalio scales them with r3() and gives its extra height to the
// books to download. From the top: the heading's rule at 108, the account band to 196,
// then "To download" (heading 50, rows 84). From the navigation up: "Catalog" and
// "Synced positions" (52 each), then the progress block (112).
constexpr int kHeadingRule = 108;
constexpr int kAccountTop = 116;
constexpr int kAccountBottom = 196;
constexpr int kSectionHeading = 50;
constexpr int kDownloadRow = 84;
constexpr int kLinkRow = 52;
constexpr int kProgressBlock = 112;
// The catalog root's shelf size, so a cover it fetched is drawn here without another file.
constexpr int kCoverWidth = 54;
constexpr int kCoverHeight = 76;

int ruleWidth() { return r3(1) > 1 ? 2 : 1; }

// "14:30" today, "16/12 14:30" another day, in local time.
void formatMoment(const uint32_t unixTime, char* out, const size_t size) {
  const time_t at = static_cast<time_t>(unixTime) + LocalTime::offsetSecondsAt(static_cast<time_t>(unixTime));
  const time_t now = time(nullptr) + LocalTime::offsetSecondsAt(time(nullptr));
  struct tm when = {};
  struct tm today = {};
  gmtime_r(&at, &when);
  gmtime_r(&now, &today);
  if (when.tm_year == today.tm_year && when.tm_yday == today.tm_yday) {
    snprintf(out, size, "%02d:%02d", when.tm_hour, when.tm_min);
  } else {
    snprintf(out, size, "%02d/%02d %02d:%02d", when.tm_mday, when.tm_mon + 1, when.tm_hour, when.tm_min);
  }
}

// The serif section heading ("To download", "Progress") with its baseline 38 under `top`.
void drawSectionHeading(const GfxRenderer& renderer, const int top, const char* text) {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  const int font = display_charset::fits(text) ? SERIF_FONT_ID : UI_12_FONT_ID;
  OrbitInkUi::drawText(renderer, font, Rect{kMargin, top, width, r3(kSectionHeading)}, top + r3(38), text, Align::Start,
                       EpdFontFamily::BOLD);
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
      const int coverWidth = r3(kCoverWidth);
      const int coverHeight = r3(kCoverHeight);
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
  currentPercent = -1.0f;
  const auto& recent = RECENT_BOOKS.getBooks();
  if (!recent.empty()) {
    const RecentBook& book = recent.front();
    currentPath = book.path;
    currentTitle = book.title;
    currentPercent = RecentBookProgress::loadPercent(book);
  }
}

int BookOrbitHubActivity::downloadRowsThatFit() const {
  if (downloadCount == 0) return 0;
  const int bottom = OrbitNavBar::top(renderer) - 2 * r3(kLinkRow) - ruleWidth();
  int top = r3(kAccountBottom) + r3(kSectionHeading);
  if (!currentPath.empty()) top += r3(kProgressBlock) + r3(8);
  const int rows = (bottom - r3(8) - top) / r3(kDownloadRow);
  return std::max(0, std::min(rows, downloadCount));
}

void BookOrbitHubActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const int width = renderer.getScreenWidth();
  const int right = width - kMargin;
  const int lineWidth = width - 2 * kMargin;
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeading(renderer, tr(STR_BOOKORBIT), nullptr);
  OrbitInkUi::drawRule(renderer, kMargin, r3(kHeadingRule), lineWidth);
  hitCount = 0;
  const auto addHit = [this](const int top, const int bottom, const Target target, const int arg = 0) {
    if (hitCount >= MAX_HITS) return -1;
    hits[hitCount] = Hit{static_cast<int16_t>(top), static_cast<int16_t>(bottom), target, static_cast<uint8_t>(arg)};
    return hitCount++;
  };
  const auto focused = [this](const int index) { return index >= 0 && index == focus; };
  // The button focus is the same outline ring as the Library and Settings rows.
  const auto focusRing = [this](const Rect& box) {
    renderer.drawRoundedRect(box.x, box.y, box.width, box.height, 2, kButtonRadius, true);
  };

  // The account: the cloud, "Connected" and the last sync, and the Sync button (or the
  // set-up button while no account is configured).
  {
    const int top = r3(kAccountTop);
    const int bottom = r3(kAccountBottom) - r3(8);
    const int middle = (top + bottom) / 2;
    const int hit = addHit(r3(kHeadingRule), r3(kAccountBottom), Target::Sync);
    const freeink::Icon& cloud = ORBITINK_ICON(cloud);
    drawLucideIcon(renderer, cloud, kMargin, middle - cloud.h / 2);
    const char* label = hasAccount ? tr(STR_SYNC) : tr(STR_HUB_SET_UP);
    const int buttonWidth =
        std::max(r3(120), renderer.getTextWidth(UI_12_FONT_ID, label, EpdFontFamily::BOLD) + r3(28));
    const Rect button{right - buttonWidth, middle - r3(23), buttonWidth, r3(46)};
    OrbitInkUi::drawButton(renderer, button, label, true, focused(hit));
    const int textX = kMargin + cloud.w + r3(16);
    const int textWidth = button.x - r3(12) - textX;
    char status[80];
    if (!hasAccount) {
      snprintf(status, sizeof(status), "%s", tr(STR_HOME_ACCOUNT_NONE));
    } else if (syncedAt == 0) {
      snprintf(status, sizeof(status), "%s", tr(STR_HOME_NOT_SYNCED));
    } else {
      char moment[24];
      formatMoment(syncedAt, moment, sizeof(moment));
      snprintf(status, sizeof(status), tr(STR_HOME_LAST_SYNC_FORMAT), moment);
    }
    if (hasAccount) {
      OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{textX, top, textWidth, r3(34)}, middle - r3(6),
                           tr(STR_SETTINGS_ROOT_CONNECTED), Align::Start, EpdFontFamily::BOLD);
      OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{textX, middle, textWidth, r3(28)}, middle + r3(20), status);
    } else {
      OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{textX, top - r3(8), textWidth, r3(34)}, top + r3(18),
                           tr(STR_HUB_NOT_CONNECTED), Align::Start, EpdFontFamily::BOLD);
      OrbitInkUi::drawWrapped(renderer, SMALL_FONT_ID, Rect{textX, top + r3(24), textWidth, bottom - top}, top + r3(44),
                              r3(22), tr(STR_BOOKORBIT_SETUP_EXPLAIN), 2);
    }
    OrbitInkUi::drawRule(renderer, kMargin, r3(kAccountBottom), lineWidth);
  }

  // The two links sit on the navigation (scripts and hands find Catalog at one place).
  // Above them, from the account down: the current book's progress, then "Recently added",
  // which takes the rest of the page: as many books as fit, or a short note saying why
  // there are none (A4 physical review: no large empty space, states for every case).
  const freeink::Icon& chevron = ORBITINK_SMALL_ICON(chevron_right);
  const int catalogTop = OrbitNavBar::top(renderer) - r3(kLinkRow);
  const int positionsTop = catalogTop - r3(kLinkRow);
  const int linksRule = positionsTop - ruleWidth();

  int sectionTop = r3(kAccountBottom);
  if (!currentPath.empty()) {
    const int top = sectionTop;  // the account's rule is above
    drawSectionHeading(renderer, top + ruleWidth(), tr(STR_HUB_PROGRESS));
    const int blockBottom = top + r3(kProgressBlock);
    const int hit = addHit(top + r3(kSectionHeading), blockBottom, Target::Progress);
    const bool selected = false;
    if (focused(hit))
      focusRing(Rect{kMargin - r3(6), top + r3(kSectionHeading), lineWidth + 2 * r3(6),
                     blockBottom - top - r3(kSectionHeading)});
    const int baseline = top + r3(76);
    char line[160];
    const std::string percent = RecentBookProgress::formatPercent(currentPercent);
    if (percent.empty()) {
      snprintf(line, sizeof(line), "%s", currentTitle.c_str());
    } else {
      snprintf(line, sizeof(line), "%s · %s", currentTitle.c_str(), percent.c_str());
    }
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID,
                         Rect{kMargin, baseline - r3(28), lineWidth - chevron.w - r3(12), r3(36)}, baseline, line,
                         Align::Start, EpdFontFamily::REGULAR, !selected);
    drawLucideIcon(renderer, chevron, right - chevron.w, baseline - r3(8) - chevron.h / 2, !selected);
    if (RecentBookProgress::hasPercent(currentPercent)) {
      OrbitInkUi::drawProgress(renderer, Rect{kMargin, top + r3(92), lineWidth, r3(7)},
                               static_cast<int>(currentPercent * 10.0f + 0.5f));
    }
    sectionTop = blockBottom + r3(8);
    OrbitInkUi::drawRule(renderer, kMargin, sectionTop, lineWidth);
  }

  // Recently added.
  {
    const int headingTop = sectionTop + ruleWidth();
    drawSectionHeading(renderer, headingTop, tr(STR_HUB_TO_DOWNLOAD));
    const int listTop = sectionTop + r3(kSectionHeading);
    const int rows = downloadRowsThatFit();
    if (rows > 0) {
      // These rows come from the catalog's card cache, not from the server now: say so,
      // and how old the cached listing is when its time is known.
      char cacheNote[48];
      if (downloadsSavedAt != 0) {
        char moment[24];
        formatMoment(downloadsSavedAt, moment, sizeof(moment));
        snprintf(cacheNote, sizeof(cacheNote), tr(STR_HUB_CACHED_FORMAT), moment);
      } else {
        snprintf(cacheNote, sizeof(cacheNote), "%s", tr(STR_HUB_CACHED));
      }
      OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, headingTop, lineWidth, r3(kSectionHeading)},
                           headingTop + r3(36), cacheNote, Align::End);
      const freeink::Icon& download = ORBITINK_ICON(download);
      for (int k = 0; k < rows; k++) {
        const Download& book = downloads[k];
        const int top = listTop + k * r3(kDownloadRow);
        const int bottom = top + r3(kDownloadRow);
        const int hit = addHit(top, bottom, Target::Download, k);
        const bool selected = false;  // focus is an outline ring, drawn over the row
        if (focused(hit)) focusRing(Rect{kMargin - r3(6), top, lineWidth + 2 * r3(6), bottom - top});
        const int middle = (top + bottom) / 2;
        const Rect cover{kMargin, middle - r3(kCoverHeight) / 2, r3(kCoverWidth), r3(kCoverHeight)};
        if (!drawCoverBmp(renderer, book.cover, cover)) {
          renderer.drawRect(cover.x, cover.y, cover.width, cover.height, !selected);
        }
        const int textX = cover.x + cover.width + r3(18);
        const int textWidth = right - download.w - r3(16) - textX;
        OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{textX, top, textWidth, r3(40)}, middle - r3(4),
                             book.title.c_str(), Align::Start, EpdFontFamily::BOLD, !selected);
        if (!book.author.empty())
          OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{textX, middle, textWidth, r3(28)}, middle + r3(22),
                               book.author.c_str(), Align::Start, EpdFontFamily::REGULAR, !selected);
        drawLucideIcon(renderer, download, right - download.w, middle - download.h / 2, !selected);
      }
    } else {
      // Why the list is empty, centred in the room left above the links.
      StrId note = StrId::STR_HUB_RECENT_NO_ACCOUNT;
      if (recentState == RecentState::NoListing) note = StrId::STR_HUB_RECENT_NO_LISTING;
      if (recentState == RecentState::AllOnCard) note = StrId::STR_HUB_RECENT_ALL_ON_CARD;
      const freeink::Icon& icon = recentState == RecentState::AllOnCard ? ORBITINK_ICON(success) : ORBITINK_ICON(cloud);
      const int line = r3(26);
      const int textHeight = 3 * line;
      const int block = icon.h + r3(14) + textHeight;
      const int room = linksRule - listTop;
      if (room >= block) {
        const int top = listTop + (room - block) / 2;
        drawLucideIcon(renderer, icon, (renderer.getScreenWidth() - icon.w) / 2, top);
        const int textTop = top + icon.h + r3(14);
        OrbitInkUi::drawWrapped(renderer, UI_10_FONT_ID,
                                Rect{kMargin + r3(24), textTop, lineWidth - 2 * r3(24), textHeight}, textTop + r3(20),
                                line, I18N.get(note), 3, Align::Center);
      } else if (room >= line + r3(8)) {
        OrbitInkUi::drawWrapped(renderer, UI_10_FONT_ID, Rect{kMargin, listTop, lineWidth, room}, listTop + r3(20),
                                line, I18N.get(note), std::max(1, room / line), Align::Start);
      }
    }
  }
  OrbitInkUi::drawRule(renderer, kMargin, linksRule, lineWidth);

  const auto drawLink = [&](const int top, const freeink::Icon& icon, const char* label, const Target target,
                            const bool ruleBelow) {
    const int hit = addHit(top, top + r3(kLinkRow), target);
    const bool selected = false;
    if (focused(hit)) focusRing(Rect{kMargin - r3(6), top + 2, lineWidth + 2 * r3(6), r3(kLinkRow) - 4});
    const int middle = top + r3(kLinkRow) / 2;
    drawLucideIcon(renderer, icon, kMargin + r3(4), middle - icon.h / 2, !selected);
    const int textX = kMargin + r3(4) + icon.w + r3(18);
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{textX, top, right - chevron.w - r3(12) - textX, r3(kLinkRow)},
                         middle + renderer.getFontAscenderSize(UI_12_FONT_ID) * 2 / 5, label, Align::Start,
                         EpdFontFamily::REGULAR, !selected);
    drawLucideIcon(renderer, chevron, right - chevron.w, middle - chevron.h / 2, !selected);
    if (ruleBelow && !selected) renderer.fillRect(kMargin, top + r3(kLinkRow) - 1, lineWidth, 1);
  };
  drawLink(positionsTop, ORBITINK_ICON(sync), tr(STR_HUB_SYNC_HISTORY), Target::Positions, true);
  drawLink(catalogTop, ORBITINK_ICON(catalog), tr(STR_HUB_CATALOG), Target::Catalog, false);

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
      if (!currentPath.empty()) activityManager.goToReader(currentPath);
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
  }
}

void BookOrbitHubActivity::loop() {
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
      if (y >= hits[i].top && y < hits[i].bottom) {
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
