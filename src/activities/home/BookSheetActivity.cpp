#include "BookSheetActivity.h"

#include <Bitmap.h>
#include <DisplayCharset.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <StoragePaths.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "BookOrbitBookStates.h"
#include "BookOrbitDownloadIndex.h"
#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "RecentBooksStore.h"
#include "SynopsisCache.h"
#include "activities/ActivityManager.h"
#include "activities/ActivityResult.h"
#include "activities/home/BookActions.h"
#include "activities/home/RecentBookProgress.h"
#include "activities/reader/BookReadingStats.h"
#include "activities/reader/bookorbit/BookOrbitSyncMarkerFile.h"
#include "components/OrbitInkFormat.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/UiAppHelpers.h"
#include "components/icons/orbitInkIcons.h"
#include "components/icons/orbitInkSmallIcons.h"
#include "fontIds.h"
#include "util/BookContentId.h"
#include "util/LocalTime.h"
#include "util/NextBookFinder.h"
#include "util/SynopsisText.h"

namespace {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

// beta4.json `book-local` / `synopsis-full`, A4 reference px (the Metalio's own geometry is
// the same layout through r3()). The card: cover [24,128,146,216], the text column from 186,
// 342 wide, the primary button [24,360,504,64], the sync line [24,432,504,28] centred on
// baseline 451; the flow continues at 432 (468 under the sync line) with the synopsis block: rule, section 10 below, 4
// body lines from baseline +69 every 27 px, the "Read full synopsis" link at +155 when the text is cut.
constexpr int kCoverX = 24;
constexpr int kCoverY = 128;
constexpr int kCoverW = 146;
constexpr int kCoverH = 216;
constexpr int kColumnX = 186;
constexpr int kColumnW = 342;
constexpr int kCardBottom = 432;
constexpr int kSyncLineBottom = 468;
constexpr int kSummaryLines = 4;
constexpr int kSummaryStep = 27;
constexpr int kSummaryCutHeight = 191;
constexpr int kStatsHeight = 80;
constexpr int kNextHeight = 8 + 34 + 80;  // gap, section line, book row
constexpr int kFullFirstBaseline = 203;
constexpr int kFullStep = 29;
constexpr int kFullLines = 16;

Rect refRect(const int x, const int y, const int w, const int h) {
  return Rect{r3(x), r3(y), r3Span(x, w), r3Span(y, h)};
}

bool inside(const int x, const int y, const Rect& r) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}

const StrId kMonths[] = {StrId::STR_MONTH_JAN_SHORT, StrId::STR_MONTH_FEB_SHORT, StrId::STR_MONTH_MAR_SHORT,
                         StrId::STR_MONTH_APR_SHORT, StrId::STR_MONTH_MAY_SHORT, StrId::STR_MONTH_JUN_SHORT,
                         StrId::STR_MONTH_JUL_SHORT, StrId::STR_MONTH_AUG_SHORT, StrId::STR_MONTH_SEP_SHORT,
                         StrId::STR_MONTH_OCT_SHORT, StrId::STR_MONTH_NOV_SHORT, StrId::STR_MONTH_DEC_SHORT};
}  // namespace

bool BookSheetActivity::supports(const std::string& path) { return FsHelpers::hasEpubExtension(path); }

BookSheetActivity::BookSheetActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, RemoteBook book)
    : Activity("BookSheet", renderer, mappedInput), origin(Origin::Catalog), remote(true) {
  title = std::move(book.title);
  author = std::move(book.author);
  summary = std::move(book.summary);
  thumbPath = std::move(book.coverPath);
  percent = book.percent;
  if (!book.series.empty()) {
    // Calibre-style "2.0": the volume as the Library shows it.
    std::string volume = std::move(book.seriesIndex);
    const auto dot = volume.find('.');
    if (dot != std::string::npos && volume.find_first_not_of('0', dot + 1) == std::string::npos) volume.resize(dot);
    if (!volume.empty() && volume.size() < 12) {
      char line[192];
      snprintf(line, sizeof(line), tr(STR_SHEET_SERIES_VOLUME_FORMAT), book.series.c_str(), volume.c_str());
      seriesLine = line;
    } else {
      seriesLine = std::move(book.series);
    }
  }
}

void BookSheetActivity::coverSize(int& width, int& height) {
  const Rect cover = refRect(kCoverX, kCoverY, kCoverW, kCoverH);
  width = cover.width;
  height = cover.height;
}

// Where the flow starts after the card: below the primary button (432), and for a BookOrbit
// book below "Download without opening" too (496).
int BookSheetActivity::cardBottom() const {
  return r3(remote ? 496 : syncLine.empty() ? kCardBottom : kSyncLineBottom);
}

