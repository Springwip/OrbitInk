#include "StatisticsActivity.h"

#include <DisplayCharset.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "MappedInputManager.h"
#include "activities/home/BookSheetActivity.h"
#include "activities/home/RecentBookProgress.h"
#include "components/OrbitInkFormat.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UiAppHelpers.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "fontIds.h"
#include "util/StatsPeriod.h"

namespace {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

// "My reading", A4 reference units (the Metalio scales them with r3() and keeps the
// extra height at the bottom, where the annual goal goes).
constexpr int kStatsTitleBaseline = 142;  // the serif title, under the back arrow (62)
constexpr int kPeriodTop = 160;           // period menu row (160-212), rules above and below
constexpr int kPeriodBottom = 212;
constexpr int kTotalBaseline = 280;  // the period's time in large figures, its label at 306
constexpr int kAxisY = 432;          // chart axis, three grid lines 28 apart above it
constexpr int kGridStep = 28;
constexpr int kChartLeft = 70;  // plot area: x 70 to 528
constexpr int kChartRight = 528;
constexpr int kFiguresTop = 476;  // reading days | daily average, between rules

bool inside(const Rect& rect, const int x, const int y) {
  return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

// The smallest scale step whose three grid lines hold the highest bar: minutes for the
// week and month (R3 shows 30 / 60 / 90), hours for the year.
uint32_t scaleStep(const uint32_t highest, const bool hours) {
  static constexpr uint32_t kMinuteSteps[] = {10, 20, 30, 40, 60, 90, 120, 180, 240, 360, 480};
  static constexpr uint32_t kHourSteps[] = {1, 2, 5, 10, 20, 25, 50, 100, 200, 250, 500, 1000};
  if (hours) {
    for (const uint32_t step : kHourSteps) {
      if (step * 60u * 3u >= highest) return step * 60u;
    }
    return 1000u * 60u;
  }
  for (const uint32_t step : kMinuteSteps) {
    if (step * 3u >= highest) return step;
  }
  return 480u;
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

void stepLabel(const uint32_t minutes, const bool hours, char* out, const size_t size) {
  if (hours) {
    snprintf(out, size, "%lu h", static_cast<unsigned long>(minutes / 60u));
  } else {
    snprintf(out, size, "%lu", static_cast<unsigned long>(minutes));
  }
}
}  // namespace

void StatisticsActivity::onEnter() {
  Activity::onEnter();
  period = Period::Week;
  currentCover.clear();
  if (!data.currentPath.empty())
    currentCover = BookSheetActivity::smallCover(renderer, data.currentPath, r3Span(24, 44), r3Span(24, 62));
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
    if (inside(Rect{0, kStatusBand, r3(100), r3(100) - kStatusBand}, x, y)) {
      finish();
      return;
    }
    // The period selector: each third of the bar picks its period directly.
    if (inside(Rect{0, r3(kPeriodTop), renderer.getScreenWidth(), r3Span(kPeriodTop, kPeriodBottom - kPeriodTop)}, x,
               y)) {
      const int barWidth = renderer.getScreenWidth() - 2 * kMargin;
      const int index = std::clamp((x - kMargin) * count / std::max(1, barWidth), 0, count - 1);
      select(static_cast<Period>(index));
    }
    return;
  }
  // The buttons step through the periods of the selector.
  buttonNavigator.onNextRelease(
      [&] { select(static_cast<Period>(ButtonNavigator::nextIndex(static_cast<int>(period), count))); });
  buttonNavigator.onPreviousRelease(
      [&] { select(static_cast<Period>(ButtonNavigator::previousIndex(static_cast<int>(period), count))); });
}

void StatisticsActivity::drawChart(const int axisRef, const int gridStep, const int labelTop) const {
  // The period's bars: week Monday first, month day by day, year month by month. Days
  // after today and days without reading have no bar; the scale starts at zero.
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
  const bool hours = period == Period::Year;
  const uint32_t step = scaleStep(highest, hours);

  const int left = r3(kChartLeft);
  const int right = r3(kChartRight);
  const int axis = r3(axisRef);
  const int span = r3(axisRef) - r3(axisRef - 3 * gridStep);
  // Axis in ink, grid lines dotted (R3's light grey has no 1-bit equivalent).
  renderer.fillRect(left, axis, right - left, kRule);
  for (int line = 0; line <= 3; line++) {
    const int y = r3(axisRef - gridStep * line);
    if (line > 0) {
      for (int x = left; x < right; x += 4) renderer.fillRect(x, y, 2, 1);
    }
    char label[12];
    stepLabel(step * static_cast<uint32_t>(line), hours, label, sizeof(label));
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{r3(16), y - r3(11), r3Span(16, 48), r3Span(459, 23)}, y + r3(5),
                         label, Align::End);
  }

