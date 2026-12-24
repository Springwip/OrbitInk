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
constexpr int kAxisY = 551, kChartHeight = 96;
constexpr int kTotalsTop = 603, kTotalsFirst = 652, kTotalsRow = 102, kTotalValueBase = 38, kTotalLabelBase = 77;
constexpr int kRecentTop = 854, kDaysTop = 912, kGoalTop = 976, kBookTop = 1030, kBookHeight = 76;
#else
constexpr int kPeriodTop = 113, kPeriodHeight = 51;
constexpr int kAxisY = 321, kChartHeight = 62;  // the highest bar
constexpr int kBookSection = 350, kBookTop = 389, kBookHeight = 74;
constexpr int kTotalsTop = 467, kTotalsFirst = 506, kTotalsRow = 53, kTotalValueBase = 21, kTotalLabelBase = 44;
constexpr int kGoalTop = 613;
#endif

Rect periodBar(const GfxRenderer& renderer) {
  return Rect{kMargin, kPeriodTop, renderer.getScreenWidth() - 2 * kMargin, kPeriodHeight};
}

bool inside(const Rect& rect, const int x, const int y) {
  return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

// R3 groups thousands with a space ("1 842") in both languages.
void formatCount(const uint32_t value, char* out, const size_t size) {
  char digits[12];
  const int length = snprintf(digits, sizeof(digits), "%lu", static_cast<unsigned long>(value));
  size_t used = 0;
  for (int i = 0; i < length && used + 2 < size; i++) {
    if (i > 0 && (length - i) % 3 == 0) out[used++] = ' ';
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
      if (inside(OrbitInkUi::tabRect(periodBar(renderer), i, count), x, y)) select(static_cast<Period>(i));
    }
    if (!data.currentPath.empty() && inside(currentBookRect(), x, y)) {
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

Rect StatisticsActivity::currentBookRect() const {
  return Rect{kMargin, kBookTop, renderer.getScreenWidth() - 2 * kMargin, kBookHeight};
}

Rect StatisticsActivity::recentLinkRect() const {
#if ORBITINK_UI_DENSITY_HIGH
  return Rect{0, 0, 0, 0};  // the days are on the page itself
#else
  if (!data.hasToday) return Rect{0, 0, 0, 0};
  const int half = renderer.getScreenWidth() / 2;
  return Rect{half, kTotalsTop - r3(8), half, kTotalsFirst - kTotalsTop + r3(8)};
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
  const int barWidth = std::max(2, width / bars * 53 / 72);
  const char* weekInitials = tr(STR_HOME_WEEKDAY_INITIALS);
  const char* months = tr(STR_HOME_MONTHS_SHORT);
  for (int i = 0; i < bars; i++) {
    const int left = kMargin + width * i / bars;
    const int right = kMargin + width * (i + 1) / bars;
    const int centre = (left + right) / 2;
    const uint32_t minutes = i < shown ? value(i) : 0;
    if (minutes > 0) {
      const int barHeight =
          std::max(2, static_cast<int>((minutes * static_cast<uint32_t>(height) + highest / 2) / highest));
      const Rect bar{centre - barWidth / 2, axis - barHeight, barWidth, barHeight};
      renderer.fillRectDither(bar.x, bar.y, bar.width, bar.height, i == shown - 1 ? Color::Black : Color::DarkGray);
      // Each bar's own figure stands for a scale; a month has no room for its 31.
      if (period != Period::Month) {
        char figure[12];
        if (period == Period::Year && minutes >= 60) {
          snprintf(figure, sizeof(figure), "%lu h", static_cast<unsigned long>((minutes + 30) / 60u));
        } else {
          snprintf(figure, sizeof(figure), "%lu", static_cast<unsigned long>(minutes));
        }
        OrbitInkUi::drawText(renderer, SMALL_FONT_ID,
                             Rect{left - r3(6), bar.y - r3(24), right - left + 2 * r3(6), r3(24)}, bar.y - r3(5),
                             figure, Align::Center);
      }
    }
    char label[8] = "";
    if (period == Period::Week) {
      BookOrbitHomeText::copyInitial(weekInitials, i, label, sizeof(label));
    } else if (period == Period::Year) {
      char month[8];
      BookOrbitHomeText::copyToken(months, i, month, sizeof(month));
      BookOrbitHomeText::copyInitial(month, 0, label, sizeof(label));
    } else if (i % 7 == 0) {
      snprintf(label, sizeof(label), "%d", i + 1);  // days 1, 8, 15, 22, 29
    }
    if (!label[0]) continue;
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{centre - r3(20), axis, 2 * r3(20), r3(24)}, axis + r3(18), label,
                         Align::Center);
  }
}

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
  char days[48];
  formatReadingDays(sum.readingDays, days, sizeof(days));
  char line[96];
#if ORBITINK_UI_DENSITY_HIGH
  // The period's name in small capitals, its total, then the average and the reading days.
  const char* names[] = {tr(STR_STATS_THIS_WEEK), tr(STR_STATS_THIS_MONTH), tr(STR_STATS_THIS_YEAR)};
  char kicker[40];
  BookOrbitHomeText::copyUppercase(names[static_cast<int>(period)], kicker, sizeof(kicker));
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, 244, width, 32}, 268, kicker);
  OrbitInkUi::drawText(renderer, SERIF_DIGITS_FONT_ID, Rect{kMargin, 281, width, 90}, 354, text, Align::Start,
                       EpdFontFamily::BOLD);
  snprintf(line, sizeof(line), tr(STR_STATS_AVERAGE_FORMAT), average);
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{kMargin, 379, width, 36}, 404, line);
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{kMargin, 379, width, 36}, 404, days, Align::End);
#else
  // At the left the period's total; at the right the daily average over the reading days
  // (months for the year).
  const int half = width / 2;
  OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID, Rect{kMargin, 166, half, 44}, 200, text, Align::Start,
                       EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, 205, half, 24}, 223, sourceLabel());
  snprintf(line, sizeof(line), tr(STR_STATS_PER_DAY_FORMAT), average);
  const Rect aside{kMargin + half, 183, width - half, 44};
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, aside, 202, line, Align::End);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, aside, 223, days, Align::End);
#endif
  drawChart(kAxisY, kChartHeight);
}

