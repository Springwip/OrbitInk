#include "StatisticsActivity.h"

#include <DisplayCharset.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "MappedInputManager.h"
#include "activities/ActivityManager.h"
#include "activities/home/BookSheetActivity.h"
#include "activities/home/RecentBookProgress.h"
#include "components/OrbitInkFormat.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkType.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/UiAppHelpers.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "fontIds.h"
#include "util/StatsPeriod.h"

namespace {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

// "My reading" (interface v10), native px on each reader.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kPeriodTop = 164, kPeriodHeight = 63;
constexpr int kChartTop = 423, kChartBox = 162, kAxisY = 551, kChartHeight = 96, kBarWidth = 48;
constexpr int kFigureGap = 10, kDayBase = 27, kDayDot = 4, kDayDotGap = 3, kMonthDayBase = kDayBase;
constexpr int kTotalsBase = 631, kTotalsFirst = 652, kTotalsRow = 102, kTotalValueBase = 34, kTotalLabelBase = 75;
constexpr int kRecentBase = 882, kDaysTop = 912, kDay = 19, kDaysNoteBase = 962;
constexpr int kGoalTop = 976, kGoalBase = 32, kGoalTrack = 39, kBookTop = 1030, kBookHeight = 76;
// Without a date the totals, the goal and the book come up under the notice.
constexpr int kNoDateShift = 230, kNoDateGoalShift = 363;
#else
constexpr int kPeriodTop = 113, kPeriodHeight = 51;
constexpr int kAxisY = 319, kChartHeight = 55, kBarWidth = 53;
constexpr int kFigureGap = 8, kDayBase = 19, kDayDot = 3, kDayDotGap = 2, kMonthDayBase = 22;
constexpr int kBookBase = 376, kBookTop = 389, kBookHeight = 74;
constexpr int kTotalsBase = 493, kTotalsFirst = 506, kTotalsRow = 54, kTotalValueBase = 22, kTotalLabelBase = 45;
constexpr int kGoalTop = 613, kGoalBase = 22, kGoalTrack = 26;
constexpr int kNoDateShift = 76, kNoDateGoalShift = kNoDateShift;
#endif

OrbitInkUi::Tabs periodTabs(const GfxRenderer& renderer, const int active) {
  static const char* labels[3];
  labels[0] = tr(STR_STATS_PERIOD_WEEK);
  labels[1] = tr(STR_STATS_PERIOD_MONTH);
  labels[2] = tr(STR_STATS_PERIOD_YEAR);
  return OrbitInkUi::Tabs{Rect{kMargin, kPeriodTop, renderer.getScreenWidth() - 2 * kMargin, kPeriodHeight}, labels, 3,
                          active, ORBITINK_UI_DENSITY_HIGH ? 28 : UI_12_FONT_ID};
}

bool inside(const Rect& rect, const int x, const int y) {
  return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

// R3 groups thousands with a space ("1 842") in both languages.
void formatCount(const uint32_t value, char* out, const size_t size) {
  char digits[12];
  const int length = snprintf(digits, sizeof(digits), "%lu", static_cast<unsigned long>(value));
  size_t used = 0;
  for (int i = 0; i < length && used + 4 < size; i++) {
    if (i > 0 && (length - i) % 3 == 0) {
      out[used++] = '\xC2';
      out[used++] = '\xA0';
    }
    out[used++] = digits[i];
  }
  out[used] = '\0';
}

}  // namespace

void StatisticsActivity::onEnter() {
  Activity::onEnter();
  period = Period::Week;
  recentPage = false;
  requestUpdate();
}

void StatisticsActivity::select(const Period next) {
  if (next == period) return;
  period = next;
  requestUpdate();
}

void StatisticsActivity::loop() {
  const auto back = [this] {
    if (!recentPage) {
      finish();
      return;
    }
    recentPage = false;
    requestUpdate();
  };
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    back();
    return;
  }
  constexpr int count = static_cast<int>(Period::Count);
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (handleNavTap(x, y)) return;
    if (inside(OrbitInkUi::headingBackRect(), x, y)) {
      back();
      return;
    }
    if (recentPage) return;
    if (inside(recentLinkRect(), x, y)) {
      recentPage = true;
      requestUpdate();
      return;
    }
    for (int i = 0; i < count; i++) {
      if (inside(OrbitInkUi::tabRect(renderer, periodTabs(renderer, static_cast<int>(period)), i), x, y))
        select(static_cast<Period>(i));
    }
    if (hasReading() && !data.currentPath.empty() && inside(currentBookRect(), x, y)) {
      activityManager.openBook(data.currentPath);
    }
    return;
  }
  if (recentPage) return;
  // The buttons step through the periods of the selector.
  buttonNavigator.onNextRelease(
      [&] { select(static_cast<Period>(ButtonNavigator::nextIndex(static_cast<int>(period), count))); });
  buttonNavigator.onPreviousRelease(
      [&] { select(static_cast<Period>(ButtonNavigator::previousIndex(static_cast<int>(period), count))); });
}

