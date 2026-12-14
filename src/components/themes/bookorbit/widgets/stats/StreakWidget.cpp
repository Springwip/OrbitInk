// The days read in a row: the last seven as dots, the last weeks as a calendar.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "AppCapabilities.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/icons/streak.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kIconSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRawIconInset;
using BookOrbitHomeLayout::kRawIconSize;
using BookOrbitHomeText::copyInitial;

constexpr int kDotRadius = ORBITINK_UI_PX(7);

// The last seven days as dots across width, filled when read; initials under them when
// asked for.
void drawSevenDots(const BookOrbitHomePageContext& context, const int x, const int width, const int centerY,
                   const bool withInitials) {
  const float step = static_cast<float>(width - 2 * kDotRadius) / 6.0f;
  char initials[32] = {};
  if (withInitials) BookOrbitHomeText::copyLastSevenInitials(context.model.dayOfWeek(), initials, sizeof(initials));
  for (int i = 0; i < 7; i++) {
    const int left = x + static_cast<int>(static_cast<float>(i) * step + 0.5f);
    context.tiles.drawDot(left, centerY - kDotRadius, kDotRadius,
                          (context.model.reading.lastSevenDays & (1u << i)) != 0);
    if (!withInitials) continue;
    char initial[5];
    copyInitial(initials, i, initial, sizeof(initial));
    const int initialWidth = context.renderer.getTextWidth(SMALL_FONT_ID, initial);
    context.renderer.drawText(SMALL_FONT_ID, left + kDotRadius - initialWidth / 2, centerY + kDotRadius + 2, initial);
  }
}

// The last weeks as rows of days, Monday first under their initials, a dot per day that
// fills once read.
void drawCalendar(const BookOrbitHomePageContext& context, const Rect& area, const int weeks) {
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeReadingData& reading = context.model.reading;
  constexpr int kLabelHeight = ORBITINK_UI_PX(21);
  const int columnPitch = area.width / 7;
  const int rowPitch = (area.height - kLabelHeight) / weeks;
  const int radius = std::min(kDotRadius, (std::min(columnPitch, rowPitch) - 5) / 2);
  const char* initials = tr(STR_HOME_WEEKDAY_INITIALS);
  for (int day = 0; day < 7; day++) {
    char initial[5];
    copyInitial(initials, day, initial, sizeof(initial));
    const int centerX = area.x + day * columnPitch + columnPitch / 2;
    renderer.drawText(SMALL_FONT_ID, centerX - renderer.getTextWidth(SMALL_FONT_ID, initial) / 2, area.y, initial);
  }
  if (reading.yearCellCount == 0) return;
  // The heatmap's window starts on a Monday, so its weeks are calendar weeks.
  const int lastWeek = (reading.yearCellCount - 1) / 7;
  for (int row = 0; row < weeks; row++) {
    const int week = lastWeek - (weeks - 1 - row);
    if (week < 0) continue;
    const int centerY = area.y + kLabelHeight + row * rowPitch + rowPitch / 2;
    for (int day = 0; day < 7; day++) {
      const int cell = week * 7 + day;
      if (cell >= reading.yearCellCount) break;
      const int centerX = area.x + day * columnPitch + columnPitch / 2;
      context.tiles.drawDot(centerX - radius, centerY - radius, radius, reading.yearLevel(cell) > 0);
    }
  }
}

class StreakWidget final : public BookOrbitHomeWidget {
 public:
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
};

void StreakWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeReadingData& reading = context.model.reading;
  char value[8];
  snprintf(value, sizeof(value), "%u", static_cast<unsigned>(reading.streak));
  const char* unit = I18N.isSingular(reading.streak) ? tr(STR_HOME_DAY) : tr(STR_HOME_DAYS);
  const Size size = at.size();
  if (at.editorial && size != Size::S1x1) {
    // R3 01-home's streak card: the days in a row, then the last seven days as 11 px dots
    // every 20 px (filled when read, outlined when not), from 13 in and 95 down.
    using OrbitInkTokens::r3;
    char days[32];
    snprintf(days, sizeof(days), "%s %s", value, unit);
    OrbitInkUi::drawMetricCard(renderer, tile, ORBITINK_ICON(streak), tr(STR_HOME_STREAK), days);
    const int size11 = OrbitInkTokens::r3Span(469, 11);
    for (int i = 0; i < 7; i++) {
      const int left = tile.x + r3(295 + 20 * i) - r3(282);
      const int top = tile.y + r3(469) - r3(374);
      const bool read = (reading.lastSevenDays & (1u << i)) != 0;
      tiles.drawDot(left, top, size11 / 2, read);
    }
    return;
  }
  if (size == Size::S1x1) {
    tiles.drawCell(tile, nullptr, value, unit, tr(STR_HOME_STREAK));
    renderer.drawIcon(StreakIcon, tile.x + kPad - 2 + kRawIconInset, tile.y + ORBITINK_UI_PX(8) + kRawIconInset,
                      kRawIconSize, kRawIconSize);
    return;
  }
  tiles.drawTileHeader(tile, tr(STR_HOME_STREAK));
  renderer.drawIcon(StreakIcon, tile.x + tile.width - kPad - kIconSize + kRawIconInset,
                    tile.y + ORBITINK_UI_PX(7) + kRawIconInset, kRawIconSize, kRawIconSize);

  char best[48];
  // "Best streak: 5 days" (ST1-c): the count with its unit, after the label.
  snprintf(best, sizeof(best), tr(STR_HOME_BEST_STREAK_FORMAT), static_cast<unsigned>(reading.longestStreak),
           I18N.isSingular(reading.longestStreak) ? tr(STR_HOME_DAY) : tr(STR_HOME_DAYS));
  switch (size) {
    case Size::S1x1:
    case Size::S2x1:
      tiles.drawBigValue(tile, value, unit);
      drawSevenDots(context, tile.x + kPad, tile.width - 2 * kPad, tile.y + tile.height - ORBITINK_UI_PX(17), false);
      return;
    case Size::S4x1: {
      const Rect left{tile.x, tile.y, tile.width / 2, tile.height};
      tiles.drawBigValue(left, value, unit);
      tiles.drawTileFooter(left, best);
      drawSevenDots(context, tile.x + tile.width / 2, tile.width / 2 - kPad, tile.y + ORBITINK_UI_PX(54), true);
      return;
    }
    case Size::S2x2:
      tiles.drawBigValue(tile, value, unit);
      drawCalendar(context,
                   Rect{tile.x + kPad, tile.y + ORBITINK_UI_PX(70), tile.width - 2 * kPad,
                        tile.height - ORBITINK_UI_PX(70) - 32},
                   4);
      tiles.drawTileFooter(tile, best);
      return;
    case Size::S4x2: {
      const Rect left{tile.x, tile.y, tile.width * 2 / 5, tile.height};
      tiles.drawBigValue(left, value, unit);
      char daysRead[8];
      snprintf(daysRead, sizeof(daysRead), "%u", static_cast<unsigned>(reading.yearDaysRead));
      char longest[8];
      snprintf(longest, sizeof(longest), "%u", static_cast<unsigned>(reading.longestStreak));
      const char* values[] = {longest, daysRead};
      const char* labels[] = {tr(STR_HOME_BEST_STREAK),
                              I18N.isSingular(reading.yearDaysRead) ? tr(STR_HOME_DAY_READ) : tr(STR_HOME_DAYS_READ)};
      for (int i = 0; i < 2; i++) {
        const int y = tile.y + ORBITINK_UI_PX(90) + i * 60;
        renderer.drawText(UI_12_FONT_ID, tile.x + kPad, y, values[i], true, EpdFontFamily::BOLD);
        tiles.drawFitted(SMALL_FONT_ID, tile.x + kPad, y + 30, labels[i], left.width - 2 * kPad);
      }
      const int calendarX = left.x + left.width;
      drawCalendar(context,
                   Rect{calendarX, tile.y + ORBITINK_UI_PX(40), tile.x + tile.width - kPad - calendarX,
                        tile.height - ORBITINK_UI_PX(48)},
                   8);
      return;
    }
  }
}

// R3 04-statistics is reached from Home's week and streak cards, and from the streak
// tiles of the other pages.
void StreakWidget::addStops(const BookOrbitHomePageContext&, const BookOrbitHomeTile& at,
                            BookOrbitHomeStops& stops) const {
  if (at.size() == Size::S1x1) return;
  if (at.editorial)
    return stops.add(at.rect, OrbitInkTokens::kCardRadius, 0, BookOrbitHomeStops::Action::OpenStatistics);
  stops.add(at.rect, BookOrbitHomeLayout::kTileRadius, BookOrbitHomeLayout::kRingOutset,
            BookOrbitHomeStops::Action::OpenStatistics);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::streak() {
  static constexpr StreakWidget kWidget;
  return kWidget;
}
