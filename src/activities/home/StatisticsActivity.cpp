#include "StatisticsActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "MappedInputManager.h"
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

// R3 04-statistics, A4 reference units (the Metalio scales them with r3()).
constexpr int kBackHit = 24;      // header-back (24, 48, 76 x 76)
constexpr int kPeriodTop = 132;   // period buttons (26 + 168 i, 132, 164 x 76)
constexpr int kChartLeft = 70;    // plot area: x 70 to 528, axis at y 470, three grid
constexpr int kChartRight = 528;  // lines 36 apart above it (434, 398, 362)
constexpr int kAxisY = 470;
constexpr int kGridStep = 36;
constexpr int kAllTimeTop = 520;  // "All time" heading over the cards, which keep totals
constexpr int kCardsTop = 556;    // finished / pages cards (24 and 282, 556, 246 x 116)

Rect periodHit(const int index) {
  return Rect{r3(24 + 168 * index), r3(kPeriodTop), r3Span(24 + 168 * index, 168), r3Span(kPeriodTop, 76)};
}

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
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (inside(Rect{r3(kBackHit), r3(48), r3Span(kBackHit, 76), r3Span(48, 76)}, x, y)) {
      finish();
      return;
    }
    for (int i = 0; i < static_cast<int>(Period::Count); i++) {
      if (inside(periodHit(i), x, y)) {
        select(static_cast<Period>(i));
        return;
      }
    }
    return;
  }
  // The buttons step through the periods, as the segments do on the screen.
  constexpr int count = static_cast<int>(Period::Count);
  buttonNavigator.onNextRelease(
      [&] { select(static_cast<Period>(ButtonNavigator::nextIndex(static_cast<int>(period), count))); });
  buttonNavigator.onPreviousRelease(
      [&] { select(static_cast<Period>(ButtonNavigator::previousIndex(static_cast<int>(period), count))); });
}

void StatisticsActivity::drawChart() const {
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
  const int axis = r3(kAxisY);
  const int span = r3(kAxisY) - r3(kAxisY - 3 * kGridStep);
  // Axis in ink, grid lines dotted (R3's light grey has no 1-bit equivalent).
  renderer.fillRect(left, axis, right - left, kRule);
  for (int line = 0; line <= 3; line++) {
    const int y = r3(kAxisY - kGridStep * line);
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
                         Rect{centre - labelWidth / 2, r3(481), labelWidth, r3Span(481, 27)}, r3(500), label,
                         Align::Center, EpdFontFamily::BOLD);
  }
}