bool StatisticsActivity::handleNavTap(const int x, const int y) {
  if (y < OrbitNavBar::top(renderer)) return false;
  for (int i = 0; i < static_cast<int>(OrbitNavBar::Destination::Count); i++) {
    if (!inside(OrbitNavBar::cell(renderer, i), x, y)) continue;
    switch (static_cast<OrbitNavBar::Destination>(i)) {
      case OrbitNavBar::Destination::Home:
        finish();
        break;
      case OrbitNavBar::Destination::Library:
        activityManager.goToLibraryTab();
        break;
      case OrbitNavBar::Destination::Catalog:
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

bool StatisticsActivity::hasReading() const { return data.readingSeconds > 0 || data.pagesRead > 0; }

int StatisticsActivity::goalShift() const { return data.hasToday ? 0 : kNoDateGoalShift; }

Rect StatisticsActivity::currentBookRect() const {
  return Rect{kMargin, kBookTop - goalShift(), renderer.getScreenWidth() - 2 * kMargin, kBookHeight};
}

Rect StatisticsActivity::recentLinkRect() const {
#if ORBITINK_UI_DENSITY_HIGH
  return Rect{0, 0, 0, 0};  // the days are on the page itself
#else
  if (!data.hasToday || !hasReading()) return Rect{0, 0, 0, 0};
  const int half = renderer.getScreenWidth() / 2;
  return Rect{half, kTotalsBase - 34, half, kTotalsFirst - kTotalsBase + 34};
#endif
}

const char* StatisticsActivity::sourceLabel() const {
  return data.allReaders ? tr(STR_STATS_ON_ALL_READERS) : tr(STR_STATS_ON_READER);
}

void StatisticsActivity::drawChart(const int axis, const int height) const {
  // The period's bars: week Monday first, month day by day, year month by month, the current
  // one in ink and the others in a dark dither. Days after today and days without reading
  // have no bar; the highest one takes the chart's height.
  const uint32_t* values32 = nullptr;
  const uint16_t* values16 = nullptr;
  int bars = 0;
  int shown = 0;  // bars up to today
  switch (period) {
    case Period::Week:
      values16 = data.weekMinutes.data();
      bars = 7;
      shown = data.weekDaysSoFar;
      break;
    case Period::Month:
      values16 = data.monthMinutes.data();
      bars = std::max<int>(1, data.monthLength);
      shown = data.monthDaysSoFar;
      break;
    case Period::Year:
    case Period::Count:
      values32 = data.yearMinutes.data();
      bars = 12;
      shown = data.month;
      break;
  }
  const auto value = [&](const int i) -> uint32_t { return values32 ? values32[i] : values16[i]; };
  uint32_t highest = 0;
  for (int i = 0; i < shown && i < bars; i++) highest = std::max(highest, value(i));

  const int width = renderer.getScreenWidth() - 2 * kMargin;
  // A week's bars have the drawing's own width; a month's and a year's fill the same share.
  const int barWidth = period == Period::Week ? kBarWidth : std::max(2, width / bars * 53 / 72);
#if ORBITINK_UI_DENSITY_HIGH
  const int chartFont = OrbitInkType::status();
  constexpr int kChartFade = kChartBox * 2 / 5;  // white down to there
  OrbitInkUi::fadeSurface(renderer, Rect{kMargin, kChartTop + kChartFade, width, kChartBox - kChartFade}, 180, 0,
                          kSurfaceLight);
  OrbitInkUi::drawRule(renderer, kMargin, axis, width);
#else
  constexpr int chartFont = SMALL_FONT_ID;
#endif
  const char* weekInitials = tr(STR_HOME_WEEKDAY_INITIALS);
  const char* months = tr(STR_HOME_MONTHS_SHORT);
  // Columns set apart on the Metalio, except a month's thin ones.
  const int gap = ORBITINK_UI_DENSITY_HIGH && period != Period::Month ? 7 : 0;
  for (int i = 0; i < bars; i++) {
    const int left = kMargin + (width + gap) * i / bars;
    const int right = kMargin + (width + gap) * (i + 1) / bars - gap;
    const int centre = (left + right) / 2;
    const uint32_t minutes = i < shown ? value(i) : 0;
    if (minutes > 0) {
      const int barHeight =
          std::max(2, static_cast<int>((minutes * static_cast<uint32_t>(height) + highest / 2) / highest));
      const Rect bar{centre - barWidth / 2, axis - barHeight, barWidth, barHeight};
#if ORBITINK_UI_DENSITY_HIGH
      drawBar(bar, i == shown - 1);
#else
      renderer.fillRectDither(bar.x, bar.y, bar.width, bar.height, i == shown - 1 ? Color::Black : Color::DarkGray);
#endif
      // Each bar's own figure stands for a scale; a month has no room for its 31.
      if (period != Period::Month) {
        char figure[12];
        if (period == Period::Year && minutes >= 60) {
          snprintf(figure, sizeof(figure), "%lu h", static_cast<unsigned long>((minutes + 30) / 60u));
        } else {
          snprintf(figure, sizeof(figure), "%lu", static_cast<unsigned long>(minutes));
        }
        OrbitInkUi::drawText(renderer, chartFont, Rect{left - r3(6), bar.y - r3(24), right - left + 2 * r3(6), r3(24)},
                             bar.y - kFigureGap, figure, Align::Center);
      }
    }
    char label[12] = "";
    int labelBase = axis + kDayBase;
    if (period == Period::Week) {
      BookOrbitHomeText::copyInitial(weekInitials, i, label, sizeof(label));
    } else if (period == Period::Year) {
      char month[8];
      BookOrbitHomeText::copyToken(months, i, month, sizeof(month));
      BookOrbitHomeText::copyInitial(month, 0, label, sizeof(label));
    } else {
      // A dot under each day, and its number once a week: days 1, 8, 15, 22, 29.
      renderer.fillRect(centre - barWidth / 2 + (barWidth - kDayDot) / 2, axis + kDayDotGap, kDayDot, kDayDot);
      if (i % 7 == 0) snprintf(label, sizeof(label), "%d", i + 1);
      labelBase = axis + kMonthDayBase;
    }
    if (!label[0]) continue;
    OrbitInkUi::drawText(renderer, chartFont, Rect{centre - r3(20), axis, 2 * r3(20), r3(24)}, labelBase, label,
                         Align::Center);
  }
}

#if ORBITINK_UI_DENSITY_HIGH
// Grey, or black for the current one, its top corners rounded.
void StatisticsActivity::drawBar(const Rect& bar, const bool current) const {
  constexpr int kRadius = 2;
  const int radius = std::min({kRadius, bar.height, bar.width / 2});
  // The black and white fallback has a dot pattern in place of the grey.
  const Color fill = current || ORBITINK_UI_TONES ? Color::Black : Color::DarkGray;
  renderer.fillRoundedRect(bar.x, bar.y, bar.width, bar.height, radius, true, true, false, false, fill);
  if (!current) renderer.toneInk(bar.x, bar.y, bar.width, bar.height, kToneBar);
}
#endif

StatisticsActivity::Totals StatisticsActivity::periodTotals() const {
  Totals sum;
  const auto count = [&sum](const uint32_t minutes) {
    sum.minutes += minutes;
    if (minutes > 0) sum.readingDays++;
  };
  switch (period) {
    case Period::Week:
      for (int i = 0; i < data.weekDaysSoFar && i < 7; i++) count(data.weekMinutes[i]);
      sum.days = std::max<uint32_t>(1, data.weekDaysSoFar);
      break;
    case Period::Month:
      for (int i = 0; i < data.monthDaysSoFar && i < 31; i++) count(data.monthMinutes[i]);
      sum.days = std::max<uint32_t>(1, data.monthDaysSoFar);
      break;
    case Period::Year:
    case Period::Count:
      // The year keeps minutes per month, not per day: it counts the months with reading.
      for (const uint32_t minutes : data.yearMinutes) count(minutes);
      sum.days = std::max<uint32_t>(1, data.yearDaysSoFar);
      break;
  }
  return sum;
}

void StatisticsActivity::formatReadingDays(const uint32_t count, char* out, const size_t size) const {
  const bool months = period == Period::Year;
  if (count == 1)
    snprintf(out, size, "%s", months ? tr(STR_STATS_READING_MONTH_ONE) : tr(STR_STATS_READING_DAY_ONE));
  else
    snprintf(out, size, months ? tr(STR_STATS_READING_MONTHS_FORMAT) : tr(STR_STATS_READING_DAYS_FORMAT),
             static_cast<unsigned>(count));
}

void StatisticsActivity::drawPeriod() const {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  const Totals sum = periodTotals();
  char text[32];
  OrbitInkUi::formatDuration(sum.minutes, text, sizeof(text));
  char average[24];
  OrbitInkUi::formatDuration(StatsPeriod::averagePerDay(sum.minutes, sum.days), average, sizeof(average));
  char line[96];
#if ORBITINK_UI_DENSITY_HIGH
  // The period's name in small capitals, its total, then the average and the reading days.
  const char* names[] = {tr(STR_STATS_THIS_WEEK), tr(STR_STATS_THIS_MONTH), tr(STR_STATS_THIS_YEAR)};
  char kicker[40];
  BookOrbitHomeText::copyUppercase(names[static_cast<int>(period)], kicker, sizeof(kicker));
  OrbitInkUi::drawText(renderer, OrbitInkType::kicker(), Rect{kMargin, 244, width, 32}, 268, kicker);
  OrbitInkUi::drawText(renderer, uiFont(UiFace::Title660, 91, -47), Rect{kMargin, 270, width, 100}, 347, text);
  snprintf(line, sizeof(line), tr(STR_STATS_AVERAGE_FORMAT), average);
  OrbitInkUi::drawText(renderer, OrbitInkType::meta(), Rect{kMargin, 379, width, 36}, 403, line);
#else
  // At the left the period's total and where it was read; at the right the daily average over
  // the reading days (months for the year).
  constexpr int kTotalBase = 199, kNoteBase = 223, kAverageBase = 202;
  const int half = width / 2;
  OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID, Rect{kMargin, 166, half, 44}, kTotalBase, text, Align::Start,
                       EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, 205, half, 24}, kNoteBase, sourceLabel());
  char days[48];
  formatReadingDays(sum.readingDays, days, sizeof(days));
  snprintf(line, sizeof(line), tr(STR_STATS_PER_DAY_FORMAT), average);
  // One column against the margin, its two lines from the same left edge.
  const int column = std::max(renderer.getTextWidth(SMALL_FONT_ID, line), renderer.getTextWidth(SMALL_FONT_ID, days));
  const Rect aside{kMargin + width - column, 183, column, 44};
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, aside, kAverageBase, line);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, aside, kNoteBase, days);
#endif
  drawChart(kAxisY, kChartHeight);
}