std::string BookSheetActivity::smallCover(const GfxRenderer& renderer, const std::string& bookPath, const int width,
                                          const int height) {
  if (!FsHelpers::hasEpubExtension(bookPath)) return {};
  // Prepared only for a book the reader or the Library grid has already indexed (its cache
  // is there, so no EPUB is parsed for a small picture).
  Epub book(bookPath, ORBITINK_DATA_DIR);
  std::string thumb = book.getThumbBmpPath(width, height);
  if (!Storage.exists(thumb.c_str()) && !Storage.exists(Epub::thumbFailurePath(thumb).c_str()) &&
      Epub::hasCache(bookPath, ORBITINK_DATA_DIR) && book.load(false, true, Epub::XLocationLoadMode::Skip)) {
    if (!book.generateThumbBmp(width, height, &renderer, SETTINGS.getReaderFontId()))
      LOG_INF("SHEET", "No small cover for %s", bookPath.c_str());
  }
  return thumb;
}

bool BookSheetActivity::drawCoverFile(const GfxRenderer& renderer, const std::string& thumb, const int x, const int y,
                                      const int width, const int height) {
  if (thumb.empty()) return false;
  // A missing thumbnail fails the open quietly: no exists() probe before it.
  HalFile file = Storage.open(thumb.c_str(), O_RDONLY);
  if (!file) return false;
  bool drawn = false;
  Bitmap bitmap(file);
  if (bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() > 0 && bitmap.getHeight() > 0) {
    drawn = renderer.drawBitmap(bitmap, x, y, width, height);
    // The frame sits on the picture's edge: no white band between them.
    if (drawn) OrbitInkUi::drawCoverFrame(renderer, drawnBitmapRect(bitmap, x, y, width, height));
  }
  file.close();
  return drawn;
}

int BookSheetActivity::viewBottom() const {
  // The flow ends 12 px above the navigation rule (`clipContentBefore`: A4 676, Metalio 1102).
  return OrbitNavBar::top(renderer) - r3(12);
}

bool BookSheetActivity::hasPercent() const { return RecentBookProgress::hasPercent(percent) && percent > 0.0f; }

void BookSheetActivity::onEnter() {
  Activity::onEnter();
  load();
  requestUpdate();
}

