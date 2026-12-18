// The book being read: its cover and progress, with its title, author and time left as
// the tile grows.
#include <DisplayCharset.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "AppCapabilities.h"
#include "activities/reader/BookReadingStats.h"
#include "components/OrbitInkFormat.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UiAppHelpers.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::heroCoverRect;
using BookOrbitHomeLayout::kBookPad;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::squareHeroCoverRect;
using BookOrbitHomeText::bookTitle;
using BookOrbitHomeText::formatPercent;

constexpr int kBookRadius = ORBITINK_UI_PX(12);

// Text centred in a tile, on one line when it fits, wrapped smaller when it does not.
void drawCenteredText(GfxRenderer& renderer, const Rect& tile, const char* text, const bool black) {
  constexpr auto kBold = EpdFontFamily::BOLD;
  const int width = renderer.getTextWidth(UI_12_FONT_ID, text, kBold);
  if (width <= tile.width - 2 * kPad) {
    renderer.drawText(UI_12_FONT_ID, tile.x + (tile.width - width) / 2, tile.y + tile.height / 2 - 15, text, black,
                      kBold);
    return;
  }
  const auto lines = renderer.wrappedText(UI_10_FONT_ID, text, tile.width - 2 * kPad, 3, kBold);
  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  int y = tile.y + (tile.height - static_cast<int>(lines.size()) * lineHeight) / 2;
  for (const auto& line : lines) {
    const int lineWidth = renderer.getTextWidth(UI_10_FONT_ID, line.c_str(), kBold);
    renderer.drawText(UI_10_FONT_ID, tile.x + (tile.width - lineWidth) / 2, y, line.c_str(), black, kBold);
    y += lineHeight;
  }
}

// The current book's time left, from the forecast or else the book's own stats. False
// when neither knows.
bool formatTimeLeft(const BookOrbitHomeModel& model, char* out, const size_t outSize, const bool r3 = false) {
  const BookOrbitHomeReadingData& reading = model.reading;
  const BookReadingStats* stats = model.data.currentBookStats;
  if (!reading.hasForecast && (stats == nullptr || stats->estimatedTimeLeftSeconds == 0)) return false;
  char duration[16];
  const uint32_t seconds = reading.hasForecast ? reading.estimatedSecondsLeft : stats->estimatedTimeLeftSeconds;
  if (r3) {
    OrbitInkUi::formatDuration(std::max<uint32_t>(1, (seconds + 30) / 60), duration, sizeof(duration));
  } else {
    OrbitInkFormat::durationSeconds(seconds, duration, sizeof(duration));
  }
  snprintf(out, outSize, tr(STR_HOME_LEFT_FORMAT), duration);
  return true;
}

// A bar across width with the percentage at its end.
void drawBookProgress(const BookOrbitHomePageContext& context, const int x, const int barY, const int width,
                      const float progress) {
  char percent[8];
  formatPercent(progress, percent, sizeof(percent));
  const int percentWidth = context.renderer.getTextWidth(UI_10_FONT_ID, percent, EpdFontFamily::BOLD);
  context.tiles.drawProgressBar(x, barY, width - percentWidth - 12, 8, progress / 100.0f);
  context.renderer.drawText(UI_10_FONT_ID, x + width - percentWidth, barY - 8, percent, true, EpdFontFamily::BOLD);
}