void StatisticsActivity::drawCurrentBook() const {
  // The book being read, resumed by a touch anywhere on its row.
  if (data.currentPath.empty()) return;
  const Rect row = currentBookRect();
  const int right = row.x + row.width;
  const std::string percent = RecentBookProgress::formatPercent(data.currentPercent);
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int kTextX = 93, kLabelBase = 31, kBookTitleBase = 65;
  const auto& mark = ORBITINK_ICON(book);
  drawLucideIcon(renderer, mark, row.x, row.y + (row.height - mark.h) / 2);
  const int percentFont = OrbitInkType::strong();
  const int percentWidth = renderer.getTextWidth(percentFont, percent.c_str());
  const int textWidth = right - percentWidth - kLinkGap - kTextX;
  OrbitInkUi::drawText(renderer, OrbitInkType::rowLabel(), Rect{kTextX, row.y, textWidth, 40}, row.y + kLabelBase,
                       tr(STR_STATS_IN_PROGRESS));
  OrbitInkUi::drawText(renderer, OrbitInkType::meta(), Rect{kTextX, row.y + 38, textWidth, 34}, row.y + kBookTitleBase,
                       data.currentTitle.c_str());
  OrbitInkUi::drawText(renderer, percentFont, Rect{right - percentWidth, row.y, percentWidth, row.height},
                       OrbitInkUi::middleBaseline(renderer, percentFont, row.y, row.height), percent.c_str());
#else
  constexpr int kBookTitleBase = 36, kAuthorBase = 58, kPercentBase = 45;
  OrbitInkUi::drawSectionLine(renderer, kBookBase - goalShift(), tr(STR_STATS_IN_PROGRESS));
  const auto& chevron = ORBITINK_SMALL_ICON(chevron_right);
  drawLucideIcon(renderer, chevron, right - chevron.w, row.y + (row.height - chevron.h) / 2);
  const int percentWidth = renderer.getTextWidth(UI_12_FONT_ID, percent.c_str(), EpdFontFamily::BOLD);
  const int percentX = right - chevron.w - 12 - percentWidth;
  const int textWidth = percentX - 12 - row.x;
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{row.x, row.y, textWidth, 42}, row.y + kBookTitleBase,
                       data.currentTitle.c_str(), Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{row.x, row.y + 40, textWidth, 28}, row.y + kAuthorBase,
                       data.currentAuthor.c_str());
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{percentX, row.y, percentWidth, row.height}, row.y + kPercentBase,
                       percent.c_str(), Align::Start, EpdFontFamily::BOLD);