void BookSheetActivity::load() {
  if (remote) {
    // Everything came from the catalog: lay it out.
    measureSummary();
    layout();
    return;
  }
  title.clear();
  author.clear();
  summary.clear();
  seriesName.clear();
  seriesLine.clear();
  syncLine.clear();
  nextPath.clear();
  nextTitle.clear();
  nextVolume.clear();
  nextThumb.clear();
  thumbPath.clear();
  percent = -1.0f;
  statsShown = false;
  completed = false;
  readNumber = 1;
  summaryCut = false;
  summaryLines = 0;
  readingSeconds = 0;
  timeLeftSeconds = 0;
  timeLeftKnown = false;
  startDay = 0;
  startMonth = 0;
  page = 0;
  focus = -1;
  fullSynopsis = false;
  synopsisLines.clear();
  synopsisPage = 0;

  Epub epub(path, ORBITINK_DATA_DIR);
  cachePath = epub.getCachePath();
  std::string description;
  std::string epubSeries;
  std::string epubVolume;
  // Metadata only (stops at </metadata>): the summary is not in the reader's cache.
  if (!epub.loadMetadata(title, author, true, &epubSeries, nullptr, &epubVolume, &description)) {
    LOG_ERR("SHEET", "Cannot read metadata of %s", path.c_str());
  }
  if (title.empty()) {
    const auto slash = path.find_last_of('/');
    title = slash == std::string::npos ? path : path.substr(slash + 1);
  }
  // BookOrbit's synopsis first for a book downloaded from the catalog (kept on the card when
  // its detail was seen), then the EPUB's own dc:description.
  int64_t bookId = 0;
  if (!BookOrbitDownloadIndex::bookIdForPath(path, bookId) || !SynopsisCache::get(bookId, summary)) {
    summary = synopsis_text::plain(description);
  }
  description.clear();
  description.shrink_to_fit();
  measureSummary();

  // The cover at the card's size, prepared in the book's cache like the Library grid's.
  const Rect cover = refRect(kCoverX, kCoverY, kCoverW, kCoverH);
  thumbPath = epub.getThumbBmpPath(cover.width, cover.height);
  if (!Storage.exists(thumbPath.c_str()) && !Storage.exists(Epub::thumbFailurePath(thumbPath).c_str())) {
    if (!epub.load(true, true, Epub::XLocationLoadMode::Skip) ||
        !epub.generateThumbBmp(cover.width, cover.height, &renderer, SETTINGS.getReaderFontId())) {
      LOG_INF("SHEET", "No cover for %s", path.c_str());
    }
  }

  RecentBook book;
  book.path = path;
  book.cachePath = cachePath;
  percent = RecentBookProgress::loadCachedEpubPercent(book);
  loadSyncLine();
  // The rating shared with BookOrbit, on the same line; the abandoned mark replaces the
  // progress bar.
  BookOrbitBookStates::Record record;
  abandoned = false;
  if (BookOrbitBookStates::find(path, record)) {
    abandoned = record.abandoned && !BookReadingStats::peekCompleted(cachePath);
    if (record.rating > 0) {
      char state[32] = {};
      snprintf(state, sizeof(state), tr(STR_RATING_FORMAT), static_cast<int>(record.rating));
      syncLine = syncLine.empty() ? std::string(state) : syncLine + " · " + state;
    }
  }

  // Finished decides "Read again" whether or not statistics are shown.
  const BookReadingStats stats = BookReadingStats::load(cachePath);
  completed = stats.isCompleted;
  readNumber = BookActions::currentReadNumber(path);
  if (SETTINGS.shouldTrackReadingStats()) {
    statsShown = true;
    readingSeconds = stats.totalReadingSeconds;
    if (!completed && RecentBookProgress::hasPercent(percent))
      timeLeftKnown = stats.estimatedTimeLeft(percent, timeLeftSeconds) && timeLeftSeconds > 0;
    if (stats.startDate.isValid()) {
      startDay = stats.startDate.day;
      startMonth = stats.startDate.month;
    }
  }

  char number[16];
  char line[192];
  NextBookFinder::SeriesPlace place;
  const bool indexed = NextBookFinder::findSeriesPlace(path, place);
  if (indexed && !place.series.empty()) {
    seriesName = place.series;
    if (NextBookFinder::formatSeriesPosition(place.position, number, sizeof(number))) {
      snprintf(line, sizeof(line), tr(STR_SHEET_SERIES_VOLUME_FORMAT), place.series.c_str(), number);
      seriesLine = line;
    } else {
      seriesLine = place.series;
    }
    if (!place.nextPath.empty()) {
      nextPath = std::move(place.nextPath);
      nextTitle = std::move(place.nextTitle);
      if (NextBookFinder::formatSeriesPosition(place.nextPosition, number, sizeof(number))) {
        snprintf(line, sizeof(line), tr(STR_LIBRARY_VOLUME_FORMAT), number);
        nextVolume = line;
      }
      const Rect thumb = OrbitInkUi::bookRowRects(renderer, 0).cover;
      nextThumb = smallCover(renderer, nextPath, thumb.width, thumb.height);
    }
  } else if (!epubSeries.empty()) {
    // Not in the Library index yet (the Library was never opened since the book arrived):
    // the EPUB's own series and volume, without the next one.
    seriesName = epubSeries;
    if (!epubVolume.empty() && epubVolume.size() < 12) {
      // calibre writes "1.0": the volume as the Library shows it.
      const auto dot = epubVolume.find('.');
      if (dot != std::string::npos && epubVolume.find_first_not_of('0', dot + 1) == std::string::npos)
        epubVolume.resize(dot);
      snprintf(line, sizeof(line), tr(STR_SHEET_SERIES_VOLUME_FORMAT), epubSeries.c_str(), epubVolume.c_str());
      seriesLine = line;
    } else {
      seriesLine = epubSeries;
    }
  }
  layout();
}

void BookSheetActivity::measureSummary() {
  summaryCut = false;
  summaryLines = 0;
  if (summary.empty()) return;
  // Cut when the card's four lines do not hold it all: only then the link to the full text.
  const auto lines = renderer.wrappedText(UI_12_FONT_ID, synopsis_text::flat(summary).c_str(), r3Span(kMargin, 504),
                                          kSummaryLines + 1);
  summaryCut = static_cast<int>(lines.size()) > kSummaryLines;
  summaryLines = std::min(kSummaryLines, static_cast<int>(lines.size()));
}

