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
#include "components/OrbitInkType.h"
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
  return OrbitInkUi::emptyStateButtonRect(renderer, inCardY(tile, 168), tr(STR_NO_OPEN_BOOK), tr(STR_HOME_CHOOSE_BOOK));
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

// The book-first Home's card: the date, the cover, then beside it "Reading", the title in the
// book-title role over at most two lines, the author under it, the chapter with the percentage,
// the track, and at the foot Resume and the detail button.
int cardY(const Rect& tile, const int reference) {
  return tile.y + OrbitInkTokens::r3(reference) - OrbitInkTokens::r3(BookOrbitHomeLayout::kFocusHeroTop);
}
int cardRight(const GfxRenderer& renderer, const int reference) {
  return renderer.getScreenWidth() - (OrbitInkTokens::r3(552) - OrbitInkTokens::r3(reference));
}
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kFocusProgressWidth = 305;
constexpr int kFocusButtonHeight = 76;
constexpr int kFocusButtonMinWidth = 209;

using BookOrbitHomeLayout::FocusCopy;

FocusCopy focusCopyOf(const GfxRenderer& renderer, const RecentBook& book) {
  return BookOrbitHomeLayout::focusCopy(renderer, bookTitle(book), book.author.c_str());
}

// The text's top: centred in the card, like the cover beside it.
int focusCopyTop(const Rect& tile, const FocusCopy& copy) {
  return tile.y + tile.height / 2 + (copy.longTitle ? 0 : 3) - copy.height() / 2;
}

Rect focusResumeRect(const GfxRenderer& renderer, const Rect& tile, const RecentBook& book) {
  constexpr int kPadding = 24;
  constexpr int kIconGap = 12;
  const FocusCopy copy = focusCopyOf(renderer, book);
  const int width = renderer.getTextWidth(OrbitInkType::action(), tr(STR_HOME_RESUME)) + 2 * kPadding + kIconGap +
                    ORBITINK_SMALL_ICON(arrow_right).w;
  return Rect{tile.x, focusCopyTop(tile, copy) + copy.buttonOffset(),
              std::clamp(width, kFocusButtonMinWidth, copy.width), kFocusButtonHeight};
}

// What opens the book's detail: its cover.
Rect focusDetailRect(const GfxRenderer& renderer, const Rect& tile, const RecentBook& book) {
  return BookOrbitHomeLayout::focusCoverRect(tile, focusCopyOf(renderer, book).longTitle);
}