  const int pitch = (right - left) / bars;
  // R3's week: 38-wide bars every 64; the month and year keep that proportion.
  const int barWidth = std::max(2, pitch * 38 / 64);
  const char* weekInitials = tr(STR_HOME_WEEKDAY_INITIALS);
  const char* months = tr(STR_HOME_MONTHS_SHORT);
  for (int i = 0; i < bars; i++) {
    const int x = left + pitch * i + (pitch - barWidth) / 2;
    const uint32_t minutes = i < shown ? value(i) : 0;
    if (minutes > 0) {
      const int height = std::max(2, static_cast<int>(std::min<uint32_t>(
                                         span, (minutes * static_cast<uint32_t>(span) + step * 3 / 2) / (step * 3))));
      renderer.fillRect(x, axis - height, barWidth, height);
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
    const int centre = left + pitch * i + pitch / 2;
    const int labelWidth = std::max(pitch, r3(60));
    OrbitInkUi::drawText(renderer, period == Period::Month ? SMALL_FONT_ID : UI_10_FONT_ID,
                         Rect{centre - labelWidth / 2, r3(labelTop), labelWidth, r3Span(labelTop, 27)},
                         r3(labelTop + 19), label, Align::Center, EpdFontFamily::BOLD);
  }
}

void StatisticsActivity::drawCurrentBook(const int top) const {
  const int screenWidth = renderer.getScreenWidth();
  const int coverWidth = r3Span(24, 44);
  const int coverHeight = r3Span(24, 62);
  if (!BookSheetActivity::drawCoverFile(renderer, currentCover, kMargin, top, coverWidth, coverHeight))
    renderer.drawRect(kMargin, top, coverWidth, coverHeight, true);
  const int textX = kMargin + coverWidth + r3(16);
  const int textWidth = screenWidth - kMargin - textX;
  const bool known = RecentBookProgress::hasPercent(data.currentPercent);
  const int percentWidth = known ? r3(64) : 0;
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{textX, top, textWidth - percentWidth, r3(28)}, top + r3(20),
                       data.currentTitle.c_str(), Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{textX, top + r3(24), textWidth, r3(24)}, top + r3(42),
                       data.currentAuthor.c_str());
  if (known) {
    const std::string percent = RecentBookProgress::formatPercent(data.currentPercent);
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{screenWidth - kMargin - percentWidth, top, percentWidth, r3(28)},
                         top + r3(20), percent.c_str(), Align::End);
    OrbitInkUi::drawProgress(renderer, Rect{textX, top + r3(52), textWidth, kTrack},
                             static_cast<int>(data.currentPercent * 10.0f + 0.5f));
  }
}