void StatisticsActivity::drawCurrentBook() const {
  // The book being read, resumed by a touch anywhere on its row.
  if (data.currentPath.empty()) return;
  const Rect row = currentBookRect();
  const int right = row.x + row.width;
  const std::string percent = RecentBookProgress::formatPercent(data.currentPercent);
  const int titleFont = renderer.filenameFontId(UI_12_FONT_ID);
  const int percentWidth = renderer.getTextWidth(UI_12_FONT_ID, percent.c_str(), EpdFontFamily::BOLD);
#if ORBITINK_UI_DENSITY_HIGH
  const auto& mark = ORBITINK_ICON(book);
  drawLucideIcon(renderer, mark, row.x, row.y + (row.height - mark.h) / 2);
  const int textX = 93;
  const int percentX = right - percentWidth;
  const int textWidth = percentX - r3(12) - textX;
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{textX, row.y, textWidth, 40}, row.y + 31,
                       tr(STR_STATS_IN_PROGRESS), Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, renderer.filenameFontId(UI_10_FONT_ID), Rect{textX, row.y + 38, textWidth, 34},
                       row.y + 65, data.currentTitle.c_str());
#else
  OrbitInkUi::drawRule(renderer, kMargin, kBookSection - 4, row.width);
  OrbitInkUi::drawSectionLine(renderer, kBookSection, tr(STR_STATS_IN_PROGRESS));
  const auto& chevron = ORBITINK_SMALL_ICON(chevron_right);
  drawLucideIcon(renderer, chevron, right - chevron.w, row.y + (row.height - chevron.h) / 2);
  const int percentX = right - chevron.w - r3(12) - percentWidth;
  const int textWidth = percentX - r3(12) - row.x;
  OrbitInkUi::drawText(renderer, titleFont, Rect{row.x, row.y, textWidth, 42}, row.y + 35, data.currentTitle.c_str(),
                       Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, renderer.filenameFontId(SMALL_FONT_ID), Rect{row.x, row.y + 40, textWidth, 28},
                       row.y + 59, data.currentAuthor.c_str());
#endif
  const int middle = row.y + (row.height + renderer.getFontAscenderSize(titleFont) * 3 / 4) / 2;
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{percentX, row.y, percentWidth + 2, row.height}, middle,
                       percent.c_str(), Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawRule(renderer, row.x, row.y + row.height - 1, row.width);
}

