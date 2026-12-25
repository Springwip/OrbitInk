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
#include "components/OrbitInkFormat.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkType.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/UiAppHelpers.h"
#include "components/themes/bookorbit/BookOrbitHomeTiles.h"
#include "fontIds.h"
#include "reading/BookOrbitSyncMarkerFile.h"
#include "reading/BookReadingStats.h"
#include "util/BookContentId.h"
#include "util/LocalTime.h"
#include "util/NextBookFinder.h"
#include "util/SynopsisText.h"

namespace {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

// The card: the cover, the text with room for a two-line title, the primary button and the sync
// line under it. The flow continues under the card with the synopsis (section line, 4 body
// lines, the link when the text is cut), the reading figures and the next volume. On the A4 the
// cover [24,119,117,176] sits beside a text column 374 wide; the Metalio (native px, interface
// v10) centres a large cover over its text and gives the button its label's width.
constexpr int kSummaryLines = 4;
constexpr StrId kSeriesVolume =
    ORBITINK_UI_DENSITY_HIGH ? StrId::STR_SHEET_SERIES_VOLUME_FORMAT : StrId::STR_SHEET_SERIES_VOLUME_INLINE;
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kCoverTop = 132;
constexpr int kCoverW = 203;
constexpr int kCoverH = 305;
constexpr int kTitleFirstBaseline = 494;
constexpr int kTitleLine = 54;
constexpr int kAuthorBaseline = 544;  // from here down, one title line; a second one moves it all
constexpr int kStateBaseline = 586;   // where the book is, in the series' place
constexpr int kNoSeriesRise = 33;     // that line is shorter than the series link
constexpr int kSeriesTop = 562;
constexpr int kSeriesHeight = 64;
constexpr int kProgressBaseline = 668;
constexpr int kTrackTop = 683;
constexpr int kPrimaryTop = 702;
constexpr int kPrimaryHeight = 76;
constexpr int kCardEnd = 796;
constexpr int kDownloadOnlyTop = 790;
constexpr int kDownloadOnlyHeight = 64;
constexpr int kRemoteEnd = 872;
constexpr int kSummaryStep = 42;
constexpr int kSummaryFirstBaseline = 86;
constexpr int kSummaryAfter = 26;  // under the last line
constexpr int kSummaryLinkOffset = -2;
constexpr int kSummaryLinkHeight = 64;
constexpr int kSummaryLinkRoom = 86;
constexpr int kNoSummaryHeight = 115;
constexpr int kSectionBase = 37;  // from a block's rule to its section line
constexpr int kStatsBase = kSectionBase;
constexpr int kStatsHeight = 300;
constexpr int kStatsFoot = 0;  // in the figures' own room
constexpr int kNextBase = 41;
constexpr int kNextRowOffset = 65;
constexpr int kNextRow = 97;
#else
constexpr int kButtonHeight = 59;
constexpr int kSeriesHeight = 36;
constexpr int kCoverX = 24;
constexpr int kCoverY = 119;
constexpr int kNoActionRise = 6;  // a page without "..." sits this much higher
constexpr int kCoverW = 117;
constexpr int kCoverH = 176;
constexpr int kColumnX = 154;
constexpr int kColumnW = 374;
// The column's lines, each from the one above; the whole is centred on the cover.
constexpr int kTitleAscent = 24;
constexpr int kTitleLineStep = 32;
constexpr int kAuthorStep = 32;
constexpr int kSeriesStep = 36;
constexpr int kStateStep = 36;
constexpr int kStateStepAlone = 27;  // without a series
constexpr int kProgressStep = 27;
constexpr int kTrackStep = 12;
constexpr int kPrimaryTop = 308;
constexpr int kDownloadOnlyTop = 380;
constexpr int kCardGap = 64;  // from a button's top to the synopsis
constexpr int kSummaryStep = 34;
constexpr int kSummaryFirstBaseline = 73;
constexpr int kSummaryAfter = 10;
constexpr int kSummaryLinkOffset = 0;
constexpr int kSummaryLinkHeight = 34;
constexpr int kSummaryLinkRoom = 42;
constexpr int kNoSummaryHeight = 92;
constexpr int kSectionBase = 31;
constexpr int kStatsBase = 37;
constexpr int kStatsHeight = 103;
constexpr int kStatsFoot = 28;  // the last sync, under the figures
constexpr int kNextBase = 39;
constexpr int kNextRowOffset = 58;
constexpr int kNextRow = kBookRow;
#endif
constexpr int kNextHeight = kNextRowOffset + kNextRow;  // section line, book row
// The full text: its lines, then its paragraphs' gaps; an empty line counts as a line.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kFullTitleBaseline = 200;
constexpr int kFullFirstBaseline = 243;
constexpr int kFullStep = 83;  // in halves
constexpr int kFullGap = 10;
constexpr int kFullLines = 21;
#else
constexpr int kFullTitleBaseline = 136;
constexpr int kFullFirstBaseline = 171;
constexpr int kFullStep = 72;
constexpr int kFullGap = 21;
constexpr int kFullLines = 15;
#endif

// The synopsis: the book face on the Metalio when it has every character of the text.
int synopsisFont(const std::string& text) {
#if ORBITINK_UI_DENSITY_HIGH
  return display_charset::fits(text.c_str()) ? OrbitInkType::synopsis() : UI_12_FONT_ID;
#else
  (void)text;
  return UI_12_FONT_ID;
#endif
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
      snprintf(line, sizeof(line), I18n::getInstance().get(kSeriesVolume), book.series.c_str(), volume.c_str());
      seriesLine = line;
    } else {
      seriesLine = std::move(book.series);
    }
  }
}

