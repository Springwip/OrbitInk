#include "BookOrbitHomeLayout.h"

#include <DisplayCharset.h>
#include <GfxRenderer.h>
#include <HalGPIO.h>
#include <I18n.h>

#include <algorithm>

#include "AppCapabilities.h"
#include "components/OrbitInkType.h"
#include "components/OrbitInkUi.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace BookOrbitHomeLayout {
namespace {
constexpr int kContentTop = ORBITINK_UI_PX(70);
constexpr int kContentBottomInset = ORBITINK_UI_PX(48);  // the button hints or the touch footer, and a gap
constexpr int kBookRowsPadding = ORBITINK_UI_PX(6);
// The rows are sized for the two-row tile Home gives the books being read by default.
constexpr int kBookTileRows = 2;
// Under a shelf's captions, room for the selection ring and 4 px of white above the
// tile's border.
constexpr int kShelfBottomReserve = kRingOutset + 4;

int shelfCoverWidth(const Rect& tile, const int count) {
  return std::min((tile.height - kShelfCoverTop - kShelfCaptionHeight - kShelfBottomReserve) * 2 / 3,
                  (tile.width - 2 * kPad - (count - 1) * kGap) / count);
}
}  // namespace

Grid grid(const GfxRenderer& renderer, const BookOrbitHomePages::Layout layout, const bool hasBook, const int otherRows,
          [[maybe_unused]] const char* title, [[maybe_unused]] const char* author) {
  Grid out;
  // OrbitInk chrome: the page's title sits on the shared heading line (as Library and
  // Settings), so the tiles start under it.
  out.top =
      OrbitInkUi::chromeApplies() ? OrbitInkTokens::r3(104) : kContentTop + UITheme::getTopStatusBarInset(renderer);
  out.contentWidth = renderer.getScreenWidth() - 2 * kMargin;
  out.cellWidth = (out.contentWidth - (kColumns - 1) * kGap) / kColumns;
  // Touch boards keep the main navigation bar at the bottom.
  // Under the OrbitInk chrome the page dots sit just above the bar: the tiles stop short
  // of them (0.1.0-beta.1 report: the dots overlapped the last tiles).
  const int bottom = renderer.getScreenHeight() - (gpio.hasTouch() ? kNavBarHeight : kContentBottomInset) -
                     (OrbitInkUi::chromeApplies() ? OrbitInkTokens::r3(18) : 0);
  out.height = bottom - out.top;
  out.rowHeight = (out.height - (kRowCount - 1) * kGap) / kRowCount;
  for (int row = 0; row <= kRowCount; row++) out.rowTop[row] = out.top + row * (out.rowHeight + kGap);
  if (layout == BookOrbitHomePages::Layout::Focus) {
    // The current book's card, "Other readings" and its rows, the two reading figures; the
    // sync line sits on the navigation bar. Absent rows collapse; a tall screen (the Metalio)
    // shows up to four. Without a book the card's slot takes the page for the empty state.
    using OrbitInkTokens::r3;
    out.editorial = true;
    out.focus = true;
    out.left = OrbitInkTokens::kMargin;
    out.columnGap = OrbitInkTokens::kGap;
    out.contentWidth = renderer.getScreenWidth() - 2 * out.left;
    out.focusList = renderer.getScreenHeight() >= r3(kFocusTallScreen);
#if ORBITINK_UI_DENSITY_HIGH
    const FocusCopy copy = focusCopy(renderer, title, author);
    out.focusLong = copy.longTitle;
    const int heroTop = kFocusHeroTop;
    const int heroHeight = hasBook ? copy.cardHeight() : bottom - heroTop;
    const int shelfTop = heroTop + heroHeight;
    const int accountTop = renderer.getScreenHeight() - kNavBarHeight - kFocusAccountHeight;
    // A shorter canvas (a screen calibration taller than the default) leaves the other books
    // out rather than run into the sync line.
    const bool shelf =
        hasBook && otherRows > 0 && shelfTop + kFocusShelfLabel + kFocusShelfRow + kFocusBandHeight <= accountTop;
    const int shelfHeight = shelf ? kFocusShelfLabel + kFocusShelfRow : 0;
    const int bandTop = hasBook ? shelfTop + shelfHeight : 0;
    const int bandHeight = hasBook ? kFocusBandHeight : 0;
    const int accountHeight = hasBook ? kFocusAccountHeight : 0;
    const int designAccountWidth = kFocusAccountWidth;
#else
    const int heroTop = r3(kFocusHeroTop);
    const int shelfTop = r3(kFocusShelfTop) + (hasBook ? (focusTitleLines(renderer, title) - 1) * kFocusTitleStep : 0);
    // A shorter canvas (a screen calibration taller than the default) lists fewer rows rather
    // than run into the sync line.
    const int accountHeight = hasBook ? r3(kFocusAccountHeight) : 0;
    const int accountTop = renderer.getScreenHeight() - kNavBarHeight - r3(kFocusAccountHeight);
    const int lines = r3(kFocusBandGap) + r3(kFocusBandHeight);
    int rows = hasBook ? std::clamp(otherRows, 0, focusShelfCount(out.focusList)) : 0;
    const auto shelfLines = [](const int books) { return (books + kFocusShelfColumns - 1) / kFocusShelfColumns; };
    while (rows > 0 && shelfTop + r3(kFocusShelfLabel) + shelfLines(rows) * r3(kFocusShelfRow) + lines > accountTop)
      rows--;
    const int shelfHeight = rows > 0 ? r3(kFocusShelfLabel) + shelfLines(rows) * r3(kFocusShelfRow) : 0;
    const int bandTop = hasBook ? shelfTop + shelfHeight + r3(kFocusBandGap) : 0;
    const int bandHeight = hasBook ? r3(kFocusBandHeight) : 0;
    const int heroHeight = hasBook ? shelfTop - heroTop : bottom - heroTop;
    const int designAccountWidth = r3(kFocusAccountWidth);
#endif
    // Wide side insets shorten the sync line: the page dots keep the right end of its row.
    const int accountWidth = std::min(designAccountWidth, out.contentWidth - r3(40));
    const int slots[4][4] = {{out.left, heroTop, out.contentWidth, heroHeight},
                             {out.left, bandTop, out.contentWidth, bandHeight},
                             {out.left, shelfTop, out.contentWidth, shelfHeight},
                             {out.left, accountHeight > 0 ? accountTop : 0, accountWidth, accountHeight}};
    for (int slot = 0; slot < 4; slot++) {
      for (int i = 0; i < 4; i++) out.editorialSlots[slot][i] = slots[slot][i];
    }
    out.top = heroTop;
    out.height = bottom - heroTop;
    return out;
  }
  if (layout != BookOrbitHomePages::Layout::Essentials) return out;

  // R3 01-home (native px): the resume card, the week and the streak, the annual goal, the
  // other books being read (the Metalio's extra height only), the last sync. Without a book
  // (01-home-empty) the empty state takes the card's place and more, the figures move down,
  // and neither the goal nor the sync line is shown.
  out.editorial = true;
  out.left = OrbitInkTokens::kMargin;
  out.columnGap = OrbitInkTokens::kGap;
  out.contentWidth = renderer.getScreenWidth() - 2 * out.left;
#if ORBITINK_UI_DENSITY_HIGH
  static constexpr int kWith[6][4] = {{30, 176, 624, 273}, {30, 463, 305, 149}, {349, 463, 305, 149},
                                      {30, 627, 624, 134}, {30, 776, 624, 271}, {30, 1049, 624, 68}};
  static constexpr int kWithout[6][4] = {{30, 176, 624, 377}, {30, 565, 305, 146}, {349, 565, 305, 146},
                                         {30, 0, 624, 0},     {30, 0, 624, 0},     {30, 0, 624, 0}};
#else
  static constexpr int kWith[6][4] = {{24, 142, 504, 220}, {24, 374, 246, 120}, {282, 374, 246, 120},
                                      {24, 506, 504, 108}, {24, 0, 504, 0},     {24, 622, 504, 66}};
  static constexpr int kWithout[6][4] = {{24, 142, 504, 302}, {24, 456, 246, 118}, {282, 456, 246, 118},
                                         {24, 0, 504, 0},     {24, 0, 504, 0},     {24, 0, 504, 0}};
#endif
  // A wider canvas than the design's (none today) keeps the cards on the left margin and
  // stretches the full-width ones.
  // A narrower one (a screen calibration wider than the default) shrinks both halves of a
  // side-by-side pair, so they keep their gap instead of overlapping.
  const int extra = renderer.getScreenWidth() - OrbitInkTokens::r3(552);
  const int halfShrink = extra < 0 ? extra / 2 : 0;
  for (int slot = 0; slot < 6; slot++) {
    const int* r = hasBook ? kWith[slot] : kWithout[slot];
    const bool full = r[2] > OrbitInkTokens::r3(300);
    const bool right = !full && r[0] > OrbitInkTokens::r3(200);
    out.editorialSlots[slot][0] = r[0] + (right ? (extra < 0 ? halfShrink : extra) : 0);
    out.editorialSlots[slot][1] = r[1];
    out.editorialSlots[slot][2] = r[2] + (full ? extra : right ? (extra < 0 ? extra - halfShrink : 0) : halfShrink);
    out.editorialSlots[slot][3] = r[3];
  }
  // A shorter canvas (a screen calibration taller than the default) would push the last
  // sync line under the navigation bar and onto the page dots (0.1.0-beta.3 A4 report). The
  // cards keep their drawn contents, so the gaps between them close first, down to r3(6),
  // and the cards under each gap move up with it; when that is not enough room, the sync
  // line gives way, as without a book. The default canvas ends exactly at the sync line, so
  // nothing moves there.
  if (hasBook) {
    const int navTop = renderer.getScreenHeight() - kNavBarHeight;
    int need = std::max(0, kWith[5][1] + kWith[5][3] - navTop);
    int lift = 0;
    int above = kWith[0][1] + kWith[0][3];
    for (int slot = 1; slot < 6 && need > 0; slot++) {
      if (slot == 2 || kWith[slot][3] == 0) continue;  // the streak moves with the week
      // The sync line's icon and text start under its slot's top.
      const int visibleTop = kWith[slot][1] + (slot == 5 ? OrbitInkTokens::r3(630) - OrbitInkTokens::r3(622) : 0);
      const int take = std::min(need, std::max(0, visibleTop - above - OrbitInkTokens::r3(6)));
      lift += take;
      need -= take;
      for (int moved = slot; moved < 6; moved++) {
        if (moved == 2 && slot > 1) continue;
        if (kWith[moved][3] != 0) out.editorialSlots[moved][1] = kWith[moved][1] - lift;
      }
      above = kWith[slot][1] + kWith[slot][3];
    }
    if (need > 0) {
      out.editorialSlots[5][1] = 0;
      out.editorialSlots[5][3] = 0;
    }
  }
  out.top = out.editorialSlots[0][1];
  out.height = bottom - out.top;
  return out;
}