// Interface v10's card: the text at the left of the cover, over a grey glow that has its middle
// behind the picture.
void drawBookFocus(const BookOrbitHomePageContext& context, const Rect& tile, const Rect& cover,
                   const RecentBook& book) {
  using namespace OrbitInkTokens;
  using OrbitInkUi::Align;
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeSource& data = context.model.data;
  const FocusCopy copy = focusCopyOf(renderer, book);
  const int top = focusCopyTop(tile, copy);
  const int x = tile.x;

  const Rect glow{0, tile.y - 10, renderer.getScreenWidth(), tile.height + 10};
  ToneLayer::Fade fade;
  fade.radial = true;
  fade.x0 = static_cast<int16_t>(glow.width * 81 / 100);
  fade.y0 = static_cast<int16_t>(glow.y + glow.height * 53 / 100);
  fade.x1 = 270;
  fade.y1 = 240;
  fade.from = kSurfaceDeep;
  fade.via = kSurfaceLight;
  fade.viaPercent = 67;
  renderer.toneSurface(glow.x, glow.y, glow.width, glow.height, fade);
  constexpr int kShadowOpacity = 59;  // 23 %
  renderer.toneShade(cover.x + 5, cover.y + 6, cover.width, cover.height, kShadowOpacity);
  // drawCover() frames the picture itself, or outlines a missing one.
  context.tiles.drawCover(book, cover, false);

  // A finished or abandoned book says so instead of "Reading".
  const bool finished = data.currentBookStats && data.currentBookStats->isCompleted;
  char kicker[48];
  BookOrbitHomeText::copyUppercase(finished                    ? tr(STR_COMPLETE)
                                   : data.currentBookAbandoned ? tr(STR_BOOK_ABANDONED)
                                                               : tr(STR_HOME_READING),
                                   kicker, sizeof(kicker));
  OrbitInkUi::drawText(renderer, OrbitInkType::kicker(), Rect{x, top, copy.width, 25}, top + 19, kicker);
  OrbitInkUi::drawWrapped(renderer, copy.titleFont, Rect{x, top, copy.width, tile.height}, top + copy.titleOffset(),
                          copy.titleStep(), bookTitle(book), copy.titleLines);
  if (copy.authorLines > 0) {
    const Rect box{x, top + copy.authorOffset() - 25, copy.width, 33 + (copy.authorLines - 1) * FocusCopy::kAuthorStep};
    OrbitInkUi::drawWrapped(renderer, copy.authorFont, box, top + copy.authorOffset(), FocusCopy::kAuthorStep,
                            book.author.c_str(), copy.authorLines);
    OrbitInkUi::toneQuiet(renderer, box);
  }
  const int baseline = top + copy.percentOffset();
  int chapterWidth = kFocusProgressWidth;
  if (!finished && !data.currentBookAbandoned && data.currentBookProgress >= 0.0f) {
    char percent[16];
    formatPercent(data.currentBookProgress, percent, sizeof(percent));
    const int font = uiFont(UiFace::Sans700, 24);
    OrbitInkUi::drawText(renderer, font, Rect{x, baseline - 24, kFocusProgressWidth, 32}, baseline, percent,
                         Align::End);
    OrbitInkUi::drawProgress(renderer, Rect{x, top + copy.trackOffset(), kFocusProgressWidth, 5},
                             static_cast<int>(data.currentBookProgress * 10.0f + 0.5f));
    chapterWidth -= renderer.getTextWidth(font, percent) + 12;
  }
  if (data.chapterTitle != nullptr && !data.chapterTitle->empty()) {
    OrbitInkUi::drawText(renderer, OrbitInkType::status(), Rect{x, baseline - 24, chapterWidth, 32}, baseline,
                         data.chapterTitle->c_str());
  }
  OrbitInkUi::drawButton(renderer, focusResumeRect(renderer, tile, book), tr(STR_HOME_RESUME), true, false,
                         &ORBITINK_SMALL_ICON(arrow_right), true);
}
#else
// Offsets from the card's top; those from the author down follow the title's lines.
constexpr int kFocusDate = 16;
constexpr int kFocusState = 43;
constexpr int kFocusTitle = 74;
constexpr int kFocusAuthor = 102;
constexpr int kFocusChapter = 125;
constexpr int kFocusTrack = 133;
constexpr int kFocusButtons = 142;
constexpr int kFocusButtonHeight = 72;
constexpr int kFocusDetailWidth = 58;
constexpr int kFocusButtonGap = 9;

int focusExtra(const GfxRenderer& renderer, const RecentBook& book) {
  return (BookOrbitHomeLayout::focusTitleLines(renderer, bookTitle(book)) - 1) * BookOrbitHomeLayout::kFocusTitleStep;
}

// What opens the book's detail: the info button.
Rect focusDetailRect(const GfxRenderer& renderer, const Rect& tile, const RecentBook& book) {
  return Rect{tile.x + tile.width - kFocusDetailWidth, tile.y + kFocusButtons + focusExtra(renderer, book),
              kFocusDetailWidth, kFocusButtonHeight};
}

Rect focusResumeRect(const GfxRenderer& renderer, const Rect& tile, const RecentBook& book) {
  const Rect detail = focusDetailRect(renderer, tile, book);
  const int x = BookOrbitHomeLayout::kFocusTextLeft;
  return Rect{x, detail.y, detail.x - kFocusButtonGap - x, detail.height};
}