// The scroll flow: the card fills page 0 down to 432, then the synopsis, the statistics and
// the next volume, each block whole on a page ("snap to complete row/paragraph").
void BookSheetActivity::layout() {
  const int heights[] = {
      summaryCut ? r3(kSummaryCutHeight) : r3(47 + std::max(1, summaryLines) * kSummaryStep + 8),
      statsShown ? kRule + r3(kStatsHeight) : 0,
      nextPath.empty() ? 0 : r3(kNextHeight),
  };
  const int bottom = viewBottom();
  int current = 0;
  int y = cardBottom();
  for (int i = 0; i < static_cast<int>(Block::Count); i++) {
    blockPage[i] = -1;
    if (heights[i] <= 0) continue;
    if (y + heights[i] > bottom && y > kContentTop) {
      current++;
      y = kContentTop;
    }
    blockPage[i] = static_cast<int8_t>(current);
    blockTop[i] = static_cast<int16_t>(y);
    y += heights[i];
  }
  pages = current + 1;

  stopCount = 0;
  const auto add = [this](const Stop stop, const int onPage) {
    if (stopCount >= kStopsMax) return;
    stops[stopCount] = stop;
    stopPage[stopCount] = static_cast<int8_t>(onPage);
    stopCount++;
  };
  for (int p = 0; p < pages; p++) {
    const int before = stopCount;
    if (p == 0) {
      add(Stop::Primary, 0);
      if (remote) add(Stop::DownloadOnly, 0);
      if (!seriesName.empty()) add(Stop::Series, 0);
    }
    if (summaryCut && blockPage[static_cast<int>(Block::Synopsis)] == p) add(Stop::FullSynopsis, p);
    if (blockPage[static_cast<int>(Block::Next)] == p) {
      add(Stop::NextDetail, p);
      add(Stop::NextRead, p);
    }
    if (stopCount == before) add(Stop::Page, p);
  }
  page = std::clamp(page, 0, pages - 1);
}

void BookSheetActivity::finishWith(const int action) {
  MenuResult result;
  result.action = action;
  setResult(std::move(result));
  finish();
}

void BookSheetActivity::openReader() {
  // "Read again" on a finished book starts it from the beginning, as "Reset reading" does:
  // the saved position would reopen it where it ended, and the next BookOrbit sync would
  // offer that position back (maintainer, 19/12).
  if (completed && !BookActions::resetReading(path, title)) {
    LOG_ERR("SHEET", "Read again: the reading reset was incomplete for %s", path.c_str());
  }
  // Replaces the whole stack (the Library under the sheet too), as opening a book did.
  activityManager.openBook(path);
}

void BookSheetActivity::openNext() {
  if (nextPath.empty()) return;
  path = nextPath;
  load();
  requestUpdate();
}

void BookSheetActivity::openFullSynopsis() {
  if (summary.empty()) return;
  {
    RenderLock lock(*this);
    synopsisLines.clear();
    const int width = r3Span(kMargin, 504);
    // Paragraph by paragraph, each from a new line; a very long one is cut by wrappedText.
    size_t start = 0;
    while (start <= summary.size()) {
      size_t end = summary.find('\n', start);
      if (end == std::string::npos) end = summary.size();
      if (end > start) {
        const std::string paragraph = summary.substr(start, end - start);
        auto lines = renderer.wrappedText(UI_12_FONT_ID, paragraph.c_str(), width, 4 * kFullLines);
        for (auto& wrapped : lines) synopsisLines.push_back(std::move(wrapped));
      }
      start = end + 1;
    }
    fullSynopsis = true;
    synopsisPage = 0;
  }
  requestUpdate();
}

void BookSheetActivity::closeFullSynopsis() {
  {
    RenderLock lock(*this);
    fullSynopsis = false;
    synopsisLines.clear();
    synopsisLines.shrink_to_fit();
  }
  requestUpdate();
}

void BookSheetActivity::turnPage(const int delta) {
  if (fullSynopsis) {
    const int count = std::max(1, (static_cast<int>(synopsisLines.size()) + kFullLines - 1) / kFullLines);
    const int next = std::clamp(synopsisPage + delta, 0, count - 1);
    if (next == synopsisPage) return;
    synopsisPage = next;
  } else {
    const int next = std::clamp(page + delta, 0, pages - 1);
    if (next == page) return;
    page = next;
    focus = -1;
  }
  requestUpdate();
}

void BookSheetActivity::act(const Stop stop) {
  switch (stop) {
    case Stop::Primary:
      if (remote) {
        finishWith(kResultDownloadRead);
      } else {
        openReader();
      }
      return;
    case Stop::DownloadOnly:
      finishWith(kResultDownloadOnly);
      return;
    case Stop::Series:
      // The series' own screen in the Library (its volumes and "Continue the series").
      activityManager.goToLibrarySeries(seriesName);
      return;
    case Stop::FullSynopsis:
      openFullSynopsis();
      return;
    case Stop::NextDetail:
      openNext();
      return;
    case Stop::NextRead:
      if (!nextPath.empty()) activityManager.openBook(nextPath);
      return;
    case Stop::Page:
      return;
  }
}