#endif
  OrbitInkUi::drawRule(renderer, row.x, row.y + row.height - 1, row.width);
}

void StatisticsActivity::drawTotals() const {
  // The stats keep totals, not totals per year, so the heading says "since the start".
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  const int shift = data.hasToday ? 0 : kNoDateShift;
  OrbitInkUi::drawSectionLine(renderer, kTotalsBase - shift, tr(STR_STATS_ALL_TIME_SECTION),
                              recentLinkRect().width > 0 ? tr(STR_STATS_RECENT) : nullptr);
  char duration[24];
  char finished[16];
  char pages[16];
  char streak[24];
  OrbitInkUi::formatDuration(data.readingSeconds / 60u, duration, sizeof(duration));
  formatCount(data.finishedBooks, finished, sizeof(finished));
  formatCount(data.pagesRead, pages, sizeof(pages));
  snprintf(streak, sizeof(streak),
           I18N.isSingular(data.bestStreak) ? tr(STR_STATS_DAY_FORMAT) : tr(STR_STATS_DAYS_FORMAT),
           static_cast<unsigned>(data.bestStreak));
  const char* values[] = {duration, finished, pages, streak};
  const char* labels[] = {
      tr(STR_STATS_READING_TIME),
      I18N.isSingular(data.finishedBooks) ? tr(STR_HOME_FINISHED_BOOK) : tr(STR_HOME_FINISHED_BOOKS),
      tr(STR_STATS_PAGES_COUNTED), tr(STR_STATS_BEST_STREAK)};
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int kColumn = 355, kColumnInset = 27, kRowRule = 83;
  const int valueFont = OrbitInkType::figure();
  const int labelFont = OrbitInkType::meta();
#else
  constexpr int kColumn = 282, kColumnInset = 15, kRowRule = 50;
  constexpr int valueFont = UI_12_FONT_ID, labelFont = SMALL_FONT_ID;
#endif
  for (int i = 0; i < 4; i++) {
    const bool second = i % 2 != 0;
    const int x = second ? kColumn + kColumnInset : kMargin;
    const int y = kTotalsFirst - shift + (i / 2) * kTotalsRow;
    const Rect box{x, y, (second ? kMargin + width : kColumn) - x, kTotalsRow};
    OrbitInkUi::drawText(renderer, valueFont, box, y + kTotalValueBase, values[i], Align::Start, EpdFontFamily::BOLD);
    OrbitInkUi::drawText(renderer, labelFont, box, y + kTotalLabelBase, labels[i]);
    if (second) {
      renderer.fillRect(kColumn, y, 1, kRowRule);
      if (ORBITINK_UI_DENSITY_HIGH) renderer.toneInk(kColumn, y, 1, kRowRule, OrbitInkTokens::kToneRule);
    }
  }
}

