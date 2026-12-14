#include "StatsFigures.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "activities/reader/GlobalReadingStats.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "components/OrbitInkFormat.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "fontIds.h"

namespace BookOrbitHomeStatsFigures {
namespace {
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeText::formatHours;

// The figures in rows of columns, split by rules. large sets the values in the big font
// and their labels in the UI font.
void drawFigureRows(const BookOrbitHomePageContext& context, const Rect& tile, const Figures& figures,
                    const int columns, const bool large) {
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const int rows = (figures.count + columns - 1) / columns;
  const int rowHeight = tile.height / rows;
  for (int row = 0; row < rows; row++) {
    const Rect band{tile.x, tile.y + row * rowHeight, tile.width, rowHeight};
    if (row > 0) renderer.drawLine(tile.x + kPad, band.y, tile.x + tile.width - kPad - 1, band.y);
    const int first = row * columns;
    const int count = std::min(columns, figures.count - first);
    if (!large) {
      tiles.drawMetricColumns(band, band.y + (band.height - 50) / 2, band.y + 24, band.y + band.height - 24,
                              figures.values + first, figures.labels + first, count);
      continue;
    }
    const int columnWidth = tile.width / columns;
    for (int i = 0; i < count; i++) {
      const Rect cell{tile.x + i * columnWidth, band.y, columnWidth, band.height};
      if (i > 0) renderer.drawLine(cell.x, band.y + 16, cell.x, band.y + band.height - 16);
      const int top = (band.height - ORBITINK_UI_PX(74)) / 2;
      tiles.drawBigValue(cell, figures.values[first + i], nullptr, top);
      tiles.drawFitted(UI_10_FONT_ID, cell.x + kPad, cell.y + top + ORBITINK_UI_PX(46), figures.labels[first + i],
                       cell.width - 2 * kPad);
    }
  }
}

}  // namespace

void addRecords(const BookOrbitHomeModel& model, Figures& figures) {
  const GlobalReadingStats& stats = *model.data.stats;
  // Every figure of this row is this reader's own, the best streak included: the device has
  // no all-devices total (BookOrbit's dashboard only gives the year's minutes), and a row
  // mixing the two would mislead. The time's label says so once ("on device").
  // Under ten hours the minutes show, so 1 h 50 no longer reads as 1 h.
  const uint64_t totalSeconds = stats.totalReadingSeconds;
  char* total = figures.add(tr(STR_HOME_TOTAL_TIME));
  if (totalSeconds < 10u * 3600u) {
    OrbitInkFormat::durationSeconds(static_cast<uint32_t>(totalSeconds), total, 16);
  } else {
    formatHours(static_cast<uint32_t>(totalSeconds / 3600u), total, 16);
  }
  // Singular labels as the language wants them for 0 and 1 (I18n::isSingular).
  const bool onePage = stats.totalPagesTurned < 1000u && I18N.isSingular(stats.totalPagesTurned);
  char* pages = figures.add(onePage ? tr(STR_HOME_PAGE) : tr(STR_HOME_PAGES));
  if (stats.totalPagesTurned >= 1000u) {
    snprintf(pages, 16, "%lu k", static_cast<unsigned long>(stats.totalPagesTurned / 1000u));
  } else {
    snprintf(pages, 16, "%lu", static_cast<unsigned long>(stats.totalPagesTurned));
  }
  snprintf(
      figures.add(I18N.isSingular(stats.completedBooks) ? tr(STR_HOME_BOOK_FINISHED) : tr(STR_HOME_BOOKS_FINISHED)), 16,
      "%lu", static_cast<unsigned long>(stats.completedBooks));
  const uint16_t localBest =
      std::max(stats.longestReadingStreak,
               computeReadingHistoryLongestStreak(stats.readingHistoryAnchorDay, stats.readingHistoryBits));
  snprintf(figures.add(tr(STR_HOME_BEST_STREAK)), 16, "%u", static_cast<unsigned>(localBest));
}

void addActivity(const BookOrbitHomeModel& model, Figures& figures) {
  const GlobalReadingStats& stats = *model.data.stats;
  snprintf(figures.add(I18N.isSingular(stats.totalSessions) ? tr(STR_HOME_SESSION) : tr(STR_HOME_SESSIONS)), 16, "%lu",
           static_cast<unsigned long>(stats.totalSessions));
  char* perSession = figures.add(tr(STR_HOME_PER_SESSION));
  OrbitInkFormat::durationSeconds(stats.totalSessions > 0 ? stats.totalReadingSeconds / stats.totalSessions : 0,
                                  perSession, 16);
  const uint32_t pagesPerTenMinutes =
      stats.totalReadingSeconds > 60u
          ? static_cast<uint32_t>(static_cast<uint64_t>(stats.totalPagesTurned) * 600u / stats.totalReadingSeconds)
          : 0;
  OrbitInkFormat::tenths(pagesPerTenMinutes, OrbitInkFormat::decimalSeparator(I18N.getCode()),
                         figures.add(tr(STR_HOME_PAGES_PER_MIN)), 16);
  // Pages per session rather than the year's days read, which the Year row already shows.
  snprintf(figures.add(tr(STR_HOME_PAGES_PER_SESSION)), 16, "%lu",
           static_cast<unsigned long>(stats.totalSessions > 0 ? stats.totalPagesTurned / stats.totalSessions : 0));
}

// One figure in a cell, two side by side, four in a band or a square, eight in a full
// tile: the more room, the more figures.
void drawFigures(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const Figures& figures) {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  switch (at.size()) {
    case Size::S1x1:
      return tiles.drawCell(tile, nullptr, figures.values[0], nullptr, figures.labels[0]);
    case Size::S2x1:
      return tiles.drawMetrics(tile, figures.values, figures.labels, 2);
    case Size::S4x1:
      return tiles.drawMetrics(tile, figures.values, figures.labels, 4);
    case Size::S2x2:
      tiles.drawTileFrame(tile);
      return drawFigureRows(context, tile, figures, 2, false);
    case Size::S4x2:
      tiles.drawTileFrame(tile);
      return drawFigureRows(context, tile, figures, figures.count > 4 ? 4 : 2, figures.count <= 4);
  }
}

}  // namespace BookOrbitHomeStatsFigures
