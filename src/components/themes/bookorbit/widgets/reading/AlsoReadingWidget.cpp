// The other books being read: on the card, then what the server says is being read
// elsewhere, with a link to all of them.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "AppCapabilities.h"
#include "UiFonts.h"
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
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::bookColumnRect;
using BookOrbitHomeLayout::bookRowRect;
using BookOrbitHomeLayout::kBookRowHeaderHeight;
using BookOrbitHomeLayout::kIconSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;
using BookOrbitHomeLayout::rowCoverRect;
using BookOrbitHomeText::bookTitle;
using BookOrbitHomeText::formatPercent;

// The count of what the link opens: the server's books in progress once a sync has
// counted them, the recent books on the card before that or without an account.
void formatAlsoReadingLink(const BookOrbitHomeModel& model, char* out, const size_t outSize) {
  const auto count = model.snapshot && model.snapshot->continueTotal >= 0
                         ? static_cast<unsigned>(model.snapshot->continueTotal)
                         : static_cast<unsigned>(model.data.recentBookCount);
  snprintf(out, outSize, tr(STR_HOME_ALL_FORMAT), count);
}

// Button boards ring the header's link alone, clear of its text so that erasing the ring
// leaves the text whole, and right-aligned with the rows' rings. Touch boards draw no
// ring, so the whole header band takes the tap: an easier target than a line of text.
Rect alsoReadingLinkRect(const BookOrbitHomePageContext& context, const Rect& tile) {
  if (!context.showRing) return Rect{tile.x, tile.y, tile.width, kBookRowHeaderHeight};
  char link[24];
  formatAlsoReadingLink(context.model, link, sizeof(link));
  // The text ends kPad from the tile's edge; the ring keeps 4 px from it on either side,
  // and ends on the header band's last line, just above the first row.
  const int right = tile.x + tile.width - ORBITINK_UI_PX(5);
  const int width = context.renderer.getTextWidth(SMALL_FONT_ID, link) + kPad + 2;
  return Rect{right - width, tile.y + ORBITINK_UI_PX(4), width, kBookRowHeaderHeight - 4};
}

// How many rows a tile this size has room for: three stacked under the header of a
// two-row tile or side by side on a band, one on a narrow single row.
int alsoReadingRowSlots(const Size size) {
  switch (size) {
    case Size::S1x1:
    case Size::S2x1:
      return 1;
    case Size::S2x2:
    case Size::S4x1:
    case Size::S4x2:
      break;
  }
  return BookOrbitHomeLayout::kMaxBooks - 1;
}

int alsoReadingRowCount(const BookOrbitHomeModel& model, const Size size) {
  return std::min(model.rowCount, alsoReadingRowSlots(size));
}

Rect alsoReadingRowRect(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const int index) {
  if (at.size() == Size::S4x1) {
    return bookColumnRect(context.grid, at.rect, index, BookOrbitHomeLayout::kMaxBooks - 1);
  }
  return bookRowRect(context.grid, at.rect, index);
}

void drawBookRowCover(const BookOrbitHomePageContext& context, const BookOrbitHomeModel::Row& book, const Rect& slot) {
  if (book.local != nullptr) {
    context.tiles.drawCover(*book.local, slot, false);
    return;
  }
  char path[64];
  BookOrbitHomeStore::coverPath(*book.remote, slot.width, slot.height, path, sizeof(path));
  context.tiles.drawCoverFile(path, slot, false);
}

const char* rowTitle(const BookOrbitHomeModel::Row& book) {
  return book.local != nullptr ? bookTitle(*book.local) : book.remote->title;
}