void StatisticsActivity::drawGoal() const {
  // The server's yearly goal.
  if (data.goalBooks <= 0) return;
  const int top = kGoalTop - goalShift();
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  char goal[24];
  snprintf(goal, sizeof(goal), "%ld / %d", static_cast<long>(data.goalCompleted), static_cast<int>(data.goalBooks));
#if ORBITINK_UI_DENSITY_HIGH
  const int labelFont = OrbitInkType::metaStrong();
  const int goalFont = uiFont(UiFace::Sans530, 26);
#else
  constexpr int labelFont = SMALL_FONT_ID, goalFont = SMALL_FONT_ID;
#endif
  const Rect line{kMargin, top, width, kGoalTrack};
  OrbitInkUi::drawText(renderer, labelFont, Rect{line.x, line.y, width - r3(90), line.height}, top + kGoalBase,
                       tr(STR_STATS_YEARLY_GOAL), Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, goalFont, line, top + kGoalBase, goal, Align::End);
  const long done = std::max(0L, static_cast<long>(data.goalCompleted));
  OrbitInkUi::drawProgress(renderer, Rect{kMargin, top + kGoalTrack, width, kTrack},
                           static_cast<int>(std::min(1000L, done * 1000 / data.goalBooks)));
}

// The last 28 days in squares, the oldest first, darker for the days with more reading.
void StatisticsActivity::drawRecentDays(const Rect& first, const int columns) const {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
#if !ORBITINK_UI_TONES
  static constexpr Color kLevels[] = {Color::White, Color::LightGray, Color::DarkGray, Color::Black};
#endif
  for (int i = 0; i < StatisticsData::RECENT_DAYS; i++) {
    const int x = first.x + (width - first.width) * (i % columns) / (columns - 1);
    const int y = first.y + (i / columns) * (first.height + 3);
    const uint8_t level = std::min<uint8_t>(data.recentLevels[i], 3);
#if ORBITINK_UI_TONES
    static constexpr int kDayLevels[] = {1, 4, 8, 12};
    constexpr int kDayOutline = 7;
    renderer.fillRect(x, y, first.width, first.height, true);
    renderer.toneInk(x, y, first.width, first.height, kDayOutline);
    renderer.toneInk(x + 1, y + 1, first.width - 2, first.height - 2, kDayLevels[level]);
#else
    if (level > 0) renderer.fillRectDither(x, y, first.width, first.height, kLevels[level]);
    renderer.drawRect(x, y, first.width, first.height, true);
#endif
  }
}

