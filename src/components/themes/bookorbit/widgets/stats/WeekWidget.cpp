// The minutes read on each day of the calendar week, Monday to Sunday.
#include <GfxRenderer.h>
#include <I18n.h>
#include <Icon.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <numeric>

#include "AppCapabilities.h"
#include "UiFonts.h"
#include "components/OrbitInkFormat.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UiAppHelpers.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"
#include "reading/GlobalReadingStats.h"
#include "reading/ReadingStatsUtils.h"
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
  const uint32_t weekTotal =
      std::accumulate(reading.calendarWeekMinutes.begin(), reading.calendarWeekMinutes.end(), uint32_t{0});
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

// The book-first Home's reading figures, from 547: the section line and its "Details" link,
// then the calendar week's reading time and the finished books, a thin rule between them.
void drawFocusBand(const BookOrbitHomePageContext& context, const Rect& band) {
  const GfxRenderer& renderer = context.renderer;
  constexpr int kHeadingBaseline = ORBITINK_UI_DENSITY_HIGH ? 62 : 28;
  OrbitInkUi::drawSectionLine(renderer, band.y + kHeadingBaseline, tr(STR_HOME_READING_STATS), tr(STR_HOME_DETAILS));
  const auto& week = context.model.reading.calendarWeekMinutes;
  const uint32_t weekTotal = std::accumulate(week.begin(), week.end(), uint32_t{0});
  const GlobalReadingStats* stats = context.model.data.stats;
  const uint32_t finished = stats != nullptr ? stats->completedBooks : 0;
  char duration[16];
  char books[12];
  OrbitInkUi::formatDuration(weekTotal, duration, sizeof(duration));
  snprintf(books, sizeof(books), "%lu", static_cast<unsigned long>(finished));
  const char* values[] = {duration, books};
  const char* labels[] = {tr(STR_HOME_THIS_WEEK),
                          I18N.isSingular(finished) ? tr(STR_HOME_FINISHED_BOOK) : tr(STR_HOME_FINISHED_BOOKS)};
  const int half = band.width / 2;
#if ORBITINK_UI_DENSITY_HIGH
  // The Metalio: the two figures at the ends of a grey strip, the week's days between them, the
  // captions under the figures.
  constexpr int kInset = 19;
  constexpr int kSide = 190;
  const Rect strip{band.x, band.y + 92, band.width, 100};
  OrbitInkUi::fadeSurface(renderer, strip, 108, OrbitInkTokens::kSurface, OrbitInkTokens::kSurfaceLight, 100,
                          OrbitInkTokens::kSurfaceRadius);
  const int valueBaseline = strip.y + 45;
  for (int i = 0; i < 2; i++) {
    const int x = i == 0 ? strip.x + kInset : strip.x + strip.width - kInset - kSide;
    const auto align = i == 0 ? OrbitInkUi::Align::Start : OrbitInkUi::Align::End;
    OrbitInkUi::drawText(renderer, uiFont(UiFace::Title700, 41, -30), Rect{x, strip.y, kSide, 50}, valueBaseline,
                         values[i], align);
    OrbitInkUi::drawText(renderer, uiFont(UiFace::Sans500, 22, 0, true), Rect{x, strip.y + 56, kSide, 32}, strip.y + 79,
                         labels[i], align);
  }
  std::array<uint32_t, 7> days{};
  for (size_t day = 0; day < days.size(); day++) days[day] = context.model.reading.calendarWeekMinutes[day];
  const int today = StatsPeriod::highlightedDay(context.model.hasToday, context.model.dayOfWeek());
  context.tiles.drawColumnChart(Rect{band.x + half - 76, strip.y + 28, 152, 46}, days.data(), 7, today, nullptr, 17);
#else
  constexpr int kSecond = 272;
  for (int i = 0; i < 2; i++) {
    const int x = band.x + (i == 0 ? 0 : kSecond);
    const int width = half - 14;
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{x, band.y + 39, width, 28}, band.y + 61, values[i],
                         OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{x, band.y + 68, width, 22}, band.y + 85, labels[i]);
  }
  renderer.fillRect(band.x + kSecond - 14, band.y + 39, OrbitInkTokens::kRule, 50);
#endif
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