void BookSheetActivity::coverSize(int& width, int& height) {
  width = kCoverW;
  height = kCoverH;
}

// Where the flow starts after the card: below the primary button, and for a BookOrbit book
// below "Download without opening" too.
int BookSheetActivity::cardBottom() const {
#if ORBITINK_UI_DENSITY_HIGH
  return (remote ? kRemoteEnd : kCardEnd) + flowDrop;
#else
  return (remote ? downloadOnlyRect().y : primaryRect().y) + kCardGap;
#endif
}

// The Metalio's way back is a word beside its chevron: its box is wider.
Rect BookSheetActivity::backRect() const {
  Rect box = OrbitInkUi::headingBackRect();
#if ORBITINK_UI_DENSITY_HIGH
  if (!fullSynopsis) box.width = r3(140);
#endif
  return box;
}

Rect BookSheetActivity::seriesRect() const {
#if ORBITINK_UI_DENSITY_HIGH
  return Rect{kMargin, kSeriesTop + titleDrop, renderer.getScreenWidth() - 2 * kMargin, kSeriesHeight};
#else
  return Rect{kColumnX, columnTop() + kTitleAscent + titleDrop + kAuthorStep + kSeriesStep - 24, kColumnW,
              kSeriesHeight};
#endif
}

const char* BookSheetActivity::primaryLabel() const {
  if (remote) return tr(STR_SHEET_DOWNLOAD_READ);
  if (completed) return tr(STR_SHEET_REREAD);
#if ORBITINK_UI_DENSITY_HIGH
  if (hasPercent()) return tr(STR_HOME_RESUME);
#endif
  return hasPercent() ? tr(STR_SHEET_RESUME) : tr(STR_SHEET_START);
}

Rect BookSheetActivity::primaryRect() const {
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int kInset = 24, kIconGap = 12;
  const int width =
      std::min(renderer.getTextWidth(OrbitInkType::action(), primaryLabel()) + 2 * (kInset + 1) + kIconGap + kSmallIcon,
               renderer.getScreenWidth() - 2 * kMargin);
  return Rect{(renderer.getScreenWidth() - width) / 2, kPrimaryTop + flowDrop, width, kPrimaryHeight};
#else
  return Rect{24, kPrimaryTop + flowDrop, 504, kButtonHeight};
#endif
}