bool BookSheetActivity::handleNavTap(const int x, const int y) {
  if (y < OrbitNavBar::top(renderer)) return false;
  for (int i = 0; i < static_cast<int>(OrbitNavBar::Destination::Count); i++) {
    if (!inside(x, y, OrbitNavBar::cell(renderer, i))) continue;
    switch (static_cast<OrbitNavBar::Destination>(i)) {
      case OrbitNavBar::Destination::Home:
        activityManager.goHome();
        break;
      case OrbitNavBar::Destination::Library:
        if (origin == Origin::Library)
          finish();
        else
          activityManager.goToLibraryTab();
        break;
      case OrbitNavBar::Destination::Catalog:
        if (origin == Origin::Catalog)
          finish();
        else
          activityManager.goToBookOrbitHub();
        break;
      case OrbitNavBar::Destination::Settings:
        activityManager.goToSettings();
        break;
      case OrbitNavBar::Destination::Count:
        break;
    }
    break;
  }
  return true;
}

void BookSheetActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (fullSynopsis)
      closeFullSynopsis();
    else
      finish();
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (handleNavTap(x, y)) return;
    if (inside(x, y, OrbitInkUi::headingBackRect())) {
      if (fullSynopsis)
        closeFullSynopsis();
      else
        finish();
      return;
    }
    if (fullSynopsis) return;
    if (origin != Origin::Catalog && inside(x, y, OrbitInkUi::headingActionRect(renderer))) {
      finishWith(kResultBookActions);
      return;
    }
    if (page == 0) {
      if (inside(x, y, refRect(24, 360, 504, 64))) {
        act(Stop::Primary);
        return;
      }
      if (remote && inside(x, y, refRect(24, 436, 504, 48))) {
        act(Stop::DownloadOnly);
        return;
      }
      if (!seriesName.empty() && inside(x, y, refRect(kColumnX, 247, kColumnW, 37))) {
        act(Stop::Series);
        return;
      }
    }
    const int synopsis = static_cast<int>(Block::Synopsis);
    if (summaryCut && blockPage[synopsis] == page &&
        inside(x, y, Rect{kMargin, blockTop[synopsis] + r3(151), r3Span(kMargin, 504), r3(40)})) {
      openFullSynopsis();
      return;
    }
    const int next = static_cast<int>(Block::Next);
    if (blockPage[next] == page) {
      const OrbitInkUi::BookRowRects rects = OrbitInkUi::bookRowRects(renderer, blockTop[next] + r3(8 + 34));
      if (inside(x, y, rects.action)) {
        act(Stop::NextRead);
        return;
      }
      if (inside(x, y, rects.detail)) {
        act(Stop::NextDetail);
        return;
      }
    }
    return;
  }
  switch (mappedInput.wasSwipe()) {
    case MappedInputManager::SwipeDir::Up:
      turnPage(1);
      return;
    case MappedInputManager::SwipeDir::Down:
      turnPage(-1);
      return;
    case MappedInputManager::SwipeDir::Left:
    case MappedInputManager::SwipeDir::Right:
    case MappedInputManager::SwipeDir::None:
      break;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (fullSynopsis) {
      closeFullSynopsis();
    } else if (focus >= 0 && focus < stopCount) {
      act(stops[focus]);
    } else {
      act(Stop::Primary);
    }
    return;
  }
  if (fullSynopsis) {
    buttonNavigator.onNextRelease([this] { turnPage(1); });
    buttonNavigator.onPreviousRelease([this] { turnPage(-1); });
    return;
  }
  // Physical buttons walk the controls in order, turning the page with them.
  const auto move = [this](const int delta) {
    if (stopCount == 0) return;
    const int next = focus < 0 ? (delta > 0 ? 0 : stopCount - 1) : std::clamp(focus + delta, 0, stopCount - 1);
    if (next == focus) return;
    focus = next;
    page = stopPage[focus];
    requestUpdate();
  };
  buttonNavigator.onNextRelease([move] { move(1); });
  buttonNavigator.onPreviousRelease([move] { move(-1); });
}

bool BookSheetActivity::focused(const Stop stop) const {
  return focus >= 0 && focus < stopCount && stops[focus] == stop;
}

