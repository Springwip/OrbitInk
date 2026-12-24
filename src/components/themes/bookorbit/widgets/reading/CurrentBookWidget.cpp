// The book being read: its cover and progress, with its title, author and time left as
// the tile grows.
#include <DisplayCharset.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "AppCapabilities.h"
#include "components/OrbitInkFormat.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UiAppHelpers.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"
#include "reading/BookReadingStats.h"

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
  return OrbitInkUi::emptyStateButtonRect(renderer, inCardY(tile, 168));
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

// The book-first Home's card, in reference px from the date line at 113: the date, the
// 139 x 208 cover at (24, 146), then beside it (x 176) "Reading", the title in the book-title
// role over at most two lines, the author under it, the chapter with the percentage, the
// track, and at the foot Resume and the detail button.
int cardY(const Rect& tile, const int reference) {
  return tile.y + OrbitInkTokens::r3(reference) - OrbitInkTokens::r3(BookOrbitHomeLayout::kFocusHeroTop);
}
int cardRight(const GfxRenderer& renderer, const int reference) {
  return renderer.getScreenWidth() - (OrbitInkTokens::r3(552) - OrbitInkTokens::r3(reference));
}
#if ORBITINK_UI_DENSITY_HIGH
// The Metalio: the text at the left of a large cover, the title in the heading role.
constexpr int kFocusTextLeft = OrbitInkTokens::kMargin;
constexpr int kFocusTextWidth = 385;
constexpr int kFocusProgressWidth = 305;
constexpr int kFocusStateTop = 154;
constexpr int kFocusTitleTop = 185;
constexpr int kFocusTitleBaseline = 220;
constexpr int kFocusTitleStep = 46;
constexpr int kFocusTitleFont = SERIF_FONT_ID;
constexpr int kFocusAuthorTop = 286;  // under two title lines
constexpr int kFocusProgressTop = 328;
constexpr int kFocusTrackOffset = 28;
constexpr int kFocusButtonTop = 372;
constexpr int kFocusButtonHeight = 61;
#else
constexpr int kFocusTextLeft = 176;
constexpr int kFocusTextRight = 528;
constexpr int kFocusTrackOffset = 24;
constexpr int kFocusStateTop = 142;
constexpr int kFocusTitleTop = 164;
constexpr int kFocusTitleBaseline = 188;
constexpr int kFocusTitleStep = 32;
constexpr int kFocusTitleFont = TITLE_FONT_ID;
constexpr int kFocusAuthorTop = 226;  // under two title lines
constexpr int kFocusProgressTop = 248;
constexpr int kFocusButtonTop = 286;
constexpr int kFocusButtonHeight = 68;
#endif

Rect focusResumeRect(const GfxRenderer& renderer, const Rect& tile) {
  using OrbitInkTokens::r3;
  using OrbitInkTokens::r3Span;
#if ORBITINK_UI_DENSITY_HIGH
  return Rect{kFocusTextLeft, cardY(tile, kFocusButtonTop), 232, r3Span(kFocusButtonTop, kFocusButtonHeight)};
#else
  return Rect{kFocusTextLeft, cardY(tile, kFocusButtonTop), cardRight(renderer, kFocusTextRight - 72) - kFocusTextLeft,
              r3Span(kFocusButtonTop, kFocusButtonHeight)};
#endif
}

// What opens the book's detail: the info button, or the cover on the Metalio.
Rect focusDetailRect(const GfxRenderer& renderer, const Rect& tile) {
#if ORBITINK_UI_DENSITY_HIGH
  return BookOrbitHomeLayout::focusCoverRect(tile);
#else
  using OrbitInkTokens::r3Span;
  const int x = cardRight(renderer, kFocusTextRight - 64);
  return Rect{x, cardY(tile, kFocusButtonTop), cardRight(renderer, kFocusTextRight) - x,
              r3Span(kFocusButtonTop, kFocusButtonHeight)};
#endif
}

void drawBookFocus(const BookOrbitHomePageContext& context, const Rect& tile, const Rect& cover,
                   const RecentBook& book) {
  using OrbitInkTokens::r3;
  using OrbitInkTokens::r3Span;
  using OrbitInkUi::Align;
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeSource& data = context.model.data;
#if !ORBITINK_UI_DENSITY_HIGH  // The Metalio sets the date in the heading.
  if (context.model.hasToday) {
    char date[64];
    BookOrbitHomeText::formatLongDate(context.model.today.date, date, sizeof(date));
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{tile.x, tile.y, tile.width, r3Span(113, 24)}, cardY(tile, 130),
                         date);
  }
#endif
  // drawCover() frames the picture itself, or outlines a missing one.
  context.tiles.drawCover(book, cover, false);
  const int x = kFocusTextLeft;
#if ORBITINK_UI_DENSITY_HIGH
  const int width = std::min(kFocusTextWidth, cover.x - r3(12) - x);
  const int progressWidth = std::min(kFocusProgressWidth, width);