Rect BookSheetActivity::downloadOnlyRect() const {
#if ORBITINK_UI_DENSITY_HIGH
  return Rect{kMargin, kDownloadOnlyTop + flowDrop, renderer.getScreenWidth() - 2 * kMargin, kDownloadOnlyHeight};
#else
  return Rect{24, kDownloadOnlyTop + flowDrop, 504, kButtonHeight};
#endif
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
  nextPercent.clear();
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
  const Rect cover{0, 0, kCoverW, kCoverH};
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
      snprintf(line, sizeof(line), I18n::getInstance().get(kSeriesVolume), place.series.c_str(), number);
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
      if (!place.nextAuthor.empty()) nextVolume += (nextVolume.empty() ? "" : " \xC2\xB7 ") + place.nextAuthor;
      RecentBook next;
      next.path = nextPath;
      const float nextProgress = RecentBookProgress::loadCachedEpubPercent(next);
      if (RecentBookProgress::hasPercent(nextProgress)) nextPercent = RecentBookProgress::formatPercent(nextProgress);
      const Rect thumb = OrbitInkUi::bookRowRects(renderer, 0, kNextRow).cover;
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
      snprintf(line, sizeof(line), I18n::getInstance().get(kSeriesVolume), epubSeries.c_str(), epubVolume.c_str());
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
  const std::string flat = synopsis_text::flat(summary);
  // Cut when the card's four lines do not hold it all: only then the link to the full text.
  const auto lines = renderer.wrappedText(synopsisFont(flat), flat.c_str(), renderer.getScreenWidth() - 2 * kMargin,
                                          kSummaryLines + 1);
  summaryCut = static_cast<int>(lines.size()) > kSummaryLines;
  summaryLines = std::min(kSummaryLines, static_cast<int>(lines.size()));
}