// "Synced · 14:28": the server timestamp of the book's last settled BookOrbit sync (the
// position both sides were left at), in local time; the day and month when not today. No
// line for a book never synced.
void BookSheetActivity::loadSyncLine() {
  const std::string stateDir = BookContentId::bookStateDirName(path);
  if (stateDir.empty()) return;
  const BookOrbitSmartSync::Marker marker = BookOrbitSyncMarkerFile::read(stateDir);
  if (marker.timestamp <= 0) return;
  const time_t utc = static_cast<time_t>(marker.timestamp);
  const time_t at = utc + LocalTime::offsetSecondsAt(utc);
  const time_t nowUtc = time(nullptr);
  const time_t now = nowUtc + LocalTime::offsetSecondsAt(nowUtc);
  struct tm when = {};
  struct tm today = {};
  gmtime_r(&at, &when);
  gmtime_r(&now, &today);
  char moment[24];
  if (when.tm_year == today.tm_year && when.tm_yday == today.tm_yday) {
    snprintf(moment, sizeof(moment), "%02d:%02d", when.tm_hour, when.tm_min);
  } else {
    snprintf(moment, sizeof(moment), "%d %s", when.tm_mday, I18n::getInstance().get(kMonths[when.tm_mon % 12]));
  }
  char line[64];
  snprintf(line, sizeof(line), tr(STR_SHEET_SYNCED_FORMAT), moment);
  syncLine = line;
}

void BookSheetActivity::drawCard() const {
  // The cover, framed on its own edge; its title in a frame when there is no picture.
  const Rect cover = refRect(kCoverX, kCoverY, kCoverW, kCoverH);
  if (!drawCoverFile(renderer, thumbPath, cover.x, cover.y, cover.width, cover.height)) {
    OrbitInkUi::drawCoverPlaceholderFrame(renderer, cover);
    OrbitInkUi::drawWrapped(
        renderer, UI_12_FONT_ID, Rect{cover.x + r3(10), cover.y, cover.width - r3(20), cover.height},
        cover.y + cover.height / 2 - r3(20), r3(27), title.c_str(), 3, Align::Center, EpdFontFamily::BOLD);
  }

  // The text column: author (small), title (book-title role, 2 lines), the series link,
  // where the book is and its progress.
  if (!author.empty()) {
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, refRect(kColumnX, 128, kColumnW, 30), r3(149), author.c_str());
  }
  // The book-title role is ChareInk7 (Latin only): a title it cannot set falls back to UI_12.
  const bool serif = display_charset::fits(title.c_str());
  OrbitInkUi::drawWrapped(renderer, serif ? TITLE_FONT_ID : UI_12_FONT_ID, refRect(kColumnX, 161, kColumnW, 85),
                          r3(186), r3(35), title.c_str(), 2, Align::Start, EpdFontFamily::BOLD);
  if (!seriesLine.empty() && seriesName.empty()) {
    // A BookOrbit book: the series without the link (its screen is the Library's).
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID, refRect(kColumnX, 251, kColumnW, 35), r3(275), seriesLine.c_str(),
                         Align::Start, EpdFontFamily::BOLD);
  } else if (!seriesLine.empty()) {
    const Rect link = refRect(kColumnX, 251, kColumnW, 35);
    OrbitInkUi::drawArrowLink(renderer, UI_10_FONT_ID, link, r3(275), seriesLine.c_str(), Align::Start,
                              EpdFontFamily::BOLD);
    if (focused(Stop::Series)) OrbitInkUi::drawFocus(renderer, refRect(kColumnX - 6, 247, kColumnW + 6, 37));
  }
  char available[96];
  int used = snprintf(available, sizeof(available), "%s \xC2\xB7 EPUB",
                      remote ? tr(STR_SHEET_ON_BOOKORBIT) : tr(STR_FILTER_ON_READER));
  // A second read and later ones say so, as BookOrbit lists each read of a book.
  if (!remote && readNumber > 1 && used > 0 && static_cast<size_t>(used) < sizeof(available)) {
    char number[32];
    snprintf(number, sizeof(number), tr(STR_SHEET_READ_NUMBER_FORMAT), readNumber);
    snprintf(available + used, sizeof(available) - used, " \xC2\xB7 %s", number);
  }
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, refRect(kColumnX, 286, kColumnW, 28), r3(305), available);
  if (!remote && (completed || abandoned)) {
    // A finished or abandoned book shows its status, not a progress bar.
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, refRect(kColumnX, 315, kColumnW, 28), r3(334),
                         completed ? tr(STR_COMPLETE) : tr(STR_BOOK_ABANDONED), Align::Start, EpdFontFamily::BOLD);
  } else if (hasPercent()) {
    OrbitInkUi::drawProgress(renderer, refRect(kColumnX, 328, 270, 7), static_cast<int>(percent * 10.0f + 0.5f));
    const std::string label = RecentBookProgress::formatPercent(percent);
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, refRect(461, 315, 67, 28), r3(334), label.c_str(), Align::End,
                         EpdFontFamily::BOLD);
  }

  if (remote) {
    // Not on the card: download and read, or download only (the text-style second button).
    OrbitInkUi::drawButton(renderer, refRect(24, 360, 504, 64), tr(STR_SHEET_DOWNLOAD_READ), true,
                           focused(Stop::Primary));
    OrbitInkUi::drawButton(renderer, refRect(24, 436, 504, 48), tr(STR_SHEET_DOWNLOAD_ONLY), false,
                           focused(Stop::DownloadOnly));
    return;
  }
  // Start, resume or read again: one primary action.
  const char* primary = completed ? tr(STR_SHEET_REREAD) : hasPercent() ? tr(STR_SHEET_RESUME) : tr(STR_SHEET_START);
  OrbitInkUi::drawButton(renderer, refRect(24, 360, 504, 64), primary, true, focused(Stop::Primary));
  if (!syncLine.empty()) {
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, refRect(24, kCardBottom, 504, 28), r3(451), syncLine.c_str(),
                         Align::Center);
  }
}

