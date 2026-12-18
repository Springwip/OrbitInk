// The minutes read on each day of the calendar week, Monday to Sunday.
#include <GfxRenderer.h>
#include <I18n.h>
#include <Icon.h>

#include <algorithm>
#include <array>
#include <cstdio>

#include "AppCapabilities.h"
#include "activities/reader/GlobalReadingStats.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "components/OrbitInkFormat.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UiAppHelpers.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"
#include "util/StatsPeriod.h"

namespace {
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kPad;
// Two-row tiles: the big total's line, and the chart under it.
constexpr int kAverageTop = ORBITINK_UI_PX(48);
constexpr int kWeekChartTop = ORBITINK_UI_PX(78);

// R3 01-home's week card: the calendar week's total ("5 h 28", "0 h" for an empty week),
// Monday to today, as the Statistics screen counts it, and its days as bars at the bottom
// right, 6 wide every 10, the busiest one 35 tall (bottom at 482).
void drawWeekCard(const BookOrbitHomePageContext& context, const Rect& card) {
  using OrbitInkTokens::r3;
  using OrbitInkTokens::r3Span;
  const BookOrbitHomeReadingData& reading = context.model.reading;
  uint32_t weekTotal = 0;
  for (const uint16_t minutes : reading.calendarWeekMinutes) weekTotal += minutes;
  char total[16];
  OrbitInkUi::formatDuration(weekTotal, total, sizeof(total));
  OrbitInkUi::drawMetricCard(context.renderer, card, ORBITINK_ICON(calendar), tr(STR_HOME_THIS_WEEK), total);
  const uint32_t highest = *std::max_element(reading.calendarWeekMinutes.begin(), reading.calendarWeekMinutes.end());
  if (highest == 0) return;
  const int right = card.x + card.width;
  const int bottom = card.y + r3(482) - r3(374);
  for (int day = 0; day < 7; day++) {
    const uint32_t minutes = reading.calendarWeekMinutes[static_cast<size_t>(day)];
    if (minutes == 0) continue;
    const int x = right - (r3(270) - r3(187 + 10 * day));
    const int height = std::max(2, static_cast<int>((minutes * static_cast<uint32_t>(r3(35)) + highest / 2) / highest));
    context.renderer.fillRect(x, bottom - height, r3Span(187 + 10 * day, 6), height);
  }
}

// The book-first Home's band (Layout::Focus): three figures side by side between thin
// rules, each a small icon and its label over the value: the calendar week's total, the
// streak in days, and the books finished on this reader. The rule under the band is the
// other books' (AlsoReadingWidget).
void drawFocusBand(const BookOrbitHomePageContext& context, const Rect& band) {
  using OrbitInkTokens::r3;
  using OrbitInkUi::Align;
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeModel& model = context.model;
  const BookOrbitHomeReadingData& reading = model.reading;
  renderer.fillRect(band.x, band.y, band.width, BookOrbitHomeLayout::kRuleWidth);
  uint32_t weekTotal = 0;
  for (const uint16_t minutes : reading.calendarWeekMinutes) weekTotal += minutes;
  char week[16];
  OrbitInkUi::formatDuration(weekTotal, week, sizeof(week));
  char streak[24];
  snprintf(streak, sizeof(streak), "%u %s", static_cast<unsigned>(reading.streak),
           I18N.isSingular(reading.streak) ? tr(STR_HOME_DAY) : tr(STR_HOME_DAYS));
  char finished[12];
  snprintf(finished, sizeof(finished), "%lu",
           static_cast<unsigned long>(model.data.stats ? model.data.stats->completedBooks : 0));
  const struct {
    const freeink::Icon& icon;
    const char* label;
    const char* value;
  } figures[] = {{ORBITINK_SMALL_ICON(calendar), tr(STR_HOME_THIS_WEEK), week},
                 {ORBITINK_SMALL_ICON(streak), tr(STR_HOME_STREAK), streak},
                 {ORBITINK_SMALL_ICON(bookmark), tr(STR_HOME_BOOKS_FINISHED_LABEL), finished}};
  constexpr int kCount = 3;
  const int columnWidth = band.width / kCount;
  const int labelBaseline = band.y + r3(28);
  const int valueBaseline = band.y + r3(54);
  // The icons give way, all three together, when a label needs their room (the Metalio's
  // larger small font): one column without its icon would look broken.
  bool icons = true;
  for (const auto& figure : figures) {
    if (renderer.getTextWidth(SMALL_FONT_ID, figure.label) + figure.icon.w + r3(6) > columnWidth - 2 * r3(8))
      icons = false;
  }
  for (int i = 0; i < kCount; i++) {
    const int x = band.x + i * columnWidth;
    const int width = i == kCount - 1 ? band.x + band.width - x : columnWidth;
    if (i > 0) renderer.fillRect(x, band.y + r3(12), BookOrbitHomeLayout::kRuleWidth, band.height - r3(22));
    const freeink::Icon& icon = figures[i].icon;
    const int gap = r3(6);
    const int room = width - 2 * r3(8);  // clear of the separators
    const int fullLabel = renderer.getTextWidth(SMALL_FONT_ID, figures[i].label);
    const int iconRoom = icons ? icon.w + gap : 0;
    const int labelWidth = std::min(room - iconRoom, fullLabel);
    const int valueFont = OrbitInkUi::valueFont(renderer, DISPLAY_FONT_ID, figures[i].value, room);
    const int valueWidth = std::min(room, renderer.getTextWidth(valueFont, figures[i].value, EpdFontFamily::BOLD));
    // The icon, label and value line up on one left edge, the group centred in its column.
    const int group = std::max(iconRoom + labelWidth, valueWidth);
    const int left = x + (width - group) / 2;
    if (iconRoom > 0)
      drawLucideIcon(renderer, icon, left,
                     labelBaseline - renderer.getFontAscenderSize(SMALL_FONT_ID) / 2 - icon.h / 2);
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{left + iconRoom, band.y, labelWidth + 1, r3(36)}, labelBaseline,
                         figures[i].label);
    OrbitInkUi::drawText(renderer, valueFont, Rect{left, band.y + r3(30), valueWidth + 1, r3(34)}, valueBaseline,
                         figures[i].value, Align::Start, EpdFontFamily::BOLD);
  }
}