#if !ORBITINK_UI_DENSITY_HIGH
void StatisticsActivity::drawRecentPage() const {
  constexpr int kNoteBase = 129, kDaysTop = 142, kDay = 33, kHintTop = 211, kHintBase = 246, kHintStep = 20,
                kHintHeight = 74;
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  OrbitInkUi::drawHeader(renderer, tr(STR_STATS_RECENT), true);
  char line[96];
  snprintf(line, sizeof(line), "%s · %s", tr(STR_STATS_LAST_28), sourceLabel());
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, 111, width, 24}, kNoteBase, line);
  drawRecentDays(Rect{kMargin, kDaysTop, kDay, kDay}, StatisticsData::RECENT_DAYS / 2);
  OrbitInkUi::drawWrapped(renderer, SMALL_FONT_ID, Rect{kMargin, kHintTop, width, 50}, kHintBase, kHintStep,
                          tr(STR_STATS_RECENT_HINT), 2);
  OrbitInkUi::drawRule(renderer, kMargin, kHintTop + kHintHeight - 1, width);
}
#endif

void StatisticsActivity::render(RenderLock&&) {
  renderer.clearScreen();
  OrbitInkUi::drawStatusBand(renderer);
#if !ORBITINK_UI_DENSITY_HIGH
  if (recentPage) {
    drawRecentPage();
    OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Home);
    renderer.displayBuffer();
    return;
  }