void BookSheetActivity::drawSynopsis(const int top) const {
  const int width = r3Span(kMargin, 504);
  OrbitInkUi::drawRule(renderer, kMargin, top, width);
  OrbitInkUi::drawSectionLine(renderer, top + r3(10), tr(STR_SHEET_SYNOPSIS));
  const std::string flat = summary.empty() ? std::string(tr(STR_SHEET_NO_SUMMARY)) : synopsis_text::flat(summary);
  OrbitInkUi::drawWrapped(renderer, UI_12_FONT_ID, Rect{kMargin, top + r3(47), width, r3(kSummaryLines * 26)},
                          top + r3(69), r3(kSummaryStep), flat.c_str(), kSummaryLines);
  if (summaryCut) {
    const Rect link{kMargin, top + r3(155), width, r3(32)};
    OrbitInkUi::drawArrowLink(renderer, UI_10_FONT_ID, link, top + r3(177), tr(STR_SHEET_FULL_SYNOPSIS), Align::Start,
                              EpdFontFamily::BOLD);
    if (focused(Stop::FullSynopsis))
      OrbitInkUi::drawFocus(renderer, Rect{kMargin - 6, top + r3(151), width + 6, r3(40)});
  }
}

// Reading / Time left / Started, separated by thin vertical rules, closed by a rule.
int BookSheetActivity::drawStats(const int top) const {
  const int screenWidth = renderer.getScreenWidth();
  const int width = screenWidth - 2 * kMargin;
  const int column = width / 3;
  OrbitInkUi::drawRule(renderer, kMargin, top, width);
  char reading[24] = "\xE2\x80\x94";
  if (readingSeconds > 0) OrbitInkFormat::durationSeconds(readingSeconds, reading, sizeof(reading));
  char left[32] = "\xE2\x80\x94";
  if (completed) {
    snprintf(left, sizeof(left), "%s", tr(STR_BOOKORBIT_STATUS_FINISHED));
  } else if (timeLeftKnown) {
    char duration[24];
    OrbitInkFormat::durationSeconds(timeLeftSeconds, duration, sizeof(duration));
    snprintf(left, sizeof(left), "\xE2\x89\x88 %s", duration);
  }
  char started[24] = "\xE2\x80\x94";
  if (startDay > 0 && startMonth >= 1 && startMonth <= 12)
    snprintf(started, sizeof(started), "%u %s", static_cast<unsigned>(startDay),
             I18n::getInstance().get(kMonths[startMonth - 1]));
  const char* labels[] = {tr(STR_SHEET_READING_TIME), tr(STR_SHEET_TIME_LEFT), tr(STR_SHEET_STARTED)};
  const char* values[] = {reading, left, started};
  const int body = top + kRule;
  for (int i = 0; i < 3; i++) {
    const int x = kMargin + i * column + (i == 0 ? 0 : r3(14));
    const int w = column - (i == 0 ? r3(14) : r3(28));
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{x, body + r3(8), w, r3(26)}, body + r3(30), labels[i]);
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{x, body + r3(36), w, r3(34)}, body + r3(62), values[i],
                         Align::Start, EpdFontFamily::BOLD);
    if (i > 0) renderer.fillRect(kMargin + i * column, body + r3(12), 1, r3(58));
  }
  OrbitInkUi::drawRule(renderer, kMargin, body + r3(kStatsHeight) - kRule, width);
  return body + r3(kStatsHeight);
}

