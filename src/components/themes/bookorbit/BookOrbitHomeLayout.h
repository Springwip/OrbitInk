#pragma once

#include "AppCapabilities.h"
#include "BookOrbitHomePagesStore.h"
#include "components/OrbitInkTokens.h"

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

// The book-first Home (Layout::Focus), in R3 reference px (OrbitInkTokens::r3): the date, the
// current book's card, the other books, two reading figures, and the sync line with the page
// dots just above the navigation bar. A two-line title moves what is under it down.
#if ORBITINK_UI_DENSITY_HIGH
// The Metalio (interface v10), in its own pixels: a large cover at the right of the text, the
// other books two by two, then the reading strip.
constexpr int kFocusHeroTop = 150;
constexpr int kFocusHeroMinHeight = 414;
constexpr int kFocusHeroMaxHeight = 484;
constexpr int kFocusShelfLabel = 113;  // the heading, above the first row
constexpr int kFocusShelfColumns = 2;
constexpr int kFocusShelfRow = 109;      // up to the band
constexpr int kFocusBandHeight = 192;    // its heading and the strip
constexpr int kFocusAccountHeight = 62;  // the sync line and the page dots, on the navigation bar
constexpr int kFocusTallRows = 2;        // other books: one line of two
#else
constexpr int kFocusHeroTop = 113;       // the date line, then the card
constexpr int kFocusTextLeft = 154;      // beside the cover
constexpr int kFocusTitleStep = 32;      // each title line past the first moves the rest down
constexpr int kFocusShelfTop = 326;      // "Other readings", under a one-line title
constexpr int kFocusShelfLabel = 39;     // its heading, above the first row
constexpr int kFocusAccountHeight = 42;  // the sync line and the page dots, on the navigation bar
constexpr int kFocusTallRows = 4;        // other books on a tall screen
constexpr int kFocusShelfColumns = 1;
constexpr int kFocusShelfRow = 75;
constexpr int kFocusBandGap = 0;
constexpr int kFocusBandHeight = 90;  // "My reading" and its two figures
#endif
constexpr int kFocusAccountWidth = ORBITINK_UI_DENSITY_HIGH ? 505 : 390;  // the page dots take the rest
constexpr int kFocusRows = 2;                                             // other books on the A4
constexpr int kFocusTallScreen = 900;                                     // from this height (R3 px) the screen is tall
// The recent books the Home reads: the current one and the most rows any page lists.
constexpr int kHomeBooks = 1 + (kFocusTallRows > kMaxBooks - 1 ? kFocusTallRows : kMaxBooks - 1);

struct Grid {
  int top = 0;
  int contentWidth = 0;
  int cellWidth = 0;
  int rowHeight = 0;
  int height = 0;
  // The compact Home (Layout::Essentials) follows R3 01-home exactly: each of its six slots
  // has the design's own rectangle instead of a grid cell (see editorialSlot()).
  bool editorial = false;
  int left = kMargin;
  int columnGap = kGap;
  int rowTop[kRowCount + 1] = {};
  int editorialSlots[6][4] = {};  // x, y, width, height per Essentials slot
  // The book-first Home (Layout::Focus): also editorial, with four slots, the book's hero
  // (row 0), the band of figures (row 2), the other books (row 3) and the account (row 5).
  bool focus = false;
  bool focusList = false;  // the other books as rows of a list instead of columns
  bool focusLong = false;  // a long title: smaller, beside a smaller cover (Metalio)
};

// How many lines the current book's title takes on the EEGO A4's Home (one or two).
int focusTitleLines(const GfxRenderer& renderer, const char* title);

#if ORBITINK_UI_DENSITY_HIGH
// How the current book's title and author are set on the Metalio's Home, which decides the
// height of the card and the size of its cover.
struct FocusCopy {
  int titleFont = 0;
  int titlePixels = 0;
  int titleLines = 1;
  int authorFont = 0;
  int authorLines = 0;
  int width = 0;
  bool longTitle = false;
  int titleOffset() const { return 38 + (titlePixels * 718 + 700) / 1000; }  // the first baseline
  int titleStep() const { return (titlePixels * 101 + 50) / 100; }
  int authorOffset() const {
    return titleOffset() + (titleLines - 1) * titleStep() + (titlePixels * 292 + 500) / 1000 + 32;
  }
  static constexpr int kAuthorStep = 31;
  int percentOffset() const { return authorOffset() + (authorLines - 1) * kAuthorStep + 50; }
  int trackOffset() const { return percentOffset() + 14; }
  int buttonOffset() const { return trackOffset() + 19; }
  int height() const { return buttonOffset() + 76; }
  int cardHeight() const;
};
FocusCopy focusCopy(const GfxRenderer& renderer, const char* title, const char* author);
#endif

// The grid a page of this layout lays its tiles on. The compact Home's slots depend on
// whether there is a book to resume (R3 01-home and 01-home-empty).
// The current book's cover on the book-first Home (beta4.json `current-cover`).
Rect focusCoverRect(const Rect& hero, bool longTitle = false);
// The index-th of the other books on the book-first Home: an 80 px book row, and its cover.
Rect focusShelfItemRect(const Rect& shelf, int index, bool list);
Rect focusShelfCoverRect(const Rect& shelf, int index, bool list);
int focusShelfCount(bool list);

// `otherRows`: the other books the book-first Home lists (at most focusShelfCount()). `title`
// and `author` are the current book's: on the Metalio they set the card's height.
Grid grid(const GfxRenderer& renderer, BookOrbitHomePages::Layout layout = BookOrbitHomePages::Layout::Home,
          bool hasBook = true, int otherRows = kFocusTallRows, const char* title = nullptr,
          const char* author = nullptr);

// The main navigation bar along the bottom of the Home (OrbitNavBar): its height.
constexpr int kNavBarHeight = OrbitInkTokens::kNavHeight;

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
