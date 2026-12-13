// The minutes read on each of the last seven days.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "components/OrbitInkFormat.h"
#include "AppCapabilities.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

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
  char total[16] = "0";
  if (reading.weekTotal > 0) OrbitInkFormat::durationSeconds(reading.weekTotal * 60u, total, sizeof(total));
  const Size size = at.size();
  if (at.editorial && size != Size::S1x1) return drawWeekCard(context, tile);
  if (size == Size::S1x1) {
    tiles.drawCell(tile, nullptr, total, nullptr, tr(STR_HOME_THIS_WEEK));
    tiles.drawColumnChart(Rect{tile.x + kPad, tile.y + ORBITINK_UI_PX(8), tile.width - 2 * kPad, 24},
                          reading.weekMinutes.data(), 7, 6, nullptr, 8);
    return;
  }
  tiles.drawTileHeader(tile, tr(STR_HOME_THIS_WEEK));
  if (size == Size::S2x1) {
    // The week's total as a big number, its days charted beside it.
    const int valueRight = tiles.drawBigValue(tile, total, nullptr);
    const int chartX = std::max(valueRight + ORBITINK_UI_PX(16), tile.x + tile.width / 2);
    tiles.drawColumnChart(Rect{chartX, tile.y + ORBITINK_UI_PX(32), tile.x + tile.width - kPad - chartX,
                               tile.height - ORBITINK_UI_PX(32) - 4},
                          reading.weekMinutes.data(), 7, 6, nullptr, 10);
    return;
  }
  if (reading.weekTotal > 0 && size == Size::S4x1)
    tiles.drawRightAligned(UI_10_FONT_ID, tile.x + tile.width - kPad, tile.y + ORBITINK_UI_PX(7), total, true);

  char initials[32];
  BookOrbitHomeText::copyLastSevenInitials(context.model.dayOfWeek(), initials, sizeof(initials));
  char average[48];
  char perDay[16];
  OrbitInkFormat::durationSeconds(reading.weekTotal * 60u / 7u, perDay, sizeof(perDay));
  snprintf(average, sizeof(average), tr(STR_STATS_DAILY_AVG_FORMAT), reading.weekTotal > 0 ? perDay : "0 h");
  const Rect chart{tile.x + kPad, tile.y + ORBITINK_UI_PX(36), tile.width - 2 * kPad,
                   tile.height - ORBITINK_UI_PX(36) - 4};
  switch (size) {
    case Size::S1x1:
    case Size::S2x1:  // drawn above
      return;
    case Size::S4x1: {
      const int totalWidth = context.renderer.getTextWidth(UI_10_FONT_ID, total, EpdFontFamily::BOLD);
      const int averageRight = tile.x + tile.width - kPad - (reading.weekTotal > 0 ? totalWidth + 16 : 0);
      tiles.drawRightAligned(SMALL_FONT_ID, averageRight, tile.y + ORBITINK_UI_PX(10), average);
      tiles.drawColumnChart(chart, reading.weekMinutes.data(), 7, 6, initials, 40);
      return;
    }
    case Size::S2x2:
    case Size::S4x2: {
      // Design system: the week's total in big figures, the daily average on its line at
      // the right, and the days charted under them with their minutes.
      const int valueRight = tiles.drawBigValue(tile, reading.weekTotal > 0 ? total : "0", nullptr);
      const int averageWidth = context.renderer.getTextWidth(SMALL_FONT_ID, average);
      if (valueRight + ORBITINK_UI_PX(16) + averageWidth <= tile.x + tile.width - kPad) {
        tiles.drawRightAligned(SMALL_FONT_ID, tile.x + tile.width - kPad, tile.y + kAverageTop, average);
      }
      const int chartTop = tile.y + kWeekChartTop;
      tiles.drawColumnChart(Rect{chart.x, chartTop, chart.width, tile.y + tile.height - 4 - chartTop},
                            reading.weekMinutes.data(), 7, 6, initials, 40, true);
      return;
    }
  }
}

// R3 04-statistics is reached from Home's week and streak cards.
void WeekWidget::addStops(const BookOrbitHomePageContext&, const BookOrbitHomeTile& at,
                          BookOrbitHomeStops& stops) const {
  if (!at.editorial || at.size() == Size::S1x1) return;
  stops.add(at.rect, OrbitInkTokens::kCardRadius, 0, BookOrbitHomeStops::Action::OpenStatistics);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::week() {
  static constexpr WeekWidget kWidget;
  return kWidget;
}