// A book being read: its cover, its title, and its progress under it. A row narrower than
// a full tile's has the title in the small font and no cloud for a book off the card.
void drawBookRow(const BookOrbitHomePageContext& context, const Rect& row, const BookOrbitHomeModel::Row& book) {
  const BookOrbitHomeTiles& tiles = context.tiles;
  const Rect slot = rowCoverRect(row);
  drawBookRowCover(context, book, slot);
  const int x = slot.x + slot.width + ORBITINK_UI_PX(12);
  const int right = row.x + row.width - ORBITINK_UI_PX(7);
  const int width = right - x;
  const bool narrow = row.width < 200;
  tiles.drawFitted(narrow ? SMALL_FONT_ID : UI_10_FONT_ID, x, row.y + ORBITINK_UI_PX(4), rowTitle(book), width, true);
  if (!narrow && !book.opensFromCard())
    drawLucideIcon(context.renderer, HOME_ICON(cloud_down), right - 66, row.y + ORBITINK_UI_PX(28));
  if (book.progress < 0.0f) return;
  char percent[8];
  formatPercent(book.progress, percent, sizeof(percent));
  const int barWidth = narrow ? width - context.renderer.getTextWidth(SMALL_FONT_ID, percent) - 8 : width - 76;
  tiles.drawProgressBar(x, row.y + ORBITINK_UI_PX(36), barWidth, 7, book.progress / 100.0f);
  tiles.drawRightAligned(SMALL_FONT_ID, right, row.y + ORBITINK_UI_PX(29), percent);
}

// The next book's cover with its percentage beside it and its title under it.
void drawAlsoReadingCell(const BookOrbitHomePageContext& context, const Rect& tile) {
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel& model = context.model;
  if (model.rowCount == 0) return tiles.drawCell(tile, nullptr, nullptr, nullptr, tr(STR_HOME_ALSO_READING));
  tiles.drawTileFrame(tile);
  const BookOrbitHomeModel::Row& book = model.rows[0];
  // A row's cover, so that both draw the same file.
  const Rect rowCover = rowCoverRect(bookRowRect(context.grid, tile, 0));
  const Rect slot{tile.x + kPad, tile.y + ORBITINK_UI_PX(10), rowCover.width, rowCover.height};
  drawBookRowCover(context, book, slot);
  const int x = slot.x + slot.width + ORBITINK_UI_PX(8);
  if (book.progress >= 0.0f) {
    char percent[8];
    formatPercent(book.progress, percent, sizeof(percent));
    tiles.drawFitted(SMALL_FONT_ID, x, slot.y, percent, tile.x + tile.width - kPad - x, true);
  }
  if (!book.opensFromCard())
    drawLucideIcon(context.renderer, HOME_ICON(cloud_down), x, slot.y + slot.height - kIconSize);
  tiles.drawTileFooter(tile, rowTitle(book));
}

// R3 01-home on the Metalio: under the goal, "Also reading" and two rows, each a cover, the
// title, the author and the progress, a chevron and a rule. The A4's canvas has no room for
// them: R3 shows nothing there (the books stay in the Library and the BookOrbit catalog).
// Native offsets from the slot's top (Metalio 776): label baseline +43, rows every 104 from
// +74 (cover 59 x 84, title baseline +28, author +67, chevron +26, rule +91).
constexpr int kEditorialRows = 2;
constexpr int kRowsTop = 74;
constexpr int kRowPitch = 104;

bool editorialRoom(const BookOrbitHomeTile& at) { return at.rect.height >= kRowsTop + kEditorialRows * kRowPitch - 13; }

Rect editorialRowRect(const Rect& tile, const int index) {
  return Rect{tile.x, tile.y + kRowsTop + index * kRowPitch, tile.width, kRowPitch - 13};
}

Rect editorialCoverRect(const Rect& tile, const int index) {
  const Rect row = editorialRowRect(tile, index);
  return Rect{row.x, row.y, 59, 84};
}