// Today's tile, as the design system's compact Home sets it: the cover, then what is
// being read, the title over two lines, the author and chapter; at the foot the progress
// bar across the text, the percentage under its start and the time left under its end.
void drawBookFull(const BookOrbitHomePageContext& context, const Rect& tile, const Rect& slot, const RecentBook& book) {
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeSource& data = context.model.data;
  tiles.drawCover(book, slot, false);

  const int x = slot.x + slot.width + ORBITINK_UI_PX(16);
  const int width = tile.x + tile.width - kPad - x;
  int y = slot.y - ORBITINK_UI_PX(2);
  renderer.drawText(SMALL_FONT_ID, x, y, tr(STR_HOME_READING));
  y += ORBITINK_UI_PX(21);
  for (const auto& line : renderer.wrappedText(UI_12_FONT_ID, bookTitle(book), width, 2, EpdFontFamily::BOLD)) {
    renderer.drawText(UI_12_FONT_ID, x, y, line.c_str(), true, EpdFontFamily::BOLD);
    y += ORBITINK_UI_PX(28);
  }
  y += 1;
  if (!book.author.empty()) {
    tiles.drawFitted(UI_10_FONT_ID, x, y, book.author.c_str(), width);
    y += ORBITINK_UI_PX(25);
  }
  if (data.chapterTitle != nullptr && !data.chapterTitle->empty()) {
    tiles.drawFitted(SMALL_FONT_ID, x, y, data.chapterTitle->c_str(), width);
  }

  const int footY = slot.y + slot.height - renderer.getLineHeight(UI_10_FONT_ID);
  const int barY = footY - ORBITINK_UI_PX(14);
  if (data.currentBookProgress >= 0.0f) {
    tiles.drawProgressBar(x, barY, width, ORBITINK_UI_PX(8), data.currentBookProgress / 100.0f);
    char percent[8];
    formatPercent(data.currentBookProgress, percent, sizeof(percent));
    renderer.drawText(UI_10_FONT_ID, x, footY, percent, true, EpdFontFamily::BOLD);
  }
  char left[32];
  if (formatTimeLeft(context.model, left, sizeof(left))) {
    const int leftWidth = renderer.getTextWidth(SMALL_FONT_ID, left);
    if (leftWidth <= width - ORBITINK_UI_PX(60)) {
      renderer.drawText(SMALL_FONT_ID, x + width - leftWidth, footY + ORBITINK_UI_PX(3), left);
    }
  }
}

// The cover over the title and author, beside the percentage, its bar and the time left.
void drawBookSquare(const BookOrbitHomePageContext& context, const Rect& tile, const Rect& slot,
                    const RecentBook& book) {
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeSource& data = context.model.data;
  tiles.drawCover(book, slot, false);

  const int x = slot.x + slot.width + ORBITINK_UI_PX(12);
  const int width = tile.x + tile.width - kBookPad - x;
  renderer.drawText(SMALL_FONT_ID, x, slot.y, tr(STR_HOME_READING));
  if (data.currentBookProgress >= 0.0f) {
    char percent[8];
    formatPercent(data.currentBookProgress, percent, sizeof(percent));
    renderer.drawText(UI_12_FONT_ID, x, slot.y + ORBITINK_UI_PX(22), percent, true, EpdFontFamily::BOLD);
    tiles.drawProgressBar(x, slot.y + ORBITINK_UI_PX(58), width, 8, data.currentBookProgress / 100.0f);
  }
  char left[32];
  if (formatTimeLeft(context.model, left, sizeof(left))) {
    tiles.drawFitted(SMALL_FONT_ID, x, slot.y + ORBITINK_UI_PX(72), left, width);
  }

  const int textWidth = tile.width - 2 * kBookPad;
  const int y = slot.y + slot.height + ORBITINK_UI_PX(4);
  tiles.drawFitted(UI_10_FONT_ID, tile.x + kBookPad, y, bookTitle(book), textWidth, true);
  if (!book.author.empty()) {
    tiles.drawFitted(SMALL_FONT_ID, tile.x + kBookPad, y + 26, book.author.c_str(), textWidth);
  }
}

// One row of the grid: the cover beside the title, the author, the chapter and time left
// when the tile is wide, and the progress along the bottom.
void drawBookBand(const BookOrbitHomePageContext& context, const Rect& tile, const Rect& slot, const RecentBook& book,
                  const bool wide) {
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeSource& data = context.model.data;
  tiles.drawCover(book, slot, false);

  const int x = slot.x + slot.width + ORBITINK_UI_PX(12);
  const int width = tile.x + tile.width - kBookPad - x;
  int y = tile.y + ORBITINK_UI_PX(9);
  const auto title = renderer.wrappedText(UI_10_FONT_ID, bookTitle(book), width, wide ? 1 : 2, EpdFontFamily::BOLD);
  for (const auto& line : title) {
    renderer.drawText(UI_10_FONT_ID, x, y, line.c_str(), true, EpdFontFamily::BOLD);
    y += 25;
  }
  if (!book.author.empty() && title.size() < 2) {
    tiles.drawFitted(SMALL_FONT_ID, x, y, book.author.c_str(), width);
    y += 21;
  }
  if (wide) {
    char left[32];
    int chapterWidth = width;
    if (formatTimeLeft(context.model, left, sizeof(left))) {
      const int leftWidth = renderer.getTextWidth(SMALL_FONT_ID, left);
      renderer.drawText(SMALL_FONT_ID, x + width - leftWidth, y, left);
      chapterWidth -= leftWidth + 12;
    }
    if (data.chapterTitle != nullptr && !data.chapterTitle->empty()) {
      tiles.drawFitted(SMALL_FONT_ID, x, y, data.chapterTitle->c_str(), chapterWidth);
    }
  }
  if (data.currentBookProgress >= 0.0f) {
    drawBookProgress(context, x, tile.y + tile.height - kBookPad - 8, width, data.currentBookProgress);
  }
}