void StatisticsActivity::drawTotals(const int top) const {
  // The stats keep totals, not totals per year, so the heading says "since the start".
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  OrbitInkUi::drawSectionLine(renderer, top, tr(STR_STATS_ALL_TIME_SECTION),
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
  constexpr int kValueFont = DISPLAY_FONT_ID, kLabelFont = UI_10_FONT_ID;
#else
  constexpr int kValueFont = UI_12_FONT_ID, kLabelFont = SMALL_FONT_ID;
#endif
  const int half = width / 2;
  for (int i = 0; i < 4; i++) {
    const int x = kMargin + (i % 2) * (half + r3(20));
    const int y = kTotalsFirst + (i / 2) * kTotalsRow;
    const Rect box{x, y, half - r3(20), kTotalsRow};
    OrbitInkUi::drawText(renderer, kValueFont, box, y + kTotalValueBase, values[i], Align::Start, EpdFontFamily::BOLD);
    OrbitInkUi::drawText(renderer, kLabelFont, box, y + kTotalLabelBase, labels[i]);
    if (i % 2) renderer.fillRect(kMargin + half + r3(7), y, 1, kTotalLabelBase + r3(6));
  }
}

void StatisticsActivity::drawGoal(const int top) const {
  // The server's yearly goal.
  if (data.goalBooks <= 0) return;
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  char goal[24];
  snprintf(goal, sizeof(goal), "%ld / %d", static_cast<long>(data.goalCompleted), static_cast<int>(data.goalBooks));
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int kFont = UI_10_FONT_ID, kBase = 33, kBar = 41;
#else
  constexpr int kFont = SMALL_FONT_ID, kBase = 21, kBar = 28;
#endif
  const Rect line{kMargin, top, width, kBar};
  OrbitInkUi::drawText(renderer, kFont, Rect{line.x, line.y, width - r3(90), line.height}, top + kBase,
                       tr(STR_STATS_YEARLY_GOAL), Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, kFont, line, top + kBase, goal, Align::End);
  const long done = std::max(0L, static_cast<long>(data.goalCompleted));
  OrbitInkUi::drawProgress(renderer, Rect{kMargin, top + kBar, width, kTrack},
                           static_cast<int>(std::min(1000L, done * 1000 / data.goalBooks)));
}

// The last 28 days in squares, the oldest first, darker for the days with more reading.
void StatisticsActivity::drawRecentDays(const Rect& first, const int pitch, const int columns) const {
  static constexpr Color kLevels[] = {Color::White, Color::LightGray, Color::DarkGray, Color::Black};
  for (int i = 0; i < StatisticsData::RECENT_DAYS; i++) {
    const int x = first.x + (i % columns) * pitch;
    const int y = first.y + (i / columns) * pitch;
    const uint8_t level = std::min<uint8_t>(data.recentLevels[i], 3);
    if (level > 0) renderer.fillRectDither(x, y, first.width, first.height, kLevels[level]);
    renderer.drawRect(x, y, first.width, first.height, true);
  }
}

void StatisticsActivity::drawRecentPage() const {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  OrbitInkUi::drawHeader(renderer, tr(STR_STATS_RECENT), true);
  char line[96];
  snprintf(line, sizeof(line), "%s · %s", tr(STR_STATS_LAST_28), sourceLabel());
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, r3(111), width, r3(24)}, r3(129), line);
  constexpr int columns = 14;
  const int gap = r3(3);
  const int cell = (width - (columns - 1) * gap) / columns;
  const int top = r3(142);
  drawRecentDays(Rect{kMargin, top, cell, cell}, cell + gap, columns);
  const int text = top + 2 * (cell + gap) + r3(12);
  OrbitInkUi::drawWrapped(renderer, SMALL_FONT_ID, Rect{kMargin, text, width, r3(50)}, text + r3(20), r3(21),
                          tr(STR_STATS_RECENT_HINT), 2);
  OrbitInkUi::drawRule(renderer, kMargin, text + r3(56), width);
}

void StatisticsActivity::render(RenderLock&&) {
  renderer.clearScreen();
  OrbitInkUi::drawStatusBand(renderer);
  if (recentPage) {
    drawRecentPage();
    OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Home);
    renderer.displayBuffer();
    return;
  }
  OrbitInkUi::drawHeader(renderer, tr(STR_STATS_MY_READING), true);
  const char* periods[] = {tr(STR_STATS_PERIOD_WEEK), tr(STR_STATS_PERIOD_MONTH), tr(STR_STATS_PERIOD_YEAR)};
  OrbitInkUi::drawTabs(renderer, periodBar(renderer), periods, 3, static_cast<int>(period));

  const int width = renderer.getScreenWidth() - 2 * kMargin;
  if (data.hasToday) {
    drawPeriod();
  } else {
    // Without the date no period can be counted: say why instead of showing zeros.
    OrbitInkUi::drawWrapped(renderer, UI_12_FONT_ID, Rect{kMargin, r3(190), width, r3(130)}, r3(214), r3(32),
                            tr(STR_STATS_NO_DATE), 4);
  }
  drawCurrentBook();
  drawTotals(kTotalsTop);
  drawGoal(kGoalTop);
#if ORBITINK_UI_DENSITY_HIGH
  if (data.hasToday) {
    OrbitInkUi::drawSectionLine(renderer, kRecentTop, tr(STR_STATS_RECENT));
    constexpr int cell = 19;
    drawRecentDays(Rect{kMargin, kDaysTop, cell, cell}, (width - cell) / (StatisticsData::RECENT_DAYS - 1),
                   StatisticsData::RECENT_DAYS);
    char line[96];
    snprintf(line, sizeof(line), "%s · %s", tr(STR_STATS_LAST_28), sourceLabel());
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{kMargin, kDaysTop + cell + 4, width, 36}, kDaysTop + cell + 31,
                         line);
  }
#endif
  OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Home);
  renderer.displayBuffer();
}