void drawAlsoReadingEditorial(const BookOrbitHomePageContext& context, const Rect& tile) {
  using OrbitInkUi::Align;
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeModel& model = context.model;
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{tile.x, tile.y + 8, tile.width, 50}, tile.y + 43,
                       tr(STR_HOME_ALSO_READING), Align::Start, EpdFontFamily::BOLD);
  const int shown = std::min(model.rowCount, kEditorialRows);
  for (int i = 0; i < shown; i++) {
    const BookOrbitHomeModel::Row& book = model.rows[static_cast<size_t>(i)];
    const Rect row = editorialRowRect(tile, i);
    drawBookRowCover(context, book, editorialCoverRect(tile, i));
    const int x = row.x + 75;
    const int width = row.width - 75 - 50;
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{x, row.y, width, 40}, row.y + 28, rowTitle(book), Align::Start,
                         EpdFontFamily::BOLD);
    char line[96];
    const char* author = book.author();
    char percent[8] = "";
    if (book.progress >= 0.0f) formatPercent(book.progress, percent, sizeof(percent));
    if (author[0] && percent[0]) {
      snprintf(line, sizeof(line), "%s \xC2\xB7 %s", author, percent);
    } else {
      snprintf(line, sizeof(line), "%s", author[0] ? author : percent);
    }
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{x, row.y + 42, width, 36}, row.y + 67, line);
    drawLucideIcon(renderer, ORBITINK_ICON(chevron_right), row.x + row.width - 39, row.y + 26);
    OrbitInkUi::drawRule(renderer, row.x, row.y + 91, row.width);
  }
}

// The book-first Home's other books: "Other readings" and "View all" on one section line,
// then one book row each (OrbitInkUi::drawBookRow), with a play button that resumes a book on
// the card, one the server lists included (download for one only on the server).
Rect focusLinkRect(const BookOrbitHomePageContext& context, const Rect& tile) {
#if ORBITINK_UI_DENSITY_HIGH
  (void)context;
  return Rect{tile.x + tile.width / 2, tile.y + 20, tile.width / 2, 72};
#else
  using OrbitInkTokens::r3;
  const int x = context.renderer.getScreenWidth() - (r3(552) - r3(352));
  return Rect{x, tile.y, tile.x + tile.width - x, r3(BookOrbitHomeLayout::kFocusShelfLabel)};
#endif
}

// One other book: its button, and the rest of its place, which opens its detail.
OrbitInkUi::BookRowRects focusItemRects(const GfxRenderer& renderer, const Rect& item) {
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int kButton = 68;
  const int x = item.x + item.width - kButton;
  return {Rect{}, Rect{x, item.y, kButton, 92}, Rect{item.x, item.y, item.width - kButton, item.height}};
#else
  return OrbitInkUi::bookRowRects(renderer, item.y, item.height);
#endif
}

#if ORBITINK_UI_DENSITY_HIGH
// The Metalio's half-width place: beside the cover, the title, the author and the percentage;
// the play icon alone at the right.
void drawFocusCell(const GfxRenderer& renderer, const Rect& item, const Rect& cover, const char* title,
                   const char* author, const char* percent, const freeink::Icon& action) {
  constexpr int kTitleStep = 27;
  constexpr int kAuthorStep = 25;
  constexpr int kFixed = 5 + 7 + 28;  // the gaps and the percentage's line
  const Rect button = focusItemRects(renderer, item).action;
  drawLucideIcon(renderer, action, button.x + 17, button.y + (button.height - action.h) / 2);
  const int x = cover.x + cover.width + 9;
  const int width = button.x - 5 - x;
  const int titleFont = renderer.filenameFontId(uiFont(UiFace::Title700, 26));
  const int authorFont = renderer.filenameFontId(uiFont(UiFace::Sans500, 21));
  const auto lines = [&](const int font, const char* text) {
    return text[0] ? static_cast<int>(renderer.wrappedText(font, text, width, 2).size()) : 0;
  };
  const int titles = std::max(1, lines(titleFont, title));
  const int authors = lines(authorFont, author);
  // The block is centred on the cover, whatever its lines.
  const int top = cover.y + (cover.height - titles * kTitleStep - authors * kAuthorStep - kFixed) / 2;
  int baseline = top + 19;
  OrbitInkUi::drawWrapped(renderer, titleFont, Rect{x, top, width, titles * kTitleStep}, baseline, kTitleStep, title,
                          titles);
  baseline += (titles - 1) * kTitleStep + 32;
  const Rect authorBox{x, baseline - 21, width, authors * kAuthorStep + 4};
  OrbitInkUi::drawWrapped(renderer, authorFont, authorBox, baseline, kAuthorStep, author, authors);
  OrbitInkUi::toneQuiet(renderer, authorBox);
  baseline += (authors - 1) * kAuthorStep + 33;
  OrbitInkUi::drawText(renderer, uiFont(UiFace::Sans700, 23), Rect{x, baseline - 23, width, 30}, baseline, percent);
}
#endif