// The cover, and the progress as a bar running up beside it.
void drawBookCell(const BookOrbitHomePageContext& context, const Rect& tile, const Rect& slot, const RecentBook& book) {
  GfxRenderer& renderer = context.renderer;
  context.tiles.drawCover(book, slot, false);
  const float progress = context.model.data.currentBookProgress;
  if (progress < 0.0f) return;
  constexpr int kBarWidth = ORBITINK_UI_PX(8);
  const int x = (slot.x + slot.width + tile.x + tile.width - kBarWidth) / 2;
  renderer.drawRoundedRect(x, slot.y, kBarWidth, slot.height, 1, kBarWidth / 2, true);
  const int fill = std::max(kBarWidth, static_cast<int>(static_cast<float>(slot.height - ORBITINK_UI_PX(2)) *
                                                            std::clamp(progress / 100.0f, 0.0f, 1.0f) +
                                                        0.5f));
  if (progress <= 0.0f) return;
  renderer.fillRoundedRect(x + 1, slot.y + slot.height - 1 - fill, kBarWidth - 2, fill, (kBarWidth - 2) / 2,
                           Color::Black);
}

// The cover beside the text, as tall as the tile allows; a two-by-two tile keeps two
// lines under it.
// R3 geometry inside the resume card: a reference rectangle given in 01-home's absolute
// coordinates (the card at 24, 142), rounded by edges and moved to where the tile is.
Rect inCard(const Rect& tile, const int x, const int y, const int width, const int height) {
  using OrbitInkTokens::r3;
  const int left = tile.x + r3(x) - r3(24);
  const int top = tile.y + r3(y) - r3(142);
  return Rect{left, top, r3(x + width) - r3(x), r3(y + height) - r3(y)};
}
int inCardY(const Rect& tile, const int y) { return tile.y + OrbitInkTokens::r3(y) - OrbitInkTokens::r3(142); }

// R3 01-home-empty: an illustration, "No book open", one sentence and one action, open the
// library (the widget's stop is that button).
Rect noBookActionRect(const GfxRenderer& renderer, const Rect& tile) {
  const Rect r = inCard(tile, 76, 358, 400, 76);
  return Rect{r.x, r.y, renderer.getScreenWidth() - 2 * r.x, r.height};
}

void drawNoBookEditorial(const BookOrbitHomePageContext& context, const Rect& tile) {
  OrbitInkUi::drawEmptyState(context.renderer, inCardY(tile, 168), ORBITINK_LARGE_ICON(book), tr(STR_NO_OPEN_BOOK),
                             tr(STR_HOME_CHOOSE_BOOK), tr(STR_HOME_OPEN_LIBRARY));
}