// "In the series": the section line, then the next volume as an 80 px book row.
void BookSheetActivity::drawNext(const int top) const {
  OrbitInkUi::drawSectionLine(renderer, top + r3(8), tr(STR_SHEET_IN_SERIES));
  const int rowTop = top + r3(8 + 34);
  const OrbitInkUi::BookRowRects rects = OrbitInkUi::bookRowRects(renderer, rowTop);
  if (!drawCoverFile(renderer, nextThumb, rects.cover.x, rects.cover.y, rects.cover.width, rects.cover.height)) {
    OrbitInkUi::drawCoverPlaceholderFrame(renderer, rects.cover);
    const auto& icon = ORBITINK_SMALL_ICON(bookmark);
    drawLucideIcon(renderer, icon, rects.cover.x + (rects.cover.width - icon.w) / 2,
                   rects.cover.y + (rects.cover.height - icon.h) / 2);
  }
  OrbitInkUi::drawBookRow(renderer, rowTop, nextTitle.c_str(), nextVolume.c_str(), -1, nullptr, &ORBITINK_ICON(play),
                          focused(Stop::NextRead));
  if (focused(Stop::NextDetail)) OrbitInkUi::drawFocus(renderer, rects.detail);
}

// The scroll rail (as in Settings): 2 px at x 535, a thumb for the shown page.
void BookSheetActivity::drawRail(const int shownPage, const int pageCount) const {
  if (pageCount <= 1) return;
  const int top = kContentTop;
  const int trackHeight = viewBottom() - top;
  const int thumb = std::max(r3(24), trackHeight / pageCount);
  const int thumbTop = top + (trackHeight - thumb) * shownPage / (pageCount - 1);
  int insets[4]{};
  renderer.getOrientedViewableTRBL(&insets[0], &insets[1], &insets[2], &insets[3]);
  const int railWidth = r3Span(535, 2);
  const int x = std::min(r3(535), renderer.getScreenWidth() - insets[1] - r3(8) - railWidth);
  renderer.fillRect(x, thumbTop, railWidth, thumb);
}

void BookSheetActivity::renderFullSynopsis() {
  OrbitInkUi::drawHeader(renderer, tr(STR_SHEET_SYNOPSIS), true);
  const int width = r3Span(kMargin, 504);
  const bool serif = display_charset::fits(title.c_str());
  OrbitInkUi::drawText(renderer, serif ? TITLE_FONT_ID : UI_12_FONT_ID, refRect(24, 128, 504, 35), r3(152),
                       title.c_str(), Align::Start, EpdFontFamily::BOLD);
  const int first = synopsisPage * kFullLines;
  const int count = std::min(kFullLines, static_cast<int>(synopsisLines.size()) - first);
  int baseline = r3(kFullFirstBaseline);
  for (int i = 0; i < count; i++) {
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{kMargin, baseline - r3(22), width, r3(kFullStep)}, baseline,
                         synopsisLines[first + i].c_str());
    baseline += r3(kFullStep);
  }
  drawRail(synopsisPage, (static_cast<int>(synopsisLines.size()) + kFullLines - 1) / kFullLines);
}

void BookSheetActivity::render(RenderLock&&) {
  renderer.clearScreen();
  OrbitInkUi::drawStatusBand(renderer);
  if (fullSynopsis) {
    renderFullSynopsis();
  } else {
    OrbitInkUi::drawHeader(renderer, tr(STR_SHEET_TITLE), true,
                           origin != Origin::Catalog ? &ORBITINK_ICON(more) : nullptr);
    if (page == 0) drawCard();
    const int synopsis = static_cast<int>(Block::Synopsis);
    const int stats = static_cast<int>(Block::Stats);
    const int next = static_cast<int>(Block::Next);
    if (blockPage[synopsis] == page) drawSynopsis(blockTop[synopsis]);
    if (blockPage[stats] == page) drawStats(blockTop[stats]);
    if (blockPage[next] == page) drawNext(blockTop[next]);
    drawRail(page, pages);
  }
  OrbitNavBar::Destination tab = OrbitNavBar::Destination::Home;
  if (origin == Origin::Library) tab = OrbitNavBar::Destination::Library;
  if (origin == Origin::Catalog) tab = OrbitNavBar::Destination::Catalog;
  OrbitNavBar::draw(renderer, tab);
  renderer.displayBuffer();
}