#if ORBITINK_UI_DENSITY_HIGH
#define FOCUS_ICON(name) ORBITINK_ICON(name)
#else
#define FOCUS_ICON(name) ORBITINK_SMALL_ICON(name)
#endif

void drawAlsoReadingFocus(const BookOrbitHomePageContext& context, const Rect& tile, const bool list) {
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeModel& model = context.model;
  constexpr int kHeadingBaseline = ORBITINK_UI_DENSITY_HIGH ? 62 : 29;
  OrbitInkUi::drawSectionLine(renderer, tile.y + kHeadingBaseline, tr(STR_HOME_ALSO_READING), tr(STR_HOME_SEE_ALL));
  const int shown = std::min(model.rowCount, BookOrbitHomeLayout::focusShelfCount(list));
  for (int i = 0; i < shown; i++) {
    const Rect item = BookOrbitHomeLayout::focusShelfItemRect(tile, i, list);
    if (item.y + item.height > tile.y + tile.height) break;
    const BookOrbitHomeModel::Row& book = model.rows[static_cast<size_t>(i)];
    drawBookRowCover(context, book, BookOrbitHomeLayout::focusShelfCoverRect(tile, i, list));
    char percent[8] = "";
    if (book.progress >= 0.0f) formatPercent(book.progress, percent, sizeof(percent));
    const freeink::Icon& action = book.opensFromCard() ? FOCUS_ICON(play) : FOCUS_ICON(download);
#if ORBITINK_UI_DENSITY_HIGH
    drawFocusCell(renderer, item, BookOrbitHomeLayout::focusShelfCoverRect(tile, i, list), rowTitle(book),
                  book.author(), percent, action);
#else
    OrbitInkUi::drawBookRow(renderer, item.y, item.height, rowTitle(book), book.author(), percent, &action);
#endif
  }
}

class AlsoReadingWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
  void addCovers(const BookOrbitHomeLayout::Grid& grid, const BookOrbitHomeTile& at,
                 BookOrbitHomeStore::CoverPlan& covers) const override;
};

void AlsoReadingWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel& model = context.model;
  const Size size = at.size();
  if (at.focus) {
    if (model.rowCount > 0 && at.rect.height > 0) drawAlsoReadingFocus(context, tile, at.focusList);
    return;
  }
  if (at.editorial) {
    if (model.rowCount > 0 && editorialRoom(at)) drawAlsoReadingEditorial(context, tile);
    return;
  }
  if (size == Size::S1x1) return drawAlsoReadingCell(context, tile);
  char link[24];
  formatAlsoReadingLink(model, link, sizeof(link));
  const int linkWidth = context.renderer.getTextWidth(SMALL_FONT_ID, link);
  tiles.drawTileFrame(tile);
  tiles.drawFitted(UI_10_FONT_ID, tile.x + kPad, tile.y + ORBITINK_UI_PX(7), tr(STR_HOME_ALSO_READING),
                   tile.width - 3 * kPad - linkWidth, true);
  // At the title's height, which centres it in the ring alsoReadingLinkRect() draws.
  tiles.drawRightAligned(SMALL_FONT_ID, tile.x + tile.width - kPad, tile.y + ORBITINK_UI_PX(7), link);
  for (int i = 0; i < alsoReadingRowCount(model, size); i++) {
    drawBookRow(context, alsoReadingRowRect(context, at, i), model.rows[static_cast<size_t>(i)]);
  }
}

void AlsoReadingWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                                 BookOrbitHomeStops& stops) const {
  const BookOrbitHomeModel& model = context.model;
  const Action linkAction = model.hasAccount ? Action::OpenContinueReading : Action::OpenLibrary;
  const auto addRow = [&](const Rect& rect, const int radius, const int outset, const int i) {
    const BookOrbitHomeModel::Row& row = model.rows[static_cast<size_t>(i)];
    if (row.local != nullptr) {
      stops.add(rect, radius, outset, Action::OpenBook, i + 1);
    } else {
      stops.add(rect, radius, outset, Action::OpenCatalogBook, row.remoteArg);
    }
  };
  if (at.focus) {
    if (model.rowCount == 0 || at.rect.height <= 0) return;
    // Each row: its button (resume, or the server's book), then its detail; "View all" last.
    for (int i = 0; i < std::min(model.rowCount, BookOrbitHomeLayout::focusShelfCount(at.focusList)); i++) {
      const Rect item = BookOrbitHomeLayout::focusShelfItemRect(at.rect, i, at.focusList);
      if (item.y + item.height > at.rect.y + at.rect.height) break;
      const OrbitInkUi::BookRowRects rects = focusItemRects(context.renderer, item);
      const BookOrbitHomeModel::Row& row = model.rows[static_cast<size_t>(i)];
      if (row.local != nullptr) {
        stops.add(rects.action, OrbitInkTokens::kButtonRadius, 0, Action::ResumeBook, i + 1);
        stops.add(rects.detail, 0, 0, Action::OpenBookDetail, i + 1);
      } else {
        stops.add(rects.action, OrbitInkTokens::kButtonRadius, 0, Action::OpenCatalogBook, row.remoteArg);
        stops.add(rects.detail, 0, 0, Action::OpenCatalogBook, row.remoteArg);
      }
    }
    stops.add(focusLinkRect(context, at.rect), 0, 0, Action::OpenInProgress);
    return;
  }
  if (at.editorial) {
    if (!editorialRoom(at)) return;
    for (int i = 0; i < std::min(model.rowCount, kEditorialRows); i++)
      addRow(editorialRowRect(at.rect, i), 0, kRingOutset, i);
    return;
  }
  // One cell has no room for the link: it opens the next book, or the link without one.
  if (at.size() == Size::S1x1) {
    if (model.rowCount == 0) return stops.add(at.rect, kTileRadius, kRingOutset, linkAction);
    return addRow(at.rect, kTileRadius, kRingOutset, 0);
  }
  // The header's "All (N) >" leads to every book in progress, which the rows cannot hold.
  stops.add(alsoReadingLinkRect(context, at.rect), 6, 0, linkAction);
  for (int i = 0; i < alsoReadingRowCount(model, at.size()); i++) addRow(alsoReadingRowRect(context, at, i), 6, 0, i);
}

// Every size draws the rows' covers, the cell's included.
void AlsoReadingWidget::addCovers(const BookOrbitHomeLayout::Grid& grid, const BookOrbitHomeTile& at,
                                  BookOrbitHomeStore::CoverPlan& covers) const {
  if (at.focus) {
    if (at.rect.height <= 0) return;
    const Rect cover = BookOrbitHomeLayout::focusShelfCoverRect(at.rect, 0, at.focusList);
    return covers.add(BookOrbitHomeStore::CoverPlan::List::Rows, BookOrbitHomeLayout::focusShelfCount(at.focusList),
                      cover.width, cover.height);
  }
  if (at.editorial) {
    if (!editorialRoom(at)) return;
    const Rect cover = editorialCoverRect(at.rect, 0);
    return covers.add(BookOrbitHomeStore::CoverPlan::List::Rows, kEditorialRows, cover.width, cover.height);
  }
  const Rect cover = rowCoverRect(bookRowRect(grid, at.rect, 0));
  covers.add(BookOrbitHomeStore::CoverPlan::List::Rows, alsoReadingRowSlots(at.size()), cover.width, cover.height);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::alsoReading() {
  static constexpr AlsoReadingWidget kWidget;
  return kWidget;
}