Rect focusCoverRect(const Rect& hero, const bool longTitle) {
#if ORBITINK_UI_DENSITY_HIGH
  // Against the right margin, centred on the card's text.
  const int width = longTitle ? 152 : 199;
  const int height = longTitle ? 228 : 299;
  const int middle = hero.y + hero.height / 2 + (longTitle ? 0 : 2);
  return Rect{hero.x + hero.width - width, middle - height / 2, width, height};
#else
  // Centred on the text and its buttons beside it, from 27 px under the card's top.
  constexpr int kWidth = 117, kHeight = 175, kTextTop = 27;
  (void)longTitle;
  return Rect{hero.x, hero.y + (kTextTop + hero.height - kHeight + 1) / 2, kWidth, kHeight};
#endif
}

int focusTitleLines(const GfxRenderer& renderer, const char* title) {
  if (!title || !title[0]) return 1;
  const int font = display_charset::fits(title) ? TITLE_FONT_ID : UI_12_FONT_ID;
  const int width = renderer.getScreenWidth() - OrbitInkTokens::kMargin - ORBITINK_UI_PX(154);
  return std::clamp(static_cast<int>(renderer.wrappedText(font, title, width, 2, EpdFontFamily::BOLD).size()), 1, 2);
}

#if ORBITINK_UI_DENSITY_HIGH
int FocusCopy::cardHeight() const {
  const int padding = longTitle ? 46 : 78;
  return std::clamp(height() + padding, kFocusHeroMinHeight, kFocusHeroMaxHeight);
}

