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

// "My reading", A4 reference units (the Metalio scales them with r3() and gives its extra
// height to the chart).
constexpr int kPeriodTop = 113;      // the period tabs, 51 high
constexpr int kTotalBaseline = 204;  // the period's time in large figures, its label at 225
constexpr int kAxisY = 344;          // the chart's axis, its labels under it
constexpr int kChartHeight = 84;     // the highest bar
constexpr int kBookTop = 372;        // the book being read
constexpr int kSection = 38;         // a section line and the gap above it
constexpr int kTallExtra = 200;      // added to the chart on a tall screen
constexpr int kTotalsRow = 52;       // one line of all-time totals

Rect periodBar(const GfxRenderer& renderer) {
  return Rect{kMargin, r3(kPeriodTop), renderer.getScreenWidth() - 2 * kMargin, r3Span(kPeriodTop, 51)};
}

int chartExtra(const GfxRenderer& renderer) { return renderer.getScreenHeight() >= r3(900) ? kTallExtra : 0; }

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
  currentCover.clear();
  const Rect cover = OrbitInkUi::bookRowRects(renderer, 0).cover;
  if (!data.currentPath.empty())
    currentCover = BookSheetActivity::smallCover(renderer, data.currentPath, cover.width, cover.height);
  requestUpdate();
}

void StatisticsActivity::select(const Period next) {
  if (next == period) return;
  period = next;
  requestUpdate();
}

void StatisticsActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  constexpr int count = static_cast<int>(Period::Count);
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (handleNavTap(x, y)) return;
    if (inside(OrbitInkUi::headingBackRect(), x, y)) {
      finish();
      return;
    }
    for (int i = 0; i < count; i++) {
      if (inside(OrbitInkUi::tabRect(periodBar(renderer), i, count), x, y)) select(static_cast<Period>(i));
    }
    if (!data.currentPath.empty() && inside(OrbitInkUi::bookRowRects(renderer, bookRowTop()).action, x, y)) {
      activityManager.openBook(data.currentPath);
    }
    return;
  }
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

int StatisticsActivity::bookRowTop() const { return r3(kBookTop + chartExtra(renderer) + kSection); }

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

void StatisticsActivity::drawPeriod(const int extra) const {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  uint32_t total = 0;
  uint32_t days = 1;
  uint32_t readingDays = 0;
  const auto count = [&](const uint32_t minutes) {
    total += minutes;
    if (minutes > 0) readingDays++;
  };
  switch (period) {
    case Period::Week:
      for (int i = 0; i < data.weekDaysSoFar && i < 7; i++) count(data.weekMinutes[i]);
      days = std::max<uint32_t>(1, data.weekDaysSoFar);
      break;
    case Period::Month:
      for (int i = 0; i < data.monthDaysSoFar && i < 31; i++) count(data.monthMinutes[i]);
      days = std::max<uint32_t>(1, data.monthDaysSoFar);
      break;
    case Period::Year:
    case Period::Count:
      // The year keeps minutes per month, not per day: it counts the months with reading.
      for (const uint32_t minutes : data.yearMinutes) count(minutes);
      days = std::max<uint32_t>(1, data.yearDaysSoFar);
      break;
  }
  // At the left the period's total; at the right the daily average over the reading days
  // (months for the year).
  char text[32];
  OrbitInkUi::formatDuration(total, text, sizeof(text));
  const int half = width / 2;
  OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID, Rect{kMargin, r3(166), half, r3(44)}, r3(kTotalBaseline), text,
                       Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, r3(208), half, r3(24)}, r3(kTotalBaseline + 21),
                       tr(STR_STATS_READING_TIME));
  char average[24];
  OrbitInkUi::formatDuration(StatsPeriod::averagePerDay(total, days), average, sizeof(average));
  char line[48];
  snprintf(line, sizeof(line), tr(STR_STATS_PER_DAY_FORMAT), average);
  const Rect aside{kMargin + half, r3(183), width - half, r3(24)};
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, aside, r3(kTotalBaseline), line, Align::End);
  const bool months = period == Period::Year;
  if (readingDays == 1)
    snprintf(line, sizeof(line), "%s", months ? tr(STR_STATS_READING_MONTH_ONE) : tr(STR_STATS_READING_DAY_ONE));
  else
    snprintf(line, sizeof(line), months ? tr(STR_STATS_READING_MONTHS_FORMAT) : tr(STR_STATS_READING_DAYS_FORMAT),
             static_cast<unsigned>(readingDays));
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, aside, r3(kTotalBaseline + 21), line, Align::End);
  drawChart(r3(kAxisY + extra), r3(kChartHeight + extra));
}

