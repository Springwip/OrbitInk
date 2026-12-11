#pragma once

#include "AppCapabilities.h"
#include "BookOrbitHomePagesStore.h"

class GfxRenderer;
struct Rect;

// The BookOrbit Home's grid of 4 columns by 6 rows and where its tiles and covers sit,
// apart from its drawing: the widgets draw and plan their covers from the same rects, so
// a sync fetches them at the sizes Home draws (BookOrbitHomeCovers). Which widget goes
// where is BookOrbitHomePages'.
namespace BookOrbitHomeLayout {

constexpr int kMaxBooks = 4;  // the current book and three rows
constexpr int kMargin = ORBITINK_UI_PX(12);
constexpr int kGap = ORBITINK_UI_PX(8);
constexpr int kPad = ORBITINK_UI_PX(12);
constexpr int kColumns = BookOrbitHomePages::kColumns;
constexpr int kRowCount = BookOrbitHomePages::kRows;
constexpr int kIconSize = ORBITINK_UI_DENSITY_HIGH ? 32 : 24;
// The hand-drawn 24 px bitmaps (streak, time of day) have no larger copy: they are
// centred in the icon's place.
constexpr int kRawIconSize = 24;
constexpr int kRawIconInset = (kIconSize - kRawIconSize) / 2;  // the icons in tile headers
constexpr int kBookPad = ORBITINK_UI_PX(13);                   // inside the current book's tile
constexpr int kBookRowHeaderHeight = ORBITINK_UI_PX(33);
constexpr int kBookRowCoverInset = ORBITINK_UI_PX(10);
constexpr int kShelfCoverTop = ORBITINK_UI_PX(36);
constexpr int kShelfCaptionHeight = ORBITINK_UI_PX(22);
// How far the selection ring is drawn outside what it selects.
constexpr int kRingOutset = ORBITINK_UI_PX(4);
// The tiles' look, shared with the Home menu's tiles (MinimalTheme::drawButtonMenu).
constexpr int kTileRadius = ORBITINK_UI_PX(10);
constexpr int kRingWidth = ORBITINK_UI_PX(3);
// The rule a tile opens with (BookOrbitHomeTiles::drawTileFrame).
constexpr int kRuleWidth = ORBITINK_UI_DENSITY_HIGH ? 2 : 1;
constexpr int kTitleRowTop = ORBITINK_UI_PX(27);  // the page title, under the status bar

struct Grid {
  int top = 0;
  int contentWidth = 0;
  int cellWidth = 0;
  int rowHeight = 0;
  int height = 0;
};

Grid grid(const GfxRenderer& renderer);

// How tall a tile spanning this many rows is.
int spanHeight(const Grid& grid, int rows);

// How tall a book row is: three fit under the header of a two-row tile, and a one-row
// tile has room for one, so every size shares the rows' covers.
int bookRowHeight(const Grid& grid);

// A rectangle of cells. The last column ends on the content's right edge.
Rect cell(const Grid& grid, int column, int row, int columns = 1, int rows = 1);
Rect slotRect(const Grid& grid, const BookOrbitHomePages::Slot& slot);

// A book row under a tile's header, the rows stacked, or count of them side by side.
Rect bookRowRect(const Grid& grid, const Rect& tile, int rowIndex);
Rect bookColumnRect(const Grid& grid, const Rect& tile, int index, int count);

// Where a cover sits in the current book's tile, and in a book row. A two-by-two tile
// keeps two lines of text under its cover.
Rect heroCoverRect(const Rect& tile);
Rect squareHeroCoverRect(const Rect& tile);
Rect rowCoverRect(const Rect& row);

// One of count covers across a shelf tile, with its caption under it.
Rect shelfCoverRect(const Rect& tile, int index, int count);

}  // namespace BookOrbitHomeLayout
