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

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "RecentBooksStore.h"
#include "activities/ActivityManager.h"
#include "activities/home/RecentBookProgress.h"
#include "activities/reader/BookReadingStats.h"
#include "components/OrbitInkFormat.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UiAppHelpers.h"
#include "components/icons/orbitInkIcons.h"
#include "components/icons/orbitInkSmallIcons.h"
#include "fontIds.h"
#include "util/NextBookFinder.h"

namespace {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

// A4 reference px (the Metalio scales them with r3() and keeps the extra height for the
// summary): back arrow at 60, the cover 184 x 268 from 108 with the text column 22 to its
// right, the rule 20 under the cover, then the summary, the three figures and the next
// volume, the summary cut to leave them room above the bottom margin.
constexpr int kBackY = 60;
constexpr int kCoverTop = 108;
constexpr int kCoverWidth = 184;
constexpr int kCoverHeight = 268;
constexpr int kTallScreen = 900;
constexpr int kTallCoverWidth = 228;
constexpr int kTallCoverHeight = 332;
constexpr int kColumnGap = 22;
constexpr int kResumeHeight = 56;
constexpr int kSummaryStep = 25;
constexpr int kStatsHeight = 80;
constexpr int kNextHeight = 130;  // heading 40 + row 90
constexpr int kNextThumbWidth = 56;
constexpr int kNextThumbHeight = 80;

bool inside(const int x, const int y, const int left, const int top, const int width, const int height) {
  return x >= left && x < left + width && y >= top && y < top + height;
}

// The summary as plain text: dc:description often carries escaped HTML. Tags are dropped,
// paragraph ends become spaces, the common entities are read and whitespace collapses.
std::string plainSummary(const std::string& source) {
  std::string out;
  out.reserve(source.size());
  bool inTag = false;
  bool space = false;
  for (size_t i = 0; i < source.size(); ++i) {
    const char c = source[i];
    if (inTag) {
      if (c == '>') {
        inTag = false;
        space = true;
      }
      continue;
    }
    if (c == '<') {
      inTag = true;
      continue;
    }
    const char* replacement = nullptr;
    size_t skip = 0;
    if (c == '&') {
      static constexpr struct {
        const char* entity;
        const char* text;
      } kEntities[] = {{"&nbsp;", " "},
                       {"&amp;", "&"},
                       {"&quot;", "\""},
                       {"&#39;", "'"},
                       {"&apos;", "'"},
                       {"&lt;", "<"},
                       {"&gt;", ">"},
                       {"&rsquo;", "\xE2\x80\x99"},
                       {"&laquo;", "\xC2\xAB"},
                       {"&raquo;", "\xC2\xBB"},
                       {"&hellip;", "\xE2\x80\xA6"}};
      for (const auto& entry : kEntities) {
        const size_t length = strlen(entry.entity);
        if (source.compare(i, length, entry.entity) == 0) {
          replacement = entry.text;
          skip = length - 1;
          break;
        }
      }
    }
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || (replacement && replacement[0] == ' ')) {
      space = true;
      i += skip;
      continue;
    }
    if (space && !out.empty()) out.push_back(' ');
    space = false;
    if (replacement) {
      out.append(replacement);
      i += skip;
    } else {
      out.push_back(c);
    }
  }
  return out;
}

const StrId kMonths[] = {StrId::STR_MONTH_JAN_SHORT, StrId::STR_MONTH_FEB_SHORT, StrId::STR_MONTH_MAR_SHORT,
                         StrId::STR_MONTH_APR_SHORT, StrId::STR_MONTH_MAY_SHORT, StrId::STR_MONTH_JUN_SHORT,
                         StrId::STR_MONTH_JUL_SHORT, StrId::STR_MONTH_AUG_SHORT, StrId::STR_MONTH_SEP_SHORT,
                         StrId::STR_MONTH_OCT_SHORT, StrId::STR_MONTH_NOV_SHORT, StrId::STR_MONTH_DEC_SHORT};
}  // namespace

bool BookSheetActivity::supports(const std::string& path) { return FsHelpers::hasEpubExtension(path); }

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
  if (bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() > 0 && bitmap.getHeight() > 0)
    drawn = renderer.drawBitmap(bitmap, x, y, width, height);
  file.close();
  return drawn;
}