#else
  const int width = cardRight(renderer, kFocusTextRight) - x;
  const int progressWidth = width;
#endif
  // A finished or abandoned book says so instead of "Reading".
  const bool finished = data.currentBookStats && data.currentBookStats->isCompleted;
  const char* state = finished                    ? tr(STR_COMPLETE)
                      : data.currentBookAbandoned ? tr(STR_BOOK_ABANDONED)
                                                  : tr(STR_HOME_READING);
#if ORBITINK_UI_DENSITY_HIGH
  char kicker[48];
  BookOrbitHomeText::copyUppercase(state, kicker, sizeof(kicker));
  state = kicker;
#endif
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{x, cardY(tile, kFocusStateTop), width, r3Span(kFocusStateTop, 24)},
                       cardY(tile, kFocusStateTop + 16), state, Align::Start, EpdFontFamily::BOLD);
  // The serif roles are Latin only: a title they cannot set falls back to UI_12.
  const char* title = bookTitle(book);
  const bool serif = display_charset::fits(title);
  int titleFont = serif ? kFocusTitleFont : UI_12_FONT_ID;
  int titleBaseline = kFocusTitleBaseline;
  int titleStep = kFocusTitleStep;
  int titleMax = 2;
#if ORBITINK_UI_DENSITY_HIGH
  // A title the large role would cut takes three lines of the smaller one, in the same box.
  if (serif && renderer.wrappedText(titleFont, title, width, 3, EpdFontFamily::BOLD).size() > 2) {
    titleFont = TITLE_FONT_ID;
    titleBaseline = kFocusTitleTop + 24;
    titleStep = 29;
    titleMax = 3;
  }
#endif
  const int titleLines = OrbitInkUi::drawWrapped(
      renderer, titleFont, Rect{x, cardY(tile, kFocusTitleTop), width, r3(2 * kFocusTitleStep)},
      cardY(tile, titleBaseline), r3(titleStep), title, titleMax, Align::Start, EpdFontFamily::BOLD);
  // A one-line title lifts the author; the rest keeps its place.
  if (!book.author.empty()) {
    int top = titleLines > 1 ? kFocusAuthorTop : kFocusAuthorTop - kFocusTitleStep;
    if (titleMax > 2) top = titleBaseline + (titleLines - 1) * titleStep + 14;
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{x, cardY(tile, top), width, r3Span(top, 24)},
                         cardY(tile, top + 17), book.author.c_str());
  }
  int chapterWidth = progressWidth;
  if (!finished && !data.currentBookAbandoned && data.currentBookProgress >= 0.0f) {
    char percent[16];
    formatPercent(data.currentBookProgress, percent, sizeof(percent));
    const int percentWidth = renderer.getTextWidth(SMALL_FONT_ID, percent, EpdFontFamily::BOLD);
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID,
                         Rect{x, cardY(tile, kFocusProgressTop), progressWidth, r3Span(248, 24)},
                         cardY(tile, kFocusProgressTop + 17), percent, Align::End, EpdFontFamily::BOLD);
    OrbitInkUi::drawProgress(renderer,
                             Rect{x, cardY(tile, kFocusProgressTop + kFocusTrackOffset), progressWidth, r3Span(272, 7)},
                             static_cast<int>(data.currentBookProgress * 10.0f + 0.5f));
    chapterWidth -= percentWidth + r3(12);
  }
  if (data.chapterTitle != nullptr && !data.chapterTitle->empty()) {
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID,
                         Rect{x, cardY(tile, kFocusProgressTop), chapterWidth, r3Span(248, 24)},
                         cardY(tile, kFocusProgressTop + 17), data.chapterTitle->c_str());
  }
  OrbitInkUi::drawButton(renderer, focusResumeRect(renderer, tile), tr(STR_HOME_RESUME), true, false,
                         &ORBITINK_SMALL_ICON(arrow_right), true);
#if !ORBITINK_UI_DENSITY_HIGH
  OrbitInkUi::drawButton(renderer, focusDetailRect(renderer, tile), nullptr, false, false, &ORBITINK_ICON(info));
#endif
}

// Without a book: the empty state, from the top of the page.
int focusEmptyTop(const Rect& tile) { return cardY(tile, 139); }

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
      return stops.add(OrbitInkUi::emptyStateButtonRect(context.renderer, focusEmptyTop(at.rect)),
                       OrbitInkTokens::kButtonRadius, kRingOutset, Action::OpenLibrary);
    }
    // Resume first, so Confirm on a fresh Home still resumes the book; then its detail.
    stops.add(focusResumeRect(context.renderer, at.rect), OrbitInkTokens::kButtonRadius, 0, Action::ResumeBook, 0);
    return stops.add(focusDetailRect(context.renderer, at.rect), OrbitInkTokens::kButtonRadius, 0,
                     Action::OpenBookDetail, 0);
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