void StatisticsActivity::render(RenderLock&&) {
  renderer.clearScreen();
  OrbitInkUi::drawStatusBand(renderer);
  const int screenWidth = renderer.getScreenWidth();
  const int width = screenWidth - 2 * kMargin;

  // Header (beta.4 mockup): the back arrow on its own line, the serif title, a rule.
  drawLucideIcon(renderer, ORBITINK_ICON(back), kMargin, r3(62));
  const char* title = tr(STR_STATS_MY_READING);
  const int titleFont = display_charset::fits(title) ? SERIF_FONT_ID : DISPLAY_FONT_ID;
  OrbitInkUi::drawText(renderer, titleFont, Rect{kMargin, r3(96), width, r3Span(96, 56)}, r3(kStatsTitleBaseline),
                       title, Align::Start, titleFont == SERIF_FONT_ID ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
  // The period selector (the maintainer's arbitration 4): one segmented bar, Week / Month / Year,
  // the active period in ink, as the Library tabs.
  {
    const StrId periods[] = {StrId::STR_STATS_PERIOD_WEEK, StrId::STR_STATS_PERIOD_MONTH, StrId::STR_STATS_PERIOD_YEAR};
    const Rect bar{kMargin, r3(kPeriodTop + 2), width, r3Span(kPeriodTop + 2, 48)};
    const int active = static_cast<int>(period);
    for (int i = 0; i < 3; i++) {
      const int left = bar.x + bar.width * i / 3;
      const int right = bar.x + bar.width * (i + 1) / 3;
      if (i == active)
        renderer.fillRoundedRect(left, bar.y, right - left, bar.height, kButtonRadius, i == 0, i == 2, i == 0, i == 2,
                                 Color::Black);
      else if (i > 0 && active != i - 1)
        renderer.fillRect(left - 1, bar.y, kRule, bar.height, true);
      OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{left + r3(5), bar.y, right - left - 2 * r3(5), bar.height},
                           bar.y + (bar.height + r3(16)) / 2, I18n::getInstance().get(periods[i]), Align::Center,
                           EpdFontFamily::BOLD, i != active);
    }
    renderer.drawRoundedRect(bar.x, bar.y, bar.width, bar.height, kFrame, kButtonRadius, true);
  }

  // The Metalio's taller screen gives the chart 120 more reference px.
  const int extra = renderer.getScreenHeight() >= r3(900) ? 120 : 0;
  int y = r3(kFiguresTop + extra);
  if (!data.hasToday) {
    // Without the date no period can be counted: say why instead of showing zeros.
    OrbitInkUi::drawWrapped(renderer, UI_12_FONT_ID, Rect{kMargin, r3(250), width, r3(160)}, r3(284), r3(34),
                            tr(STR_STATS_NO_DATE), 4, Align::Center);
  } else {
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
    char text[32];
    OrbitInkUi::formatDuration(total, text, sizeof(text));
    OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID, Rect{kMargin, r3(kTotalBaseline - 64), width, r3(76)},
                         r3(kTotalBaseline), text, Align::Center, EpdFontFamily::BOLD);
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{kMargin, r3(kTotalBaseline + 6), width, r3(28)},
                         r3(kTotalBaseline + 26), tr(STR_STATS_READING_TIME), Align::Center);
    drawChart(kAxisY + extra, kGridStep + extra / 3, kAxisY + extra + 8);

    // Reading days (months for the year) | daily average, between rules.
    OrbitInkUi::drawRule(renderer, kMargin, y, width);
    char average[24];
    OrbitInkUi::formatDuration(StatsPeriod::averagePerDay(total, days), average, sizeof(average));
    char left[48];
    char right[48];
    const bool months = period == Period::Year;
    if (readingDays == 1)
      snprintf(left, sizeof(left), "%s", months ? tr(STR_STATS_READING_MONTH_ONE) : tr(STR_STATS_READING_DAY_ONE));
    else
      snprintf(left, sizeof(left), months ? tr(STR_STATS_READING_MONTHS_FORMAT) : tr(STR_STATS_READING_DAYS_FORMAT),
               static_cast<unsigned>(readingDays));
    snprintf(right, sizeof(right), tr(STR_STATS_PER_DAY_FORMAT), average);
    const int half = width / 2;
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{kMargin, y, half - r3(8), r3(56)}, y + r3(37), left,
                         Align::Center);
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{kMargin + half + r3(8), y, half - r3(8), r3(56)}, y + r3(37),
                         right, Align::Center);
    renderer.fillRect(kMargin + half, y + r3(12), 1, r3(34));
    y += r3(58);
    OrbitInkUi::drawRule(renderer, kMargin, y, width);
  }

  // The book being read, then the all-time totals (the stats keep totals, not totals per
  // year, so the heading says "All time").
  y += r3(14);
  if (!data.currentPath.empty()) {
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{kMargin, y, width, r3(32)}, y + r3(24),
                         tr(STR_STATS_IN_PROGRESS), Align::Start, EpdFontFamily::BOLD);
    drawCurrentBook(y + r3(38));
    y += r3(38) + r3(62) + r3(14);
    OrbitInkUi::drawRule(renderer, kMargin, y, width);
    y += r3(14);
  }
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{kMargin, y, width, r3(32)}, y + r3(24),
                       tr(STR_STATS_ALL_TIME_SECTION), Align::Start, EpdFontFamily::BOLD);
  char finished[48];
  if (data.finishedBooks == 1)
    snprintf(finished, sizeof(finished), "%s", tr(STR_STATS_FINISHED_BOOK_ONE));
  else
    snprintf(finished, sizeof(finished), tr(STR_STATS_FINISHED_BOOKS_FORMAT),
             static_cast<unsigned long>(data.finishedBooks));
  char duration[24];
  OrbitInkUi::formatDuration(data.readingSeconds / 60u, duration, sizeof(duration));
  char hours[48];
  snprintf(hours, sizeof(hours), tr(STR_STATS_TIME_READ_FORMAT), duration);
  const int half = width / 2;
  const int totalsBaseline = y + r3(62);
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{kMargin, y + r3(36), half - r3(12), r3(34)}, totalsBaseline,
                       finished);
  renderer.fillRect(kMargin + half, y + r3(40), 1, r3(28));
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{kMargin + half + r3(16), y + r3(36), half - r3(16), r3(34)},
                       totalsBaseline, hours);
  y = totalsBaseline + r3(20);

  // The server's yearly goal, where the screen has room for it (the Metalio).
  if (data.goalBooks > 0 && y + r3(80) < renderer.getScreenHeight() - kMargin) {
    char goal[64];
    snprintf(goal, sizeof(goal), tr(STR_STATS_GOAL_NOTE_FORMAT), static_cast<long>(data.goalCompleted),
             static_cast<int>(data.goalBooks));
    y += r3(14);
    OrbitInkUi::drawRule(renderer, kMargin, y, width);
    drawLucideIcon(renderer, ORBITINK_ICON(goal), kMargin, y + r3(16));
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{r3(60), y + r3(8), screenWidth - r3(60) - kMargin, r3(44)},
                         y + r3(36), goal, Align::Start, EpdFontFamily::BOLD);
    const long done = std::max(0L, static_cast<long>(data.goalCompleted));
    OrbitInkUi::drawProgress(renderer, Rect{kMargin, y + r3(58), width, kTrack},
                             static_cast<int>(std::min(1000L, done * 1000 / data.goalBooks)));
  }
  renderer.displayBuffer();
}