#endif
  OrbitInkUi::drawHeader(renderer, tr(STR_STATS_MY_READING), true);
  OrbitInkUi::drawTabs(renderer, periodTabs(renderer, static_cast<int>(period)));
  if (hasReading()) {
    drawFigures();
  } else {
    constexpr int kEmptyTop = ORBITINK_UI_DENSITY_HIGH ? 275 : 190;
    OrbitInkUi::drawEmptyState(renderer, kEmptyTop, ORBITINK_LARGE_ICON(stats), tr(STR_STATS_NONE),
                               tr(STR_STATS_NONE_TEXT), nullptr);
  }
  OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Home);
  renderer.displayBuffer();
}

void StatisticsActivity::drawFigures() const {
  if (data.hasToday)
    drawPeriod();
  else
    drawNoDate();
  drawCurrentBook();
  drawTotals();
  drawGoal();
#if ORBITINK_UI_DENSITY_HIGH
  if (!data.hasToday) return;
  OrbitInkUi::drawSectionLine(renderer, kRecentBase, tr(STR_STATS_RECENT));
  drawRecentDays(Rect{kMargin, kDaysTop, kDay, kDay}, StatisticsData::RECENT_DAYS);
  OrbitInkUi::drawText(renderer, OrbitInkType::meta(),
                       Rect{kMargin, kDaysTop + kDay, renderer.getScreenWidth() - 2 * kMargin, 36}, kDaysNoteBase,
                       tr(STR_STATS_LAST_28));
#endif
}

// Without the date no period can be counted: say why instead of showing zeros.
void StatisticsActivity::drawNoDate() const {
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int kTop = 227, kHeight = 128, kTitleBase = 280, kTextBase = 323, kTextStep = 31, kLines = 1;
  const int titleFont = OrbitInkType::dialogTitle();
#else
  constexpr int kTop = 164, kHeight = 106, kTitleBase = 200, kTextBase = 231, kTextStep = 20, kLines = 2;
  constexpr int titleFont = TITLE_FONT_ID;
#endif
  const Rect box{kMargin, kTop, renderer.getScreenWidth() - 2 * kMargin, kHeight};
  OrbitInkUi::drawText(renderer, titleFont, box, kTitleBase, tr(STR_STATS_NO_DATE_TITLE), Align::Start,
                       EpdFontFamily::BOLD);
  OrbitInkUi::drawWrapped(renderer, OrbitInkType::meta(), box, kTextBase, kTextStep,
                          ORBITINK_UI_DENSITY_HIGH ? tr(STR_STATS_NO_DATE_SHORT) : tr(STR_STATS_NO_DATE), kLines);
  OrbitInkUi::drawRule(renderer, box.x, box.y + box.height - kRule, box.width);
}