// The scroll flow: the card opens page 0, then the synopsis, the statistics and
// the next volume, each block whole on a page ("snap to complete row/paragraph").
void BookSheetActivity::layout() {
#if ORBITINK_UI_DENSITY_HIGH
  titleDrop = renderer.wrappedText(titleFont(), title.c_str(), renderer.getScreenWidth() - 2 * kMargin, 2).size() > 1
                  ? kTitleLine
                  : 0;
  flowDrop = titleDrop - (seriesLine.empty() ? kNoSeriesRise : 0);
#else
  titleDrop = renderer.wrappedText(titleFont(), title.c_str(), kColumnW, 2, EpdFontFamily::BOLD).size() > 1
                  ? kTitleLineStep
                  : 0;
  // A column taller than the cover pushes the rest down.
  flowDrop = static_cast<int16_t>(std::max(0, columnHeight() - kCoverH) - cardRise());
#endif
  // What each block shows, and the room it takes before the next one.
  const int text = kSummaryFirstBaseline + (std::max(1, summaryLines) - 1) * kSummaryStep;
  const int heights[] = {
      summary.empty() ? kNoSummaryHeight : text + kSummaryAfter,
      summaryCut ? kSummaryLinkHeight : 0,
      statsShown ? kRule + kStatsHeight + (kStatsFoot && !syncLine.empty() ? kStatsFoot : 0) : 0,
      nextPath.empty() ? 0 : kNextHeight,
  };
  const int rooms[] = {heights[0], summaryCut ? kSummaryLinkRoom : 0, heights[2], heights[3]};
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
    y += rooms[i];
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
    if (blockPage[static_cast<int>(Block::SynopsisLink)] == p) add(Stop::FullSynopsis, p);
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
    const int width = renderer.getScreenWidth() - 2 * kMargin;
    const int font = synopsisFont(summary);
    // Paragraph by paragraph, each from a new line; a very long one is cut by wrappedText.
    size_t start = 0;
    while (start <= summary.size()) {
      size_t end = summary.find('\n', start);
      if (end == std::string::npos) end = summary.size();
      if (end > start) {
        const std::string paragraph = summary.substr(start, end - start);
        auto lines = renderer.wrappedText(font, paragraph.c_str(), width, 4 * kFullLines);
        if (!synopsisLines.empty()) synopsisLines.emplace_back();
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
    if (inside(x, y, backRect())) {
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
      if (inside(x, y, primaryRect())) {
        act(Stop::Primary);
        return;
      }
      if (remote && inside(x, y, downloadOnlyRect())) {
        act(Stop::DownloadOnly);
        return;
      }
      if (!seriesName.empty() && inside(x, y, seriesRect())) {
        act(Stop::Series);
        return;
      }
    }
    if (blockPage[static_cast<int>(Block::SynopsisLink)] == page && inside(x, y, synopsisLinkRect())) {
      openFullSynopsis();
      return;
    }
    const int next = static_cast<int>(Block::Next);
    if (blockPage[next] == page) {
      const OrbitInkUi::BookRowRects rects =
          OrbitInkUi::bookRowRects(renderer, blockTop[next] + kNextRowOffset, kNextRow);
      if (inside(x, y, rects.action)) {
        act(Stop::NextRead);
        return;
      }
      if (inside(x, y, rects.detail)) {
        act(Stop::NextDetail);
        return;
      }
      if (inside(x, y,
                 Rect{renderer.getScreenWidth() / 2, blockTop[next], renderer.getScreenWidth() / 2, kNextRowOffset})) {
        act(Stop::Series);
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

// "On the reader · EPUB", and which reading of the book it is from the second one.
void BookSheetActivity::formatState(char* out, const size_t size) const {
  int used = snprintf(out, size, "%s \xC2\xB7 EPUB", remote ? tr(STR_SHEET_ON_BOOKORBIT) : tr(STR_STATS_ON_READER));
  // A second read and later ones say so, as BookOrbit lists each read of a book.
  if (!remote && readNumber > 1 && used > 0 && static_cast<size_t>(used) < size) {
    char number[32];
    snprintf(number, sizeof(number), tr(STR_SHEET_READ_NUMBER_FORMAT), readNumber);
    snprintf(out + used, size - used, " \xC2\xB7 %s", number);
  }
}

#if ORBITINK_UI_DENSITY_HIGH
// The title role is Latin only: a title it cannot set falls back to the interface face.
int BookSheetActivity::titleFont() const {
  return display_charset::fits(title.c_str()) ? uiFont(UiFace::Title660, 52, -28)
                                              : renderer.filenameFontId(OrbitInkType::strong());
}

// The cover over a soft light, with its shadow.
void BookSheetActivity::drawJacket() const {
  constexpr int kLightInset = 21, kLightHeight = 315, kLightMiddle = 77;  // percent of its height
  constexpr int kLightRadiusX = 345, kLightRadiusY = 261, kLightVia = 68;
  constexpr int kShadowX = 6, kShadowY = 7;
  const int screenWidth = renderer.getScreenWidth();
  const Rect light{kLightInset, kCoverTop, screenWidth - 2 * kLightInset, kLightHeight};
  ToneLayer::Fade fade;
  fade.radial = true;
  fade.x0 = static_cast<int16_t>(light.x + light.width / 2);
  fade.y0 = static_cast<int16_t>(light.y + light.height * kLightMiddle / 100);
  fade.x1 = kLightRadiusX;
  fade.y1 = kLightRadiusY;
  fade.from = kSurfaceDeep;
  fade.via = kSurfaceLight;
  fade.viaPercent = kLightVia;
  renderer.toneSurface(light.x, light.y, light.width, light.height, fade, kSurfaceRadius);
  const Rect cover{(screenWidth - kCoverW) / 2, kCoverTop, kCoverW, kCoverH};
  renderer.toneSurface(cover.x + kShadowX, cover.y + kShadowY, cover.width, cover.height, kSurfaceDeep);
  if (!drawCoverFile(renderer, thumbPath, cover.x, cover.y, cover.width, cover.height))
    OrbitInkUi::drawMissingCover(renderer, cover);
}

// A text link with its icon, centred as one group in `box`.
void BookSheetActivity::drawCentredLink(const Rect& box, const char* label, const freeink::Icon* icon,
                                        const bool selected) const {
  const int font = renderer.filenameFontId(OrbitInkType::link());
  const int iconRoom = icon ? kLinkGap + icon->w : 0;
  const int width = std::min(box.width - iconRoom, renderer.getTextWidth(font, label));
  const int left = box.x + (box.width - width - iconRoom) / 2;
  OrbitInkUi::drawText(renderer, font, Rect{left, box.y, width, box.height},
                       OrbitInkUi::middleBaseline(renderer, font, box.y, box.height), label);
  if (icon) drawLucideIcon(renderer, *icon, left + width + kLinkGap, box.y + (box.height - icon->h) / 2);
  if (selected) OrbitInkUi::drawFocus(renderer, box);
}

void BookSheetActivity::drawCard() const {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  drawJacket();
  OrbitInkUi::drawWrapped(renderer, titleFont(), Rect{kMargin, kTitleFirstBaseline - 45, width, 2 * kTitleLine},
                          kTitleFirstBaseline, kTitleLine, title.c_str(), 2, Align::Center);
  const int metaFont = renderer.filenameFontId(OrbitInkType::meta());
  const auto metaLine = [&](const int baseline, const char* text) {
    OrbitInkUi::drawText(renderer, metaFont, Rect{kMargin, baseline - 24, width, 31}, baseline, text, Align::Center);
  };
  if (!author.empty()) metaLine(kAuthorBaseline + titleDrop, author.c_str());
  if (!seriesLine.empty()) {
    // Without a link for a BookOrbit book (the series' screen is the Library's).
    drawCentredLink(seriesRect(), seriesLine.c_str(), seriesName.empty() ? nullptr : &ORBITINK_LINK_ICON(chevron_right),
                    focused(Stop::Series));
  } else {
    char state[96];
    formatState(state, sizeof(state));
    metaLine(kStateBaseline + titleDrop, state);
  }
  // "0 %" for a book not opened yet.
  const float shown = completed ? 100.0f : std::max(0.0f, percent);
  const int baseline = kProgressBaseline + flowDrop;
  const Rect box{kMargin, baseline - 24, width, 31};
  OrbitInkUi::drawText(renderer, uiFont(UiFace::Sans530, 26), box, baseline,
                       !remote && abandoned && !completed ? tr(STR_BOOK_ABANDONED) : tr(STR_HUB_PROGRESS));
  OrbitInkUi::drawText(renderer, OrbitInkType::metaStrong(), box, baseline,
                       RecentBookProgress::formatPercent(shown).c_str(), Align::End);
  OrbitInkUi::drawProgress(renderer, Rect{kMargin, kTrackTop + flowDrop, width, kTrack},
                           static_cast<int>(shown * 10.0f + 0.5f));
  OrbitInkUi::drawButton(renderer, primaryRect(), primaryLabel(), true, focused(Stop::Primary),
                         remote ? &ORBITINK_SMALL_ICON(download) : &ORBITINK_SMALL_ICON(arrow_right), true);
  // A link under the button: the download without the reading.
  if (remote)
    drawCentredLink(downloadOnlyRect(), tr(STR_SHEET_DOWNLOAD_ONLY), &ORBITINK_LINK_ICON(download),
                    focused(Stop::DownloadOnly));
}
#else
// The book-title role is Latin only: a title it cannot set falls back to UI_12.
int BookSheetActivity::titleFont() const {
  return display_charset::fits(title.c_str()) ? TITLE_FONT_ID : renderer.filenameFontId(UI_12_FONT_ID);
}

int BookSheetActivity::cardRise() const { return origin == Origin::Catalog ? kNoActionRise : 0; }

int BookSheetActivity::columnHeight() const {
  return kTitleAscent + titleDrop + kAuthorStep + (seriesLine.empty() ? kStateStepAlone : kSeriesStep + kStateStep) +
         kProgressStep + kTrackStep + kTrack;
}

int BookSheetActivity::columnTop() const { return kCoverY - cardRise() + std::max(0, kCoverH - columnHeight()) / 2; }

void BookSheetActivity::drawCard() const {
  // The cover, framed on its own edge; its title in a frame when there is no picture.
  const Rect cover{kCoverX, kCoverY - cardRise(), kCoverW, kCoverH};
  if (!drawCoverFile(renderer, thumbPath, cover.x, cover.y, cover.width, cover.height))
    OrbitInkUi::drawMissingCover(renderer, cover);

  // The text: the title on two lines at most, the author, the series link, where the book is
  // and its progress.
  int baseline = columnTop() + kTitleAscent;
  OrbitInkUi::drawWrapped(renderer, titleFont(), Rect{kColumnX, cover.y, kColumnW, 2 * kTitleLineStep}, baseline,
                          kTitleLineStep, title.c_str(), 2, Align::Start, EpdFontFamily::BOLD);
  baseline += titleDrop;
  const auto small = [&](const int step, const char* text) {
    baseline += step;
    OrbitInkUi::drawText(renderer, renderer.filenameFontId(SMALL_FONT_ID), Rect{kColumnX, baseline - 17, kColumnW, 24},
                         baseline, text);
  };
  small(kAuthorStep, author.c_str());
  if (!seriesLine.empty()) {
    // Without a link for a BookOrbit book (the series' screen is the Library's).
    baseline += kSeriesStep;
    const Rect line = seriesRect();
    if (seriesName.empty())
      OrbitInkUi::drawText(renderer, SMALL_FONT_ID, line, baseline, seriesLine.c_str(), Align::Start,
                           EpdFontFamily::BOLD);
    else
      OrbitInkUi::drawArrowLink(renderer, SMALL_FONT_ID, line, baseline, seriesLine.c_str(), Align::Start,
                                EpdFontFamily::BOLD);
    if (focused(Stop::Series)) OrbitInkUi::drawFocus(renderer, line);
  }
  char available[96];
  formatState(available, sizeof(available));
  small(seriesLine.empty() ? kStateStepAlone : kStateStep, available);
  // "0 %" for a book not opened yet.
  const float shown = completed ? 100.0f : std::max(0.0f, percent);
  small(kProgressStep, !remote && abandoned && !completed ? tr(STR_BOOK_ABANDONED) : tr(STR_HUB_PROGRESS));
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kColumnX, baseline - 17, kColumnW, 24}, baseline,
                       RecentBookProgress::formatPercent(shown).c_str(), Align::End, EpdFontFamily::BOLD);
  OrbitInkUi::drawProgress(renderer, Rect{kColumnX, baseline + kTrackStep, kColumnW, kTrack},
                           static_cast<int>(shown * 10.0f + 0.5f));

  // Start, resume or read again; for a book not on the card, download and read or download only.
  OrbitInkUi::drawButton(renderer, primaryRect(), primaryLabel(), true, focused(Stop::Primary),
                         remote ? &ORBITINK_SMALL_ICON(download) : &ORBITINK_SMALL_ICON(arrow_right), true);
  if (remote)
    OrbitInkUi::drawButton(renderer, downloadOnlyRect(), tr(STR_SHEET_DOWNLOAD_ONLY), false,
                           focused(Stop::DownloadOnly));
}
#endif

void BookSheetActivity::drawSynopsis(const int top) const {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
#if ORBITINK_UI_DENSITY_HIGH
  if (summary.empty()) {
    constexpr int kTextBase = 52, kNoticeHeight = 85;
    OrbitInkUi::drawText(renderer, OrbitInkType::body(), Rect{kMargin, top, width, kNoticeHeight}, top + kTextBase,
                         tr(STR_SHEET_NO_SUMMARY));
    OrbitInkUi::drawRule(renderer, kMargin, top + kNoticeHeight - kRule, width);
    return;
  }
  OrbitInkUi::drawRule(renderer, kMargin, top, width);
#endif
  OrbitInkUi::drawSectionLine(renderer, top + kSectionBase, tr(STR_SHEET_SYNOPSIS));
  const std::string flat = summary.empty() ? std::string(tr(STR_SHEET_NO_SUMMARY)) : synopsis_text::flat(summary);
  OrbitInkUi::drawWrapped(renderer, synopsisFont(flat),
                          Rect{kMargin, top + kSummaryFirstBaseline - r3(22), width, kSummaryLines * kSummaryStep},
                          top + kSummaryFirstBaseline, kSummaryStep, flat.c_str(), kSummaryLines);
}

Rect BookSheetActivity::synopsisLinkRect() const {
  return Rect{kMargin, blockTop[static_cast<int>(Block::SynopsisLink)] + kSummaryLinkOffset,
              renderer.getScreenWidth() - 2 * kMargin, kSummaryLinkHeight};
}

void BookSheetActivity::drawSynopsisLink() const {
  const Rect link = synopsisLinkRect();
  const int font = OrbitInkType::link();
  OrbitInkUi::drawArrowLink(renderer, font, link, OrbitInkUi::middleBaseline(renderer, font, link.y, link.height),
                            tr(STR_SHEET_FULL_SYNOPSIS), Align::Start, EpdFontFamily::BOLD);
  if (focused(Stop::FullSynopsis)) OrbitInkUi::drawFocus(renderer, link);
}

// "Reading": the time read, the time left and the start, separated by thin vertical rules.
int BookSheetActivity::drawStats(const int top) const {
  const int screenWidth = renderer.getScreenWidth();
  const int width = screenWidth - 2 * kMargin;
  OrbitInkUi::drawRule(renderer, kMargin, top, width);
  OrbitInkUi::drawSectionLine(renderer, top + kStatsBase, tr(STR_SHEET_READING_TIME));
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
  const char* labels[] = {tr(STR_STATS_READING_TIME), tr(STR_SHEET_TIME_LEFT), tr(STR_SHEET_STARTED)};
  const char* values[] = {reading, left, started};
  const int body = top + kRule;
#if ORBITINK_UI_DENSITY_HIGH
  // Two columns of large figures over their labels, then where the book is and its last sync.
  constexpr int kColumn = 355, kColumnInset = 27, kFirst = 57, kStep = 102, kValueBase = 34, kLabelBase = 75;
  constexpr int kColumnRule = 83, kFootBase = 277;
  for (int i = 0; i < 3; i++) {
    const bool second = i % 2 != 0;
    const int x = second ? kColumn + kColumnInset : kMargin;
    const int y = body + kFirst + i / 2 * kStep;
    const int w = (second ? kMargin + width : kColumn) - x;
    const int font = display_charset::fits(values[i]) ? OrbitInkType::figure() : OrbitInkType::strong();
    OrbitInkUi::drawText(renderer, font, Rect{x, y, w, 47}, y + kValueBase, values[i]);
    OrbitInkUi::drawText(renderer, OrbitInkType::meta(), Rect{x, y + 52, w, 31}, y + kLabelBase, labels[i]);
    if (second) renderer.fillRect(kColumn, y, 1, kColumnRule);
  }
  char state[96];
  formatState(state, sizeof(state));
  std::string foot = state;
  if (!syncLine.empty()) foot += " \xC2\xB7 " + syncLine;
  OrbitInkUi::drawText(renderer, OrbitInkType::note(), Rect{kMargin, body + 254, width, 30}, body + kFootBase,
                       foot.c_str());
#else
  constexpr int kLabelBase = 68, kValueBase = 94, kColumnTop = 52, kColumnRule = 50, kColumnGap = 14;
  const int column = (width + 10) / 3;
  for (int i = 0; i < 3; i++) {
    const int ruleX = kMargin + i * column;
    const int x = ruleX + (i == 0 ? 0 : kColumnGap);
    const int w = column - (i == 0 ? kColumnGap : 2 * kColumnGap) + (i == 2 ? kColumnGap : 0);
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{x, body + kLabelBase - 17, w, 24}, body + kLabelBase, labels[i]);
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{x, body + kValueBase - 23, w, 30}, body + kValueBase, values[i],
                         Align::Start, EpdFontFamily::BOLD);
    if (i > 0) renderer.fillRect(ruleX, body + kColumnTop, 1, kColumnRule);
  }
  if (!syncLine.empty())
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, body + kStatsHeight, width, kStatsFoot},
                         body + kStatsHeight + 17, syncLine.c_str());