FocusCopy focusCopy(const GfxRenderer& renderer, const char* title, const char* author) {
  constexpr int kColumn = 600;
  FocusCopy copy;
  copy.width = kColumn - 199 - 23;
  copy.titlePixels = I18N.getLanguage() == Language::EN ? 49 : 57;
  copy.titleFont = uiFont(UiFace::Title670, copy.titlePixels, -33);
  copy.authorFont = renderer.filenameFontId(OrbitInkType::meta());
  if (title && title[0]) {
    copy.titleLines = static_cast<int>(renderer.wrappedText(copy.titleFont, title, copy.width, 3).size());
    if (copy.titleLines > 2) {
      copy.longTitle = true;
      copy.width = kColumn - 152 - 21;
      copy.titlePixels = 43;
      copy.titleFont = uiFont(UiFace::Title670, copy.titlePixels, -33);
      copy.titleLines = static_cast<int>(renderer.wrappedText(copy.titleFont, title, copy.width, 4).size());
    }
  }
  copy.titleLines = std::max(1, copy.titleLines);
  if (author && author[0]) {
    copy.authorLines = static_cast<int>(renderer.wrappedText(copy.authorFont, author, copy.width, 2).size());
    // Four lines of title leave the author one.
    if (copy.titleLines > 3) copy.authorLines = std::min(copy.authorLines, 1);
  }
  return copy;
}
#endif

int focusShelfCount(const bool list) { return list ? kFocusTallRows : kFocusRows; }