// R3 01-home's resume card: the whole dark card is one action. The cover at the left, then
// the kicker, the title over two lines, the author, the progress with its percentage, the
// Resume pill (a label, not a second button) and the time left.
void drawBookEditorial(const BookOrbitHomePageContext& context, const Rect& tile, const Rect& cover,
                       const RecentBook& book) {
  using OrbitInkUi::Align;
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeSource& data = context.model.data;
  renderer.fillRoundedRect(tile.x, tile.y, tile.width, tile.height, 10, Color::Black);
  context.tiles.drawCover(book, cover, false);
  const Rect text = inCard(tile, 184, 154, 330, 25);
  const int width = tile.x + tile.width - OrbitInkTokens::r3(14) - text.x;
  char kicker[32];
  BookOrbitHomeText::copyUppercase(tr(STR_HOME_READING), kicker, sizeof(kicker));
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{text.x, text.y, width, text.height}, inCardY(tile, 172), kicker,
                       Align::Start, EpdFontFamily::BOLD, false);
  const Rect titleBox = inCard(tile, 184, 181, 330, 67);
  const int titleLines = OrbitInkUi::drawWrapped(
      renderer, TITLE_FONT_ID, Rect{titleBox.x, titleBox.y, width, titleBox.height}, inCardY(tile, 206),
      inCardY(tile, 240) - inCardY(tile, 206), bookTitle(book), 2, Align::Start, EpdFontFamily::BOLD, false);
  // A one-line title lifts the author; the progress keeps its place.
  if (!book.author.empty()) {
    const int baseline = titleLines > 1 ? inCardY(tile, 270) : inCardY(tile, 240);
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{text.x, baseline - OrbitInkTokens::r3(21), width, 1}, baseline,
                         book.author.c_str(), Align::Start, EpdFontFamily::REGULAR, false);
  }
  if (data.currentBookProgress >= 0.0f) {
    const Rect track = inCard(tile, 184, 285, 266, 7);
    // The percentage keeps its width at the card's right edge, so a narrower card (a wide
    // screen calibration) shortens the track rather than the figure (0.1.0-beta.3 A4
    // report: "···" at 32 px).
    Rect percentBox = inCard(tile, 454, 273, 60, 32);
    percentBox.x = tile.x + tile.width - (OrbitInkTokens::r3(528) - OrbitInkTokens::r3(454));
    OrbitInkUi::drawProgress(renderer,
                             Rect{track.x, track.y, percentBox.x - OrbitInkTokens::r3(4) - track.x, track.height},
                             static_cast<int>(data.currentBookProgress * 10.0f + 0.5f), true);
    char percent[8];
    formatPercent(data.currentBookProgress, percent, sizeof(percent));
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID,
                         Rect{percentBox.x, percentBox.y, tile.x + tile.width - OrbitInkTokens::r3(14) - percentBox.x,
                              percentBox.height},
                         inCardY(tile, 295), percent, Align::End, EpdFontFamily::BOLD, false);
  }
  const Rect pill = inCard(tile, 184, 310, 166, 36);
  renderer.fillRoundedRect(pill.x, pill.y, pill.width, pill.height, pill.height / 2, Color::White);
  const freeink::Icon& play = ORBITINK_SMALL_ICON(play);
  drawLucideIcon(renderer, play, inCard(tile, 195, 318, 20, 20).x, inCard(tile, 195, 318, 20, 20).y);
  const Rect caption = inCard(tile, 221, 310, 121, 36);
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, caption, inCardY(tile, 333), tr(STR_HOME_RESUME), Align::Start,
                       EpdFontFamily::BOLD);
  char left[32];
  if (formatTimeLeft(context.model, left, sizeof(left), true)) {
    const Rect box = inCard(tile, 358, 307, 156, 42);
    const int boxLeft = pill.x + pill.width + OrbitInkTokens::r3(8);
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID,
                         Rect{boxLeft, box.y, tile.x + tile.width - OrbitInkTokens::r3(14) - boxLeft, box.height},
                         inCardY(tile, 333), left, Align::End, EpdFontFamily::REGULAR, false);
  }
}

// A title over one or two centred lines, broken where the two lines come closest in width
// ("Kerning & Ligature / Edge Cases" rather than a lone last word); longer titles wrap as
// usual and the second line is ellipsized. Returns how many lines it drew.
int drawBalancedTitle(const GfxRenderer& renderer, const int font, const Rect& tile, const int firstBaseline,
                      const int step, const char* title) {
  using OrbitInkUi::Align;
  constexpr auto kBold = EpdFontFamily::BOLD;
  const Rect box{tile.x, firstBaseline - step, tile.width, 2 * step};
  if (renderer.getTextWidth(font, title, kBold) <= tile.width) {
    OrbitInkUi::drawText(renderer, font, box, firstBaseline, title, Align::Center, kBold);
    return 1;
  }
  char first[128];
  const size_t length = strlen(title);
  int best = -1;
  int bestWidth = tile.width + 1;
  for (size_t at = 1; at < length && at < sizeof(first); at++) {
    if (title[at] != ' ') continue;
    memcpy(first, title, at);
    first[at] = '\0';
    const char* rest = title + at + 1;
    const int widest = std::max(renderer.getTextWidth(font, first, kBold), renderer.getTextWidth(font, rest, kBold));
    if (widest < bestWidth) {
      bestWidth = widest;
      best = static_cast<int>(at);
    }
  }
  if (best < 0 || bestWidth > tile.width) {
    return OrbitInkUi::drawWrapped(renderer, font, box, firstBaseline, step, title, 2, Align::Center, kBold);
  }
  memcpy(first, title, static_cast<size_t>(best));
  first[best] = '\0';
  OrbitInkUi::drawText(renderer, font, box, firstBaseline, first, Align::Center, kBold);
  OrbitInkUi::drawText(renderer, font, box, firstBaseline + step, title + best + 1, Align::Center, kBold);
  return 2;
}