// The Metalio's taller screen (981 reference px high against 768) takes a larger cover.
int BookSheetActivity::coverWidth() const {
  return r3Span(24, renderer.getScreenHeight() >= r3(kTallScreen) ? kTallCoverWidth : kCoverWidth);
}
int BookSheetActivity::coverHeight() const {
  return r3Span(kCoverTop, renderer.getScreenHeight() >= r3(kTallScreen) ? kTallCoverHeight : kCoverHeight);
}

void BookSheetActivity::onEnter() {
  Activity::onEnter();
  load();
  requestUpdate();
}

void BookSheetActivity::load() {
  title.clear();
  author.clear();
  summary.clear();
  volumeLine.clear();
  nextPath.clear();
  nextTitle.clear();
  nextVolume.clear();
  nextThumb.clear();
  thumbPath.clear();
  percent = -1.0f;
  statsShown = false;
  completed = false;
  readingSeconds = 0;
  timeLeftSeconds = 0;
  timeLeftKnown = false;
  startDay = 0;
  startMonth = 0;
  focus = Focus::Resume;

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
  summary = plainSummary(description);

  // The cover at the sheet's size, prepared in the book's cache like the Library grid's.
  const int width = coverWidth();
  const int height = coverHeight();
  thumbPath = epub.getThumbBmpPath(width, height);
  if (!Storage.exists(thumbPath.c_str()) && !Storage.exists(Epub::thumbFailurePath(thumbPath).c_str())) {
    if (!epub.load(true, true, Epub::XLocationLoadMode::Skip) ||
        !epub.generateThumbBmp(width, height, &renderer, SETTINGS.getReaderFontId())) {
      LOG_INF("SHEET", "No cover for %s", path.c_str());
    }
  }

  RecentBook book;
  book.path = path;
  book.cachePath = cachePath;
  percent = RecentBookProgress::loadCachedEpubPercent(book);

  if (SETTINGS.shouldTrackReadingStats()) {
    const BookReadingStats stats = BookReadingStats::load(cachePath);
    statsShown = true;
    completed = stats.isCompleted;
    readingSeconds = stats.totalReadingSeconds;
    if (!completed && RecentBookProgress::hasPercent(percent))
      timeLeftKnown = stats.estimatedTimeLeft(percent, timeLeftSeconds) && timeLeftSeconds > 0;
    if (stats.startDate.isValid()) {
      startDay = stats.startDate.day;
      startMonth = stats.startDate.month;
    }
  }

  NextBookFinder::SeriesPlace place;
  const bool indexed = NextBookFinder::findSeriesPlace(path, place);
  if (!indexed && !epubSeries.empty()) {
    // Not in the Library index yet (the Library was never opened since the book arrived):
    // the EPUB's own series and volume, without the next one.
    char line[160];
    if (!epubVolume.empty() && epubVolume.size() < 12) {
      // calibre writes "1.0": the volume as the Library shows it.
      const auto dot = epubVolume.find('.');
      if (dot != std::string::npos && epubVolume.find_first_not_of('0', dot + 1) == std::string::npos)
        epubVolume.resize(dot);
      snprintf(line, sizeof(line), tr(STR_SHEET_VOLUME_SERIES_FORMAT), epubVolume.c_str(), epubSeries.c_str());
      volumeLine = line;
    } else {
      volumeLine = epubSeries;
    }
  }
  if (indexed && !place.series.empty()) {
    char number[16];
    char line[160];
    if (NextBookFinder::formatSeriesPosition(place.position, number, sizeof(number))) {
      snprintf(line, sizeof(line), tr(STR_SHEET_VOLUME_SERIES_FORMAT), number, place.series.c_str());
      volumeLine = line;
    } else {
      volumeLine = place.series;
    }
    if (!place.nextPath.empty()) {
      nextPath = std::move(place.nextPath);
      nextTitle = std::move(place.nextTitle);
      if (NextBookFinder::formatSeriesPosition(place.nextPosition, number, sizeof(number))) {
        snprintf(line, sizeof(line), tr(STR_LIBRARY_VOLUME_FORMAT), number);
        nextVolume = line;
      }
      nextThumb = smallCover(renderer, nextPath, r3Span(24, kNextThumbWidth), r3Span(24, kNextThumbHeight));
    }
  }
}

void BookSheetActivity::openReader() {
  // Replaces the whole stack (the Library under the sheet too), as opening a book did.
  activityManager.goToReader(path);
}

void BookSheetActivity::openNext() {
  if (nextPath.empty()) return;
  path = nextPath;
  load();
  requestUpdate();
}

void BookSheetActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (focus == Focus::Next && !nextPath.empty()) {
      openNext();
    } else {
      openReader();
    }
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    const int screenWidth = renderer.getScreenWidth();
    if (inside(x, y, 0, kStatusBand, r3(100), r3(kCoverTop) - kStatusBand)) {
      finish();
      return;
    }
    // The cover and the whole text column above the rule resume, as the button does.
    if (inside(x, y, 0, r3(kCoverTop), screenWidth, resumeBottom - r3(kCoverTop))) {
      openReader();
      return;
    }
    if (nextTop >= 0 && y >= nextTop && y < nextBottom) openNext();
    return;
  }
  if (nextPath.empty()) return;
  const auto toggle = [this] {
    focus = focus == Focus::Resume ? Focus::Next : Focus::Resume;
    requestUpdate();
  };
  buttonNavigator.onNextRelease(toggle);
  buttonNavigator.onPreviousRelease(toggle);
}

bool BookSheetActivity::drawCover(const std::string& thumb, const int x, const int y, const int width,
                                  const int height) const {
  return drawCoverFile(renderer, thumb, x, y, width, height);
}

// Reading / Time left / Started, between rules, separated by thin vertical rules.
int BookSheetActivity::drawStats(const int top) const {
  const int screenWidth = renderer.getScreenWidth();
  const int width = screenWidth - 2 * kMargin;
  const int column = width / 3;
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
  for (int i = 0; i < 3; i++) {
    const int x = kMargin + i * column + (i == 0 ? 0 : r3(14));
    const int w = column - (i == 0 ? r3(14) : r3(28));
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{x, top + r3(8), w, r3(26)}, top + r3(30), labels[i]);
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{x, top + r3(36), w, r3(34)}, top + r3(62), values[i]);
    if (i > 0) renderer.fillRect(kMargin + i * column, top + r3(12), 1, r3(58));
  }
  OrbitInkUi::drawRule(renderer, kMargin, top + r3(kStatsHeight) - kRule, width);
  return top + r3(kStatsHeight);
}

// "In the series": the heading, then the next volume's row with its thumbnail and chevron.
void BookSheetActivity::drawNext(const int top) const {
  const int screenWidth = renderer.getScreenWidth();
  const int width = screenWidth - 2 * kMargin;
  // The section's heading in the UI's bold: the serif is the book title's alone here.
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{kMargin, top, width, r3(40)}, top + r3(30),
                       tr(STR_SHEET_IN_SERIES), Align::Start, EpdFontFamily::BOLD);
  const int rowTop = top + r3(40);
  const int thumbWidth = r3Span(24, kNextThumbWidth);
  const int thumbHeight = r3Span(24, kNextThumbHeight);
  const int thumbY = rowTop + r3(5);
  if (!drawCover(nextThumb, kMargin, thumbY, thumbWidth, thumbHeight)) {
    renderer.drawRect(kMargin, thumbY, thumbWidth, thumbHeight, true);
    drawLucideIcon(renderer, ORBITINK_SMALL_ICON(bookmark),
                   kMargin + (thumbWidth - ORBITINK_SMALL_ICON(bookmark).w) / 2,
                   thumbY + (thumbHeight - ORBITINK_SMALL_ICON(bookmark).h) / 2);
  }
  const int textX = kMargin + thumbWidth + r3(18);
  const int textWidth = screenWidth - kMargin - r3(32) - textX;
  int baseline = rowTop + r3(38);
  if (!nextVolume.empty()) {
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{textX, rowTop + r3(14), textWidth, r3(26)}, rowTop + r3(32),
                         nextVolume.c_str());
    baseline = rowTop + r3(60);
  }
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{textX, baseline - r3(26), textWidth, r3(34)}, baseline,
                       nextTitle.c_str());
  const auto& chevron = ORBITINK_SMALL_ICON(chevron_right);
  drawLucideIcon(renderer, chevron, screenWidth - kMargin - chevron.w, rowTop + (r3(90) - chevron.h) / 2);
  if (focus == Focus::Next) {
    renderer.drawRoundedRect(kMargin - r3(8), rowTop - r3(2), width + 2 * r3(8), r3(90) + r3(4), kFrame, kButtonRadius,
                             true);
  }
}