#endif
  return body + kStatsHeight;
}

// "In the series": the section line with the way to all its volumes, then the next one as a
// book row.
void BookSheetActivity::drawNext(const int top) const {
#if ORBITINK_UI_DENSITY_HIGH
  OrbitInkUi::drawRule(renderer, kMargin, top, renderer.getScreenWidth() - 2 * kMargin);
#endif
  OrbitInkUi::drawSectionLine(renderer, top + kNextBase, tr(STR_SHEET_IN_SERIES), tr(STR_SHEET_ALL_VOLUMES));
  const int rowTop = top + kNextRowOffset;
  const OrbitInkUi::BookRowRects rects = OrbitInkUi::bookRowRects(renderer, rowTop, kNextRow);
  if (!drawCoverFile(renderer, nextThumb, rects.cover.x, rects.cover.y, rects.cover.width, rects.cover.height)) {
    OrbitInkUi::drawMissingCover(renderer, rects.cover);
  }
  OrbitInkUi::drawBookRow(renderer, rowTop, kNextRow, nextTitle.c_str(), nextVolume.c_str(), nextPercent.c_str(),
                          &ORBITINK_SMALL_ICON(play), focused(Stop::NextRead));
  if (focused(Stop::NextDetail)) OrbitInkUi::drawFocus(renderer, rects.detail);
}