// The book-first Home (Layout::Focus): the cover large and centred on a soft shadow, the
// author in spaced capitals, the title over at most two lines in the Home's serif (the title
// font when it has a character the serif lacks or needs a third line), a slim progress
// track, the percentage and "Continue reading" with its arrow. Reference px from the text
// block's top: author baseline +16, title baselines every 39 from +56, the track 24 under
// the last one, the percentage 25 under the track and the link 34 under that.
void drawBookFocus(const BookOrbitHomePageContext& context, const Rect& tile, const Rect& cover,
                   const RecentBook& book) {
  using OrbitInkTokens::r3;
  using OrbitInkUi::Align;
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeSource& data = context.model.data;
  const char* title = bookTitle(book);
  int font = SERIF_FONT_ID;
  int step = r3(BookOrbitHomeLayout::kFocusTitleStep);
  if (!display_charset::fits(title) ||
      renderer.wrappedText(SERIF_FONT_ID, title, tile.width, 3, EpdFontFamily::BOLD).size() > 2) {
    font = TITLE_FONT_ID;
    step = r3(32);
  }
  // The slot keeps room for two title lines: a one-line title moves the whole block (cover
  // included, same size) down by half the line it does not use, so no gap opens under
  // "Continue reading" (A4 physical review).
  const size_t titleLines = std::max<size_t>(
      1, std::min<size_t>(2, renderer.wrappedText(font, title, tile.width, 2, EpdFontFamily::BOLD).size()));
  const int shift = titleLines < 2 ? step / 2 : 0;
  const Rect shifted{cover.x, cover.y + shift, cover.width, cover.height};
  const int shadow = r3(4);
  renderer.fillRectDither(shifted.x + shadow, shifted.y + shadow, shifted.width, shifted.height, Color::LightGray);
  context.tiles.drawCover(book, shifted, false);
  const int top = shifted.y + shifted.height + r3(BookOrbitHomeLayout::kFocusCoverGap);
  if (!book.author.empty()) {
    OrbitInkUi::drawCaps(renderer, SMALL_FONT_ID, Rect{tile.x, top, tile.width, r3(22)}, top + r3(16),
                         book.author.c_str(), r3(2), Align::Center);
  }
  const int firstBaseline = top + r3(14) + r3(38);
  const int lines = drawBalancedTitle(renderer, font, tile, firstBaseline, step, title);
  int y = firstBaseline + (std::max(1, lines) - 1) * step + r3(24);
  if (data.currentBookProgress >= 0.0f) {
    // The track and its percentage on one line, the pair centred.
    char percent[16];
    formatPercent(data.currentBookProgress, percent, sizeof(percent));
    const int percentWidth = renderer.getTextWidth(UI_10_FONT_ID, percent, EpdFontFamily::BOLD);
    const int gap = r3(12);
    const int trackWidth = std::min(tile.width - percentWidth - gap, r3(300));
    const int left = tile.x + (tile.width - trackWidth - gap - percentWidth) / 2;
    OrbitInkUi::drawProgress(renderer, Rect{left, y, trackWidth, r3(6)},
                             static_cast<int>(data.currentBookProgress * 10.0f + 0.5f));
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{left + trackWidth + gap, y - r3(14), percentWidth, r3(26)},
                         y + r3(8), percent, Align::Start, EpdFontFamily::BOLD);
    y += r3(6);
  }
  y += r3(34);
  OrbitInkUi::drawArrowLink(renderer, UI_12_FONT_ID, Rect{tile.x, y - r3(26), tile.width, r3(34)}, y,
                            tr(STR_HOME_CONTINUE_READING), Align::Center);
}

