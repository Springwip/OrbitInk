// The server's yearly goal and the pace toward it, or the books finished here without one.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "AppCapabilities.h"
#include "activities/reader/GlobalReadingStats.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UiAppHelpers.h"
#include "components/icons/bookOrbitHomeIconSet.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeText::formatCount;

// The goal's progress, and where in its year today falls. False outside the goal's year,
// when there is no pace to keep.
bool goalYearFraction(const BookOrbitHomeModel& model, float& fraction, uint32_t& paceBooks) {
  const BookOrbitHomeSnapshot* snapshot = model.snapshot.get();
  if (!model.hasToday || model.today.date.year != snapshot->goalYear) return false;
  ReadingStatsDate newYear;
  newYear.year = model.today.date.year;
  newYear.month = 1;
  newYear.day = 1;
  const uint32_t dayOfYear = readingStatsDayIndex(model.today.date) - readingStatsDayIndex(newYear) + 1;
  const uint32_t daysInYear = isLeapYear(model.today.date.year) ? 366u : 365u;
  fraction = static_cast<float>(dayOfYear) / static_cast<float>(daysInYear);
  paceBooks = static_cast<uint32_t>(std::max<int32_t>(0, model.reading.goalCompleted)) * daysInYear / dayOfYear;
  return true;
}

// A box per book of the goal, filled once read. False when the boxes would be too small
// to tell apart, for the caller to draw a bar instead.
bool drawGoalBoxes(const BookOrbitHomePageContext& context, const Rect& area, const int goal, const int completed) {
  constexpr int kMinPitch = ORBITINK_UI_PX(10);
  constexpr int kMaxPitch = ORBITINK_UI_PX(28);
  int pitch = 0;
  int columns = 1;
  for (int count = 1; count <= goal; count++) {
    const int rows = (goal + count - 1) / count;
    const int candidate = std::min(area.width / count, area.height / rows);
    if (candidate > pitch) {
      pitch = candidate;
      columns = count;
    }
  }
  if (pitch < kMinPitch) return false;
  pitch = std::min(pitch, kMaxPitch);
  const int size = pitch - std::max(3, pitch / 6);
  for (int i = 0; i < goal; i++) {
    const int x = area.x + (i % columns) * pitch;
    const int y = area.y + (i / columns) * pitch;
    if (i < completed) {
      context.renderer.fillRoundedRect(x, y, size, size, 3, Color::Black);
    } else {
      context.renderer.drawRoundedRect(x, y, size, size, 1, 3, true);
    }
  }
  return true;
}

// The goal's bar, with a tick where the year has got to.
void drawGoalBar(const BookOrbitHomePageContext& context, const int x, const int y, const int width,
                 const float progress, const float yearFraction) {
  constexpr int kHeight = ORBITINK_UI_PX(10);
  context.tiles.drawProgressBar(x, y, width, kHeight, progress);
  if (yearFraction <= 0.0f) return;
  const int tickX = x + static_cast<int>(static_cast<float>(width - 1) * std::min(1.0f, yearFraction));
  context.renderer.fillRect(tickX - 1, y - 4, 3, kHeight + 8);
}

// R3 01-home's annual goal card (24, 506, 504 x 108): icon and label, the count ("34 of 52
// books") and the percentage on one baseline, the track under them. Without a goal the
// card counts the books finished on this reader instead, with no percentage nor track: a
// goal is never made up.
void drawGoalCard(const BookOrbitHomePageContext& context, const Rect& card) {
  using OrbitInkTokens::r3;
  using OrbitInkTokens::r3Span;
  using OrbitInkUi::Align;
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeModel& model = context.model;
  const BookOrbitHomeSnapshot* snapshot = model.snapshot.get();
  const auto dx = [&card](const int x) { return card.x + r3(x) - r3(24); };
  const auto dy = [&card](const int y) { return card.y + r3(y) - r3(506); };
  const int right = card.x + card.width - (dx(36) - card.x);
  OrbitInkUi::drawCard(renderer, card);
  drawLucideIcon(renderer, ORBITINK_ICON(goal), dx(36), dy(518));
  const bool hasGoal = snapshot && snapshot->goalBooks > 0;
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{dx(70), dy(513), right - dx(70), r3Span(513, 33)}, dy(536),
                       hasGoal ? tr(STR_HOME_ANNUAL_GOAL) : tr(STR_HOME_FINISHED_HERE), Align::Start,
                       EpdFontFamily::BOLD);
  char count[40];
  char percent[8] = "";
  if (hasGoal) {
    if (I18N.isSingular(snapshot->goalBooks)) {
      snprintf(count, sizeof(count), tr(STR_HOME_GOAL_COUNT_ONE_FORMAT),
               static_cast<long>(model.reading.goalCompleted));
    } else {
      snprintf(count, sizeof(count), tr(STR_HOME_GOAL_COUNT_FORMAT), static_cast<long>(model.reading.goalCompleted),
               snapshot->goalBooks);
    }
    const long done = std::max(0L, static_cast<long>(model.reading.goalCompleted));
    snprintf(percent, sizeof(percent), "%ld%%", std::min(999L, done * 100 / snapshot->goalBooks));
  } else {
    formatCount(model.data.stats ? model.data.stats->completedBooks : 0, count, sizeof(count));
  }
  const int percentLeft = right - r3Span(441, 73);
  const int countWidth = (percent[0] ? percentLeft - r3(8) : right) - dx(36);
  OrbitInkUi::drawText(renderer, OrbitInkUi::valueFont(renderer, DISPLAY_FONT_ID, count, countWidth),
                       Rect{dx(36), dy(548), countWidth, r3Span(548, 31)}, dy(571), count, Align::Start,
                       EpdFontFamily::BOLD);
  if (!hasGoal) return;
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{percentLeft, dy(548), right - percentLeft, r3Span(548, 31)},
                       dy(570), percent, Align::End, EpdFontFamily::BOLD);
  const long done = std::max(0L, static_cast<long>(model.reading.goalCompleted));
  OrbitInkUi::drawProgress(renderer, Rect{dx(36), dy(592), right - dx(36), r3Span(592, 7)},
                           static_cast<int>(std::min(1000L, done * 1000 / snapshot->goalBooks)));
}

class GoalWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
};

void GoalWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel& model = context.model;
  const BookOrbitHomeSnapshot* snapshot = model.snapshot.get();
  const Size size = at.size();
  if (at.editorial && size != Size::S1x1) return drawGoalCard(context, tile);
  if (!snapshot || snapshot->goalBooks <= 0) {
    char value[12];
    formatCount(model.data.stats ? model.data.stats->completedBooks : 0, value, sizeof(value));
    if (size == Size::S1x1) return tiles.drawCell(tile, &HOME_ICON(trophy), value, nullptr, tr(STR_HOME_FINISHED));
    tiles.drawTileHeader(tile, tr(STR_HOME_FINISHED), &HOME_ICON(trophy));
    // No unit: the heading says "Finished", as on the Statistics card, so 1 never reads "1 books".
    tiles.drawBigValue(tile, value, nullptr);
    tiles.drawTileFooter(tile, tr(STR_HOME_ON_THIS_DEVICE));
    return;
  }

  const int32_t completed = model.reading.goalCompleted;
  const int goal = snapshot->goalBooks;
  char title[32];
  snprintf(title, sizeof(title), tr(STR_HOME_GOAL_FORMAT), static_cast<unsigned>(snapshot->goalYear));
  if (size == Size::S1x1) {
    char value[24];
    snprintf(value, sizeof(value), "%ld/%d", static_cast<long>(completed), goal);
    return tiles.drawCell(tile, &HOME_ICON(trophy), value, nullptr, title);
  }
  tiles.drawTileHeader(tile, title, &HOME_ICON(trophy));
  char value[12];
  snprintf(value, sizeof(value), "%ld", static_cast<long>(completed));
  char unit[32];
  if (I18N.isSingular(goal)) {
    snprintf(unit, sizeof(unit), "%s", tr(STR_HOME_OF_ONE_BOOK));
  } else {
    snprintf(unit, sizeof(unit), tr(STR_HOME_OF_BOOKS_FORMAT), static_cast<unsigned>(goal));
  }
  tiles.drawBigValue(tile, value, unit);
  float yearFraction = 0.0f;
  uint32_t paceBooks = 0;
  if (goalYearFraction(model, yearFraction, paceBooks)) {
    char pace[32];
    snprintf(pace, sizeof(pace), tr(STR_HOME_ON_PACE_FORMAT), static_cast<unsigned>(paceBooks));
    tiles.drawTileFooter(tile, pace);
  }

  const float progress = static_cast<float>(completed) / static_cast<float>(goal);
  const int innerWidth = tile.width - 2 * kPad;
  switch (size) {
    case Size::S1x1:
    case Size::S2x1:
      return;
    case Size::S4x1:
      drawGoalBar(context, tile.x + tile.width / 2, tile.y + ORBITINK_UI_PX(46), tile.width / 2 - kPad, progress,
                  yearFraction);
      return;
    case Size::S2x2: {
      const Rect boxes{tile.x + kPad, tile.y + ORBITINK_UI_PX(74), innerWidth, tile.height - ORBITINK_UI_PX(74) - 34};
      if (!drawGoalBoxes(context, boxes, goal, completed)) {
        drawGoalBar(context, boxes.x, boxes.y + boxes.height / 2, boxes.width, progress, yearFraction);
      }
      return;
    }
    case Size::S4x2: {
      const Rect boxes{tile.x + kPad, tile.y + ORBITINK_UI_PX(74), innerWidth, tile.height - ORBITINK_UI_PX(74) - 60};
      drawGoalBoxes(context, boxes, goal, completed);
      drawGoalBar(context, tile.x + kPad, tile.y + tile.height - ORBITINK_UI_PX(50), innerWidth, progress,
                  yearFraction);
      return;
    }
  }
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::goal() {
  static constexpr GoalWidget kWidget;
  return kWidget;
}