void drawBookFocus(const BookOrbitHomePageContext& context, const Rect& tile, const Rect& cover,
                   const RecentBook& book) {
  using OrbitInkUi::Align;
  const GfxRenderer& renderer = context.renderer;
  const BookOrbitHomeSource& data = context.model.data;
  const auto line = [&](const int baseline, const int x, const int width, const char* text,
                        const EpdFontFamily::Style style = EpdFontFamily::REGULAR, const Align align = Align::Start) {
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{x, baseline - 17, width, 24}, baseline, text, align, style);
  };
  if (context.model.hasToday) {
    char date[64];
    BookOrbitHomeText::formatLongDate(context.model.today.date, date, sizeof(date));
    line(tile.y + kFocusDate, tile.x, tile.width, date);
  }
  // drawCover() frames the picture itself, or outlines a missing one.
  context.tiles.drawCover(book, cover, false);
  const int x = BookOrbitHomeLayout::kFocusTextLeft;
  const int width = tile.x + tile.width - x;
  // A finished or abandoned book says so instead of "Reading".
  const bool finished = data.currentBookStats && data.currentBookStats->isCompleted;
  const char* state = finished                    ? tr(STR_COMPLETE)
                      : data.currentBookAbandoned ? tr(STR_BOOK_ABANDONED)
                                                  : tr(STR_HOME_READING);
  line(tile.y + kFocusState, x, width, state, EpdFontFamily::BOLD);
  // The serif roles are Latin only: a title they cannot set falls back to UI_12.
  const char* title = bookTitle(book);
  const int titleFont = display_charset::fits(title) ? TITLE_FONT_ID : UI_12_FONT_ID;
  OrbitInkUi::drawWrapped(renderer, titleFont, Rect{x, tile.y + kFocusTitle - 24, width, 64}, tile.y + kFocusTitle,
                          BookOrbitHomeLayout::kFocusTitleStep, title, 2, Align::Start, EpdFontFamily::BOLD);
  const int top = tile.y + focusExtra(renderer, book);
  if (!book.author.empty()) line(top + kFocusAuthor, x, width, book.author.c_str());
  int chapterWidth = width;
  if (!finished && !data.currentBookAbandoned && data.currentBookProgress >= 0.0f) {
    char percent[16];
    formatPercent(data.currentBookProgress, percent, sizeof(percent));
    line(top + kFocusChapter, x, width, percent, EpdFontFamily::BOLD, Align::End);
    OrbitInkUi::drawProgress(renderer, Rect{x, top + kFocusTrack, width, 6},
                             static_cast<int>(data.currentBookProgress * 10.0f + 0.5f));
    chapterWidth -= renderer.getTextWidth(SMALL_FONT_ID, percent, EpdFontFamily::BOLD) + 12;
  }
  if (data.chapterTitle != nullptr && !data.chapterTitle->empty())
    line(top + kFocusChapter, x, chapterWidth, data.chapterTitle->c_str());
  OrbitInkUi::drawButton(renderer, focusResumeRect(renderer, tile, book), tr(STR_HOME_RESUME), true, false,
                         &ORBITINK_SMALL_ICON(arrow_right), true);
  OrbitInkUi::drawButton(renderer, focusDetailRect(renderer, tile, book), nullptr, false, false,
                         &ORBITINK_SMALL_ICON(info));
}
#endif

// Without a book: the empty state, from the top of the page.
int focusEmptyTop(const Rect& tile) {
#if ORBITINK_UI_DENSITY_HIGH
  return tile.y + 48;
#else
  return cardY(tile, 139);
#endif
}

// The card holds no book: two ways to bring one. Without an account, the catalog's first screen
// sets it up.
const char* emptyCardText(const BookOrbitHomeModel& model) {
  return model.hasAccount ? tr(STR_HOME_FIRST_BOOK_HINT) : tr(STR_HOME_FIRST_BOOK_CONNECT_HINT);
}

Rect coverRect(const BookOrbitHomeTile& at) {
  if (at.focus) return BookOrbitHomeLayout::focusCoverRect(at.rect, at.focusLong);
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
    if (context.model.cardEmpty) {
      OrbitInkUi::drawEmptyState(
          context.renderer, focusEmptyTop(tile), ORBITINK_LARGE_ICON(book), tr(STR_HOME_NO_BOOK_ON_CARD),
          emptyCardText(context.model),
          context.model.hasAccount ? tr(STR_LIBRARY_BROWSE_CATALOG) : tr(STR_HOME_CONNECT_BOOKORBIT),
          tr(STR_FILE_TRANSFER));
      return;
    }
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
    if (context.model.cardEmpty) {
      const Rect button = OrbitInkUi::emptyStateButtonRect(context.renderer, focusEmptyTop(at.rect),
                                                           tr(STR_HOME_NO_BOOK_ON_CARD), emptyCardText(context.model));
      stops.add(button, OrbitInkTokens::kButtonRadius, kRingOutset, Action::OpenCatalog);
      return stops.add(OrbitInkUi::emptyStateSecondaryRect(button), OrbitInkTokens::kButtonRadius, kRingOutset,
                       Action::OpenFileTransfer);
    }
    if (!context.model.hasCurrentBook()) {
      return stops.add(OrbitInkUi::emptyStateButtonRect(context.renderer, focusEmptyTop(at.rect), tr(STR_NO_OPEN_BOOK),
                                                        tr(STR_HOME_CHOOSE_BOOK)),
                       OrbitInkTokens::kButtonRadius, kRingOutset, Action::OpenLibrary);
    }
    // Resume first, so Confirm on a fresh Home still resumes the book; then its detail.
    const RecentBook& book = context.model.data.books->front();
    stops.add(focusResumeRect(context.renderer, at.rect, book), OrbitInkTokens::kButtonRadius, 0, Action::ResumeBook,
              0);
    return stops.add(focusDetailRect(context.renderer, at.rect, book), OrbitInkTokens::kButtonRadius, 0,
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