void StatisticsActivity::drawTotals(const int top) const {
  // The stats keep totals, not totals per year, so the heading says "since the start".
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  OrbitInkUi::drawSectionLine(renderer, top + r3(4), tr(STR_STATS_ALL_TIME_SECTION));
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
  const int half = width / 2;
  for (int i = 0; i < 4; i++) {
    const int x = kMargin + (i % 2) * (half + r3(14));
    const int y = top + r3(kSection + (i / 2) * kTotalsRow);
    const Rect box{x, y, half - r3(14), r3(28)};
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, box, y + r3(22), values[i], Align::Start, EpdFontFamily::BOLD);
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, box, y + r3(43), labels[i]);
    if (i % 2) renderer.fillRect(kMargin + half, y + r3(2), kRule, r3(44));
  }
  // The server's yearly goal.
  if (data.goalBooks <= 0) return;
  const int y = top + r3(kSection + 2 * kTotalsRow);
  char goal[24];
  snprintf(goal, sizeof(goal), "%ld / %d", static_cast<long>(data.goalCompleted), static_cast<int>(data.goalBooks));
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, y, width - r3(90), r3(24)}, y + r3(17),
                       tr(STR_STATS_YEARLY_GOAL), Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, y, width, r3(24)}, y + r3(17), goal, Align::End);
  const long done = std::max(0L, static_cast<long>(data.goalCompleted));
  OrbitInkUi::drawProgress(renderer, Rect{kMargin, y + r3(25), width, kTrack},
                           static_cast<int>(std::min(1000L, done * 1000 / data.goalBooks)));
}

void StatisticsActivity::render(RenderLock&&) {
  renderer.clearScreen();
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeader(renderer, tr(STR_STATS_MY_READING), true);
  const char* periods[] = {tr(STR_STATS_PERIOD_WEEK), tr(STR_STATS_PERIOD_MONTH), tr(STR_STATS_PERIOD_YEAR)};
  OrbitInkUi::drawTabs(renderer, periodBar(renderer), periods, 3, static_cast<int>(period));

  const int width = renderer.getScreenWidth() - 2 * kMargin;
  const int extra = chartExtra(renderer);
  if (data.hasToday) {
    drawPeriod(extra);
  } else {
    // Without the date no period can be counted: say why instead of showing zeros.
    OrbitInkUi::drawWrapped(renderer, UI_12_FONT_ID, Rect{kMargin, r3(190), width, r3(160)}, r3(214), r3(32),
                            tr(STR_STATS_NO_DATE), 4);
  }

  // The book being read, resumed by its button, then the all-time totals.
  const int bookTop = r3(kBookTop + extra);
  OrbitInkUi::drawRule(renderer, kMargin, bookTop, width);
  int totalsTop = bookTop;
  if (!data.currentPath.empty()) {
    OrbitInkUi::drawSectionLine(renderer, bookTop + r3(4), tr(STR_STATS_IN_PROGRESS));
    const int top = bookRowTop();
    const Rect cover = OrbitInkUi::bookRowRects(renderer, top).cover;
    if (!BookSheetActivity::drawCoverFile(renderer, currentCover, cover.x, cover.y, cover.width, cover.height))
      OrbitInkUi::drawCoverPlaceholderFrame(renderer, cover);
    const std::string percent = RecentBookProgress::formatPercent(data.currentPercent);
    OrbitInkUi::drawBookRow(renderer, top, data.currentTitle.c_str(), data.currentAuthor.c_str(), percent.c_str(),
                            &ORBITINK_ICON(play));
    totalsTop = top + kBookRow;
  }
  drawTotals(totalsTop);
  OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Home);
  renderer.displayBuffer();
}