void BookSheetActivity::render(RenderLock&&) {
  renderer.clearScreen();
  OrbitInkUi::drawStatusBand(renderer);
  const int screenWidth = renderer.getScreenWidth();
  const int screenHeight = renderer.getScreenHeight();
  const int width = screenWidth - 2 * kMargin;

  drawLucideIcon(renderer, ORBITINK_ICON(back), kMargin, r3(kBackY));

  // Cover on the left, its frame when there is no picture.
  const int coverX = kMargin;
  const int coverY = r3(kCoverTop);
  const int coverW = coverWidth();
  const int coverH = coverHeight();
  if (!drawCover(thumbPath, coverX, coverY, coverW, coverH)) {
    renderer.drawRect(coverX, coverY, coverW, coverH, true);
    OrbitInkUi::drawWrapped(renderer, UI_12_FONT_ID, Rect{coverX + r3(12), coverY, coverW - r3(24), coverH},
                            coverY + coverH / 2, r3(30), title.c_str(), 3, Align::Center, EpdFontFamily::BOLD);
  }

  // The text column: the title in the serif (UI bold for a script it lacks), the author,
  // volume and series, the percentage over its track, and "Resume" at the cover's foot.
  const int columnX = coverX + coverW + r3(kColumnGap);
  const int columnW = screenWidth - kMargin - columnX;
  const bool serif = display_charset::fits(title.c_str());
  const int titleFont = serif ? SERIF_FONT_ID : TITLE_FONT_ID;
  const int titleStep = serif ? r3(38) : r3(32);
  int y = coverY + r3(32);
  const int titleLines = OrbitInkUi::drawWrapped(renderer, titleFont, Rect{columnX, coverY, columnW, 3 * titleStep}, y,
                                                 titleStep, title.c_str(), 3, Align::Start, EpdFontFamily::BOLD);
  y += (std::max(1, titleLines) - 1) * titleStep + r3(32);
  if (!author.empty()) {
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{columnX, y - r3(26), columnW, r3(34)}, y, author.c_str());
    y += r3(28);
  }
  if (!volumeLine.empty()) {
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{columnX, y - r3(22), columnW, r3(30)}, y, volumeLine.c_str());
    y += r3(28);
  }
  resumeBottom = coverY + coverH;
  resumeTop = resumeBottom - r3(kResumeHeight);
  if (RecentBookProgress::hasPercent(percent) && percent > 0.0f) {
    const int trackY = std::min(y + r3(16), resumeTop - r3(24));
    const std::string label = RecentBookProgress::formatPercent(percent);
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{columnX, trackY - r3(30), columnW, r3(28)}, trackY - r3(8),
                         label.c_str(), Align::Start, EpdFontFamily::BOLD);
    OrbitInkUi::drawProgress(renderer, Rect{columnX, trackY, columnW, kTrack},
                             static_cast<int>(percent * 10.0f + 0.5f));
  }
  const bool started = RecentBookProgress::hasPercent(percent) && percent > 0.0f;
  OrbitInkUi::drawButton(renderer, Rect{columnX, resumeTop, columnW, r3(kResumeHeight)},
                         started ? tr(STR_HOME_RESUME) : tr(STR_READ), true,
                         focus == Focus::Resume && !nextPath.empty());

  // Below the cover: the rule, then the summary, the figures and the next volume.
  const int ruleY = coverY + coverH + r3(20);
  OrbitInkUi::drawRule(renderer, kMargin, ruleY, width);
  // The summary in the room the figures and the next volume leave above the bottom
  // margin; they follow it, so a short summary leaves no hole.
  const int bottom = screenHeight - kMargin;
  nextTop = -1;
  nextBottom = -1;
  int reserved = 0;
  if (!nextPath.empty()) reserved += r3(kNextHeight) + r3(10);
  if (statsShown) reserved += r3(kStatsHeight);
  const int summaryTop = ruleY + kRule + r3(10);
  const int lines = (bottom - reserved - r3(12) - summaryTop) / r3(kSummaryStep);
  int top = summaryTop;
  if (lines > 0) {
    const char* text = summary.empty() ? tr(STR_SHEET_NO_SUMMARY) : summary.c_str();
    const int drawn =
        OrbitInkUi::drawWrapped(renderer, UI_10_FONT_ID, Rect{kMargin, summaryTop, width, lines * r3(kSummaryStep)},
                                summaryTop + r3(19), r3(kSummaryStep), text, lines);
    top = summaryTop + std::max(1, drawn) * r3(kSummaryStep) + r3(12);
  }
  if (statsShown) {
    OrbitInkUi::drawRule(renderer, kMargin, top, width);
    top = drawStats(top);
  }
  if (!nextPath.empty()) {
    top += r3(10);
    drawNext(top);
    nextTop = top + r3(40);
    nextBottom = top + r3(kNextHeight);
  }
  renderer.displayBuffer();
}