void StatisticsActivity::render(RenderLock&&) {
  renderer.clearScreen();
  OrbitInkUi::drawStatusBand(renderer);
  const int screenWidth = renderer.getScreenWidth();

  // Header: back arrow and title (R3 header-back-icon (43, 72), screen-title (104, 52)).
  drawLucideIcon(renderer, ORBITINK_ICON(back), r3(43), r3(72));
  OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID,
                       Rect{r3(104), r3(52), screenWidth - r3(104) - kMargin, r3Span(52, 55)}, r3(91),
                       tr(STR_HOME_STATS), Align::Start, EpdFontFamily::BOLD);

  // Period selector: the active segment in ink.
  const StrId labels[] = {StrId::STR_STATS_PERIOD_WEEK, StrId::STR_STATS_PERIOD_MONTH, StrId::STR_STATS_PERIOD_YEAR};
  for (int i = 0; i < static_cast<int>(Period::Count); i++) {
    const Rect box{r3(26 + 168 * i), r3(kPeriodTop), r3Span(26 + 168 * i, 164), r3Span(kPeriodTop, 76)};
    const bool active = static_cast<int>(period) == i;
    if (active) {
      renderer.fillRoundedRect(box.x, box.y, box.width, box.height, kButtonRadius, Color::Black);
    } else {
      renderer.drawRoundedRect(box.x, box.y, box.width, box.height, kFrame, kButtonRadius, true);
    }
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{box.x + r3(5), box.y, box.width - 2 * r3(5), box.height},
                         box.y + r3(176) - r3(kPeriodTop), I18n::getInstance().get(labels[i]), Align::Center,
                         EpdFontFamily::BOLD, !active);
  }

  if (!data.hasToday) {
    // Without the date no period can be counted: say why instead of showing zeros.
    OrbitInkUi::drawWrapped(renderer, UI_12_FONT_ID, Rect{kMargin, r3(250), screenWidth - 2 * kMargin, r3(120)},
                            r3(284), r3(34), tr(STR_STATS_NO_DATE), 3, Align::Center);
  } else {
    uint32_t total = 0;
    uint32_t days = 1;
    switch (period) {
      case Period::Week:
        for (int i = 0; i < data.weekDaysSoFar && i < 7; i++) total += data.weekMinutes[i];
        days = std::max<uint32_t>(1, data.weekDaysSoFar);
        break;
      case Period::Month:
        for (int i = 0; i < data.monthDaysSoFar && i < 31; i++) total += data.monthMinutes[i];
        days = std::max<uint32_t>(1, data.monthDaysSoFar);
        break;
      case Period::Year:
      case Period::Count:
        for (const uint32_t minutes : data.yearMinutes) total += minutes;
        days = std::max<uint32_t>(1, data.yearDaysSoFar);
        break;
    }
    char text[24];
    OrbitInkUi::formatDuration(total, text, sizeof(text));
    OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID, Rect{kMargin, r3(229), r3Span(24, 340), r3Span(229, 76)}, r3(284),
                         text, Align::Start, EpdFontFamily::BOLD);
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{kMargin, r3(307), r3Span(24, 340), r3Span(307, 34)}, r3(331),
                         tr(STR_STATS_READING_TIME));
    OrbitInkUi::formatDuration(StatsPeriod::averagePerDay(total, days), text, sizeof(text));
    OrbitInkUi::drawText(renderer, TITLE_FONT_ID, Rect{r3(372), r3(237), r3Span(372, 156), r3Span(237, 48)}, r3(271),
                         text, Align::End, EpdFontFamily::BOLD);
    // Wide enough for "Moyenne par jour" on the Metalio too (E2).
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{r3(300), r3(291), r3Span(300, 228), r3Span(291, 30)}, r3(312),
                         tr(STR_STATS_DAILY_AVERAGE), Align::End);
    drawChart();
  }

  // All-time cards: the stats keep totals, not totals per period, so their own heading
  // says the period buttons do not apply to them (C18).
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{kMargin, r3(kAllTimeTop), screenWidth - 2 * kMargin, r3(30)},
                       r3(kAllTimeTop + 23), tr(STR_STATS_ALL_TIME_SECTION), Align::Start, EpdFontFamily::BOLD);
  const int cardWidth = r3Span(24, 246);
  const int cardHeight = r3Span(kCardsTop, 116);
  const auto card = [&](const int refX, const int refY, const freeink::Icon& icon, const char* label, const char* value,
                        const char* detail) {
    const Rect rect{r3(refX), r3(refY), cardWidth, cardHeight};
    OrbitInkUi::drawMetricCard(renderer, rect, icon, label, value);
    if (detail && detail[0]) {
      OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{rect.x + r3(12), rect.y + r3(88), rect.width - r3(24), r3(22)},
                           rect.y + r3(104), detail);
    }
  };
  char finished[16];
  formatCount(data.finishedBooks, finished, sizeof(finished));
  char pages[16];
  formatCount(data.pagesRead, pages, sizeof(pages));
  card(24, kCardsTop, ORBITINK_ICON(finished), tr(STR_STATS_FINISHED), finished, nullptr);
  card(282, kCardsTop, ORBITINK_ICON(book), tr(STR_STATS_PAGES_READ), pages, nullptr);

#if ORBITINK_UI_DENSITY_HIGH
  // The Metalio's taller screen: average session and best streak (R3 avg-session-card and
  // record-card at 805), then the goal with its track.
  char session[16] = "-";
  if (data.sessions > 0)
    // The same formatter as Home's "per session" figure, from the same all-time totals
    // (GlobalReadingStats), so the two screens always show the same average.
    OrbitInkFormat::durationSeconds(data.readingSeconds / data.sessions, session, sizeof(session));
  char streak[16];
  snprintf(streak, sizeof(streak), tr(STR_STATS_DAYS_SHORT_FORMAT), static_cast<unsigned>(data.bestStreak));
  card(24, kCardsTop + 130, ORBITINK_ICON(clock), tr(STR_STATS_AVG_SESSION), session, nullptr);
  card(282, kCardsTop + 130, ORBITINK_ICON(streak), tr(STR_STATS_BEST_STREAK), streak, nullptr);
  constexpr int kGoalRef = kCardsTop + 270;
#else
  constexpr int kGoalRef = kCardsTop + 134;
#endif
  if (data.goalBooks > 0) {
    char goal[64];
    snprintf(goal, sizeof(goal), tr(STR_STATS_GOAL_NOTE_FORMAT), static_cast<long>(data.goalCompleted),
             static_cast<int>(data.goalBooks));
    drawLucideIcon(renderer, ORBITINK_ICON(goal), kMargin, r3(kGoalRef + 8));
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{r3(60), r3(kGoalRef), screenWidth - r3(60) - kMargin, r3(44)},
                         r3(kGoalRef + 28), goal, Align::Start, EpdFontFamily::BOLD);
#if ORBITINK_UI_DENSITY_HIGH
    const long done = std::max(0L, static_cast<long>(data.goalCompleted));
    OrbitInkUi::drawProgress(renderer, Rect{kMargin, r3(kGoalRef + 56), screenWidth - 2 * kMargin, 9},
                             static_cast<int>(std::min(1000L, done * 1000 / data.goalBooks)));
#endif
  }
  renderer.displayBuffer();
}