Rect focusShelfItemRect(const Rect& shelf, const int index, const bool) {
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int kColumnGap = 20;
  const int width = (shelf.width - kColumnGap) / kFocusShelfColumns;
  return Rect{shelf.x + index % kFocusShelfColumns * (width + kColumnGap), shelf.y + kFocusShelfLabel, width,
              kFocusShelfRow};
#else
  using OrbitInkTokens::r3;
  return Rect{shelf.x, shelf.y + r3(kFocusShelfLabel) + index * r3(kFocusShelfRow), shelf.width, r3(kFocusShelfRow)};
#endif
}

Rect focusShelfCoverRect(const Rect& shelf, const int index, const bool list) {
  const Rect item = focusShelfItemRect(shelf, index, list);
#if ORBITINK_UI_DENSITY_HIGH
  return Rect{item.x, item.y, 61, 92};
#else
  // OrbitInkUi::bookRowRects()'s cover.
  return Rect{item.x, item.y + 6, 42, 63};
#endif
}

int spanHeight(const Grid& grid, const int rows) { return rows * grid.rowHeight + (rows - 1) * kGap; }

int bookRowHeight(const Grid& grid) {
  return (spanHeight(grid, kBookTileRows) - kBookRowHeaderHeight - kBookRowsPadding) / (kMaxBooks - 1);
}

Rect cell(const Grid& grid, const int column, const int row, const int columns, const int rows) {
  if (grid.focus) {
    const int slot = row == 0 ? 0 : row == 2 ? 1 : row == 3 ? 2 : row == 5 ? 3 : -1;
    if (slot < 0) return Rect{grid.left, 0, 0, 0};
    const int* r = grid.editorialSlots[slot];
    return Rect{r[0], r[1], r[2], r[3]};
  }
  if (grid.editorial) {
    // Essentials' slots by where they start: the book (row 0), the week and the streak
    // (row 2, left and right), the goal (3), the other books (4), the sync line (5).
    int slot = -1;
    if (row == 0) slot = 0;
    if (row == 2) slot = column < 2 ? 1 : 2;
    if (row >= 3 && row <= 5) slot = row;
    if (slot < 0) return Rect{grid.left, 0, 0, 0};
    const int* r = grid.editorialSlots[slot];
    return Rect{r[0], r[1], r[2], r[3]};
  }
  const int x = kMargin + column * (grid.cellWidth + kGap);
  const int y = grid.top + row * (grid.rowHeight + kGap);
  // What the division by four left over goes to the last column.
  const int right =
      column + columns >= kColumns ? kMargin + grid.contentWidth : x + columns * grid.cellWidth + (columns - 1) * kGap;
  return Rect{x, y, right - x, spanHeight(grid, rows)};
}

Rect slotRect(const Grid& grid, const BookOrbitHomePages::Slot& slot) {
  return cell(grid, slot.column, slot.row, slot.columns, slot.rows);
}

Rect bookRowRect(const Grid& grid, const Rect& tile, const int rowIndex) {
  const int rowHeight = bookRowHeight(grid);
  return Rect{tile.x + ORBITINK_UI_PX(5), tile.y + kBookRowHeaderHeight + rowIndex * rowHeight,
              tile.width - ORBITINK_UI_PX(10), rowHeight};
}

Rect bookColumnRect(const Grid& grid, const Rect& tile, const int index, const int count) {
  const Rect row = bookRowRect(grid, tile, 0);
  const int width = row.width / count;
  return Rect{row.x + index * width, row.y, width, row.height};
}

Rect heroCoverRect(const Rect& tile) {
  const int height = tile.height - 2 * kBookPad;
  return Rect{tile.x + kBookPad, tile.y + kBookPad, height * 2 / 3, height};
}

Rect squareHeroCoverRect(const Rect& tile) {
  constexpr int kTextHeight = ORBITINK_UI_PX(52);  // a title and an author under the cover
  const int height = std::min(tile.height - 2 * kBookPad - kTextHeight, (tile.width - 2 * kBookPad) / 2 * 3 / 2);
  return Rect{tile.x + kBookPad, tile.y + kBookPad, height * 2 / 3, height};
}

Rect rowCoverRect(const Rect& row) {
  const int height = row.height - kBookRowCoverInset;
  return Rect{row.x + ORBITINK_UI_PX(7), row.y + ORBITINK_UI_PX(5), height * 2 / 3, height};
}

// The covers on a shelf, and the room under them for a caption. The ring needs the
// title's last pixels to end above it, and the neighbouring cover to start clear of it.
Rect shelfCoverRect(const Rect& tile, const int index, const int count) {
  const int width = shelfCoverWidth(tile, count);
  const int gap = count > 1 ? (tile.width - 2 * kPad - count * width) / (count - 1) : 0;
  return Rect{tile.x + kPad + index * (width + gap), tile.y + kShelfCoverTop, width,
              width * 3 / 2 + kShelfCaptionHeight};
}

}  // namespace BookOrbitHomeLayout