// The scroll rail (as in Settings): 2 px at x 535, a thumb for the shown page.
void BookSheetActivity::renderFullSynopsis() {
  OrbitInkUi::drawHeader(renderer, tr(STR_SHEET_SYNOPSIS), true);
  const int width = renderer.getScreenWidth() - 2 * kMargin;
#if ORBITINK_UI_DENSITY_HIGH
  const int heading = display_charset::fits(title.c_str()) ? uiFont(UiFace::Title660, 46, -20)
                                                           : renderer.filenameFontId(OrbitInkType::strong());
#else
  const int heading = display_charset::fits(title.c_str()) ? TITLE_FONT_ID : renderer.filenameFontId(UI_12_FONT_ID);
#endif
  OrbitInkUi::drawText(renderer, heading, Rect{kMargin, kFullTitleBaseline - r3(24), width, r3(35)}, kFullTitleBaseline,
                       title.c_str(), Align::Start, EpdFontFamily::BOLD);
  const int first = synopsisPage * kFullLines;
  const int count = std::min(kFullLines, static_cast<int>(synopsisLines.size()) - first);
  const int font = synopsisFont(summary);
  int halves = 2 * kFullFirstBaseline;
  for (int i = 0; i < count; i++) {
    const std::string& text = synopsisLines[first + i];
    if (text.empty()) {
      if (i > 0) halves += 2 * kFullGap;
      continue;
    }
    const int baseline = halves / 2;
    OrbitInkUi::drawText(renderer, font, Rect{kMargin, baseline - r3(22), width, r3(30)}, baseline, text.c_str());
    halves += kFullStep;
  }
}