class WeekWidget final : public BookOrbitHomeWidget {
 public:
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
};

void WeekWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeReadingData& reading = context.model.reading;
  // The calendar week, Monday to today, as the Home card and the Statistics screen count it
  // (A3): its total, its average over the days so far, and its days with today emphasized.
  std::array<uint32_t, 7> days{};
  uint32_t weekTotal = 0;
  for (size_t day = 0; day < days.size(); day++) {
    days[day] = reading.calendarWeekMinutes[day];
    weekTotal += days[day];
  }
  // Without a known date no day is today (E3): nothing is emphasized.
  const int today = StatsPeriod::highlightedDay(context.model.hasToday, context.model.dayOfWeek());
  // "0 h" with no reading, like the daily average beside it and the Home card.
  char total[16];
  OrbitInkFormat::durationSeconds(weekTotal * 60u, total, sizeof(total));
  const Size size = at.size();
  if (at.focus) {
    if (tile.height > 0) drawFocusBand(context, tile);
    return;
  }
  if (at.editorial && size != Size::S1x1) return drawWeekCard(context, tile);
  if (size == Size::S1x1) {
    tiles.drawCell(tile, nullptr, total, nullptr, tr(STR_HOME_THIS_WEEK));
    tiles.drawColumnChart(Rect{tile.x + kPad, tile.y + ORBITINK_UI_PX(8), tile.width - 2 * kPad, 24}, days.data(), 7,
                          today, nullptr, 8);
    return;
  }
  tiles.drawTileHeader(tile, tr(STR_HOME_THIS_WEEK));
  if (size == Size::S2x1) {
    // The week's total as a big number, its days charted beside it.
    const int valueRight = tiles.drawBigValue(tile, total, nullptr);
    const int chartX = std::max(valueRight + ORBITINK_UI_PX(16), tile.x + tile.width / 2);
    tiles.drawColumnChart(Rect{chartX, tile.y + ORBITINK_UI_PX(32), tile.x + tile.width - kPad - chartX,
                               tile.height - ORBITINK_UI_PX(32) - 4},
                          days.data(), 7, today, nullptr, 10);
    return;
  }
  if (weekTotal > 0 && size == Size::S4x1)
    tiles.drawRightAligned(UI_10_FONT_ID, tile.x + tile.width - kPad, tile.y + ORBITINK_UI_PX(7), total, true);

  // Monday first: the initials of the seven days that follow a Sunday.
  char initials[32];
  BookOrbitHomeText::copyLastSevenInitials(6, initials, sizeof(initials));
  char average[48];
  char perDay[16];
  const uint32_t daysSoFar = StatsPeriod::weekDaysSoFar(today);
  OrbitInkFormat::durationSeconds(StatsPeriod::averagePerDay(weekTotal, daysSoFar) * 60u, perDay, sizeof(perDay));
  snprintf(average, sizeof(average), tr(STR_STATS_DAILY_AVG_FORMAT), perDay);
  const Rect chart{tile.x + kPad, tile.y + ORBITINK_UI_PX(36), tile.width - 2 * kPad,
                   tile.height - ORBITINK_UI_PX(36) - 4};
  switch (size) {
    case Size::S1x1:
    case Size::S2x1:  // drawn above
      return;
    case Size::S4x1: {
      const int totalWidth = context.renderer.getTextWidth(UI_10_FONT_ID, total, EpdFontFamily::BOLD);
      const int averageRight = tile.x + tile.width - kPad - (weekTotal > 0 ? totalWidth + 16 : 0);
      tiles.drawRightAligned(SMALL_FONT_ID, averageRight, tile.y + ORBITINK_UI_PX(10), average);
      tiles.drawColumnChart(chart, days.data(), 7, today, initials, 40);
      return;
    }
    case Size::S2x2:
    case Size::S4x2: {
      // Design system: the week's total in big figures, the daily average on its line at
      // the right, and the days charted under them with their minutes.
      const int valueRight = tiles.drawBigValue(tile, total, nullptr);
      const int averageWidth = context.renderer.getTextWidth(SMALL_FONT_ID, average);
      if (valueRight + ORBITINK_UI_PX(16) + averageWidth <= tile.x + tile.width - kPad) {
        tiles.drawRightAligned(SMALL_FONT_ID, tile.x + tile.width - kPad, tile.y + kAverageTop, average);
      }
      const int chartTop = tile.y + kWeekChartTop;
      tiles.drawColumnChart(Rect{chart.x, chartTop, chart.width, tile.y + tile.height - 4 - chartTop}, days.data(), 7,
                            today, initials, 40, true);
      return;
    }
  }
}

// R3 04-statistics is reached from Home's week and streak cards, and from the week tiles
// of the other pages, which count the same week.
void WeekWidget::addStops(const BookOrbitHomePageContext&, const BookOrbitHomeTile& at,
                          BookOrbitHomeStops& stops) const {
  if (at.size() == Size::S1x1) return;
  if (at.focus) {
    if (at.rect.height > 0) stops.add(at.rect, 0, 0, BookOrbitHomeStops::Action::OpenStatistics);
    return;
  }
  if (at.editorial)
    return stops.add(at.rect, OrbitInkTokens::kCardRadius, 0, BookOrbitHomeStops::Action::OpenStatistics);
  stops.add(at.rect, BookOrbitHomeLayout::kTileRadius, BookOrbitHomeLayout::kRingOutset,
            BookOrbitHomeStops::Action::OpenStatistics);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::week() {
  static constexpr WeekWidget kWidget;
  return kWidget;
}