// Without a book: the R3 empty state, centred in the page.
int focusEmptyTop(const Rect& tile) {
  using OrbitInkTokens::r3;
  return tile.y + std::max(0, (tile.height - (r3(434) - r3(168))) / 2);
}

Rect focusEmptyActionRect(const GfxRenderer& renderer, const Rect& tile) {
  using OrbitInkTokens::r3;
  const int top = focusEmptyTop(tile) + r3(358) - r3(168);
  return Rect{r3(76), top, renderer.getScreenWidth() - 2 * r3(76), OrbitInkTokens::kAction};
}

Rect coverRect(const BookOrbitHomeTile& at) {
  if (at.focus) return BookOrbitHomeLayout::focusCoverRect(at.rect);
  // R3 active-cover-illustration: 120 x 182 at (44, 161), the cover fitted inside.
  if (at.editorial && at.size() == Size::S4x2) return inCard(at.rect, 44, 161, 120, 182);
  return at.size() == Size::S2x2 ? squareHeroCoverRect(at.rect) : heroCoverRect(at.rect);
}

class CurrentBookWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
  void addCovers(const BookOrbitHomeLayout::Grid& grid, const BookOrbitHomeTile& at,
                 BookOrbitHomeStore::CoverPlan& covers) const override;
};

void CurrentBookWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  if (!at.editorial) context.tiles.drawTileFrame(tile);
  if (at.focus) {
    if (!context.model.hasCurrentBook()) {
      OrbitInkUi::drawEmptyState(context.renderer, focusEmptyTop(tile), ORBITINK_LARGE_ICON(book), tr(STR_NO_OPEN_BOOK),
                                 tr(STR_HOME_CHOOSE_BOOK), tr(STR_HOME_OPEN_LIBRARY));
      return;
    }
    return drawBookFocus(context, tile, coverRect(at), context.model.data.books->front());
  }
  if (!context.model.hasCurrentBook()) {
    if (at.editorial) return drawNoBookEditorial(context, tile);
    return drawCenteredText(context.renderer, tile, tr(STR_NO_OPEN_BOOK), true);
  }
  const RecentBook& book = context.model.data.books->front();
  const Rect cover = coverRect(at);
  switch (at.size()) {
    case Size::S1x1:
      return drawBookCell(context, tile, cover, book);
    case Size::S2x1:
      return drawBookBand(context, tile, cover, book, false);
    case Size::S4x1:
      return drawBookBand(context, tile, cover, book, true);
    case Size::S2x2:
      return drawBookSquare(context, tile, cover, book);
    case Size::S4x2:
      if (at.editorial) return drawBookEditorial(context, tile, cover, book);
      return drawBookFull(context, tile, cover, book);
  }
}

void CurrentBookWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                                 BookOrbitHomeStops& stops) const {
  // The current book is what Confirm reopens straight away on the page that shows it first.
  if (at.focus) {
    if (!context.model.hasCurrentBook()) {
      return stops.add(focusEmptyActionRect(context.renderer, at.rect), OrbitInkTokens::kButtonRadius, kRingOutset,
                       Action::OpenLibrary);
    }
    // The whole hero resumes the book; the ring goes round the cover.
    return stops.add(at.rect, 0, kRingOutset, Action::OpenBook);
  }
  if (at.editorial) {
    if (context.model.hasCurrentBook()) return stops.add(at.rect, 10, kRingOutset, Action::OpenBook);
    return stops.add(noBookActionRect(context.renderer, at.rect), OrbitInkTokens::kButtonRadius, kRingOutset,
                     Action::OpenLibrary);
  }
  stops.add(at.rect, kBookRadius, kRingOutset, context.model.hasCurrentBook() ? Action::OpenBook : Action::OpenLibrary);
}

void CurrentBookWidget::addCovers(const BookOrbitHomeLayout::Grid&, const BookOrbitHomeTile& at,
                                  BookOrbitHomeStore::CoverPlan& covers) const {
  const Rect cover = coverRect(at);
  covers.add(BookOrbitHomeStore::CoverPlan::List::CurrentBook, 1, cover.width, cover.height);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::currentBook() {
  static constexpr CurrentBookWidget kWidget;
  return kWidget;
}