void BookSheetActivity::render(RenderLock&&) {
  renderer.clearScreen();
  OrbitInkUi::drawStatusBand(renderer);
  if (fullSynopsis) {
    renderFullSynopsis();
  } else {
#if ORBITINK_UI_DENSITY_HIGH
    // The book's title is the page's: only the way back and "…" above the cover.
    constexpr int kBackMiddle = 94, kBackTextX = 75, kMoreX = 591;
    const freeink::Icon& chevron = ORBITINK_LINK_ICON(chevron_left);
    drawLucideIcon(renderer, chevron, kMargin, kBackMiddle - chevron.h / 2);
    const int font = OrbitInkType::link();
    OrbitInkUi::drawText(renderer, font, Rect{kBackTextX, kBackMiddle - 32, r3(200), 64},
                         OrbitInkUi::middleBaseline(renderer, font, kBackMiddle - 32, 64), tr(STR_BACK));
    if (origin != Origin::Catalog)
      drawLucideIcon(renderer, ORBITINK_ICON(more), kMoreX, kBackMiddle - ORBITINK_ICON(more).h / 2);
#else
    OrbitInkUi::drawHeader(renderer, tr(STR_SHEET_TITLE), true,
                           origin != Origin::Catalog ? &ORBITINK_ICON(more) : nullptr);
#endif
    if (page == 0) drawCard();
    const int synopsis = static_cast<int>(Block::Synopsis);
    const int stats = static_cast<int>(Block::Stats);
    const int next = static_cast<int>(Block::Next);
    if (blockPage[synopsis] == page) drawSynopsis(blockTop[synopsis]);
    if (blockPage[static_cast<int>(Block::SynopsisLink)] == page) drawSynopsisLink();
    if (blockPage[stats] == page) drawStats(blockTop[stats]);
    if (blockPage[next] == page) drawNext(blockTop[next]);
  }
  OrbitNavBar::draw(renderer,
                    origin == Origin::Catalog ? OrbitNavBar::Destination::Catalog : OrbitNavBar::Destination::Library);
  renderer.displayBuffer();
}
