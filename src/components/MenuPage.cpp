#include "MenuPage.h"

#include <GfxRenderer.h>
#include <HalGPIO.h>

#include <algorithm>
#include <vector>

#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

namespace MenuPage {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

namespace {
// Interface v10, `options`: the first row under the header, the row, then the group label
// (its gap, its box closed by a rule). Native pixels of each reader.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kTop = 164;
constexpr int kRowHeight = 78;
constexpr int kDetailRowHeight = 89;
constexpr int kDetailLabelBase = 35;
constexpr int kDetailBase = 71;
constexpr int kGroupGap = 18;
constexpr int kGroupLabel = 50;
constexpr int kConfirmTop = 203;
#else
constexpr int kTop = 113;
constexpr int kRowHeight = 72;
constexpr int kDetailRowHeight = 77;
constexpr int kDetailLabelBase = 31;
constexpr int kDetailBase = 61;
constexpr int kGroupGap = 13;
constexpr int kGroupLabel = 33;
constexpr int kConfirmTop = 118;
#endif
constexpr int kGroupHeight = kGroupGap + kGroupLabel;
constexpr int kLabelX = r3x(63);
constexpr int kMaxNoteLines = 3;
constexpr int kNoteLine = r3(24);
constexpr int kNoteGap = r3(10);
constexpr int kFooterHeight = r3(60);
constexpr int kFooterFoot = r3(16);
constexpr int kMaxDetailLines = 8;
constexpr int kMaxQuestionLines = 4;

int heightOf(const List& list, const int row) { return kRowHeight + (list.startsGroup(row) ? kGroupHeight : 0); }

int baselineIn(const GfxRenderer& renderer, const Rect& box, const int font) {
  return box.y + box.height / 2 + renderer.getFontAscenderSize(font) * 2 / 5;
}

int questionFont(const GfxRenderer& renderer, const char* text) {
  // The title role is Latin only: any other text takes the body font.
  return OrbitInkUi::headingFont(renderer, text, 0) == SERIF_FONT_ID ? TITLE_FONT_ID : UI_12_FONT_ID;
}
}  // namespace

bool applies(const GfxRenderer& renderer) {
  return OrbitInkUi::chromeApplies() && renderer.getOrientation() == GfxRenderer::Orientation::Portrait;
}

int rowHeight() { return kRowHeight; }
int detailRowHeight() { return kDetailRowHeight; }
int contentTop() { return kTop; }
int valueFont() { return ORBITINK_UI_DENSITY_HIGH ? UI_10_FONT_ID : SMALL_FONT_ID; }

List makeList(const GfxRenderer& renderer, const int count, const uint32_t groups, const int noteLines,
              const bool footer) {
  List list;
  list.count = count;
  list.groups = groups;
  list.top = kTop + (noteLines > 0 ? noteLines * kNoteLine + kNoteGap : 0);
  list.bottom = renderer.getScreenHeight() - (footer ? kFooterHeight + 2 * kFooterFoot : r3(4));
  return list;
}

int visibleRows(const List& list, const int first) {
  if (list.count <= 0) return 0;
  int y = list.top;
  int row = std::clamp(first, 0, list.count - 1);
  int shown = 0;
  while (row < list.count) {
    y += heightOf(list, row);
    if (y > list.bottom) break;
    ++row;
    ++shown;
  }
  return std::max(1, shown);
}

Rect rowRect(const GfxRenderer& renderer, const List& list, const int first, const int row) {
  int y = list.top;
  for (int i = first; i < row; ++i) y += heightOf(list, i);
  if (list.startsGroup(row)) y += kGroupHeight;
  return Rect{kMargin, y, renderer.getScreenWidth() - 2 * kMargin, kRowHeight};
}

int clampFirst(const List& list, const int first) {
  int top = std::clamp(first, 0, std::max(0, list.count - 1));
  while (top > 0 && top - 1 + visibleRows(list, top - 1) >= list.count) --top;
  return top;
}

int turnPage(const List& list, const int first, const bool forward) {
  if (forward) {
    const int next = first + visibleRows(list, first);
    return next >= list.count ? first : clampFirst(list, next);
  }
  int previous = first;
  while (previous > 0 && previous - 1 + visibleRows(list, previous - 1) >= first) --previous;
  return previous;
}

int firstShowing(const List& list, const int first, const int row) {
  int top = std::clamp(first, 0, std::max(0, list.count - 1));
  if (row < top) return std::max(0, row);
  while (top < row && row >= top + visibleRows(list, top)) ++top;
  return top;
}

void drawHeader(const GfxRenderer& renderer, const char* title) {
  OrbitInkUi::drawStatusBand(renderer);
  // Alone on its line, a title may run a little into the right margin rather than shrink.
  const int width = renderer.getScreenWidth() - r3(20) - kTitleAfterBackX;
  const int font = OrbitInkUi::headingFont(renderer, title, width);
  if (renderer.getTextWidth(font, title, EpdFontFamily::BOLD) <= width) {
    OrbitInkUi::drawHeader(renderer, title, true);
    return;
  }
  // A title too long for the heading role: two lines of the book-title role in its place.
  OrbitInkUi::drawHeader(renderer, "", true);
  const int small = questionFont(renderer, title);
  const int step = renderer.getLineHeight(small);
  const auto lines = renderer.wrappedText(small, title, width, 2, EpdFontFamily::BOLD);
  const int first = lines.size() > 1 ? r3(75) : kTitleBaseline - r3(2);
  OrbitInkUi::drawWrapped(renderer, small, Rect{kTitleAfterBackX, kTitleTop, width, kTitleHeight}, first,
                          std::min(step, r3(28)), title, 2, Align::Start, EpdFontFamily::BOLD);
}

int noteLineCount(const GfxRenderer& renderer, const std::string& note) {
  if (note.empty()) return 0;
  return static_cast<int>(
      renderer.wrappedText(SMALL_FONT_ID, note.c_str(), renderer.getScreenWidth() - 2 * kMargin, kMaxNoteLines).size());
}

void drawNote(const GfxRenderer& renderer, const std::string& note) {
  if (note.empty()) return;
  const Rect box{kMargin, kTop, renderer.getScreenWidth() - 2 * kMargin, kMaxNoteLines * kNoteLine};
  OrbitInkUi::drawWrapped(renderer, SMALL_FONT_ID, box, kTop + r3(17), kNoteLine, note.c_str(), kMaxNoteLines);
}

void drawGroup(const GfxRenderer& renderer, const Rect& row, const char* label) {
  const Rect box{row.x, row.y - kGroupLabel, row.width, kGroupLabel};
#if ORBITINK_UI_DENSITY_HIGH
  OrbitInkUi::drawCaps(renderer, SMALL_FONT_ID, box, baselineIn(renderer, box, SMALL_FONT_ID) + r3(2), label, 2,
                       Align::Start, EpdFontFamily::BOLD);
#else
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, box, baselineIn(renderer, box, SMALL_FONT_ID), label, Align::Start,
                       EpdFontFamily::BOLD);
#endif
  OrbitInkUi::drawRule(renderer, row.x, row.y - kRule, row.width);
}

void drawRow(const GfxRenderer& renderer, const Rect& rect, const Row& row, const bool focused) {
  const int middle = rect.y + rect.height / 2;
  int textX = rect.x;
  if (row.icon) {
    drawLucideIcon(renderer, *row.icon, rect.x, middle - row.icon->h / 2);
    textX = kLabelX;
  }
  int right = rect.x + rect.width;
  if (row.chevron) {
    const freeink::Icon& chevron = ORBITINK_SMALL_ICON(chevron_right);
    drawLucideIcon(renderer, chevron, right - chevron.w, middle - chevron.h / 2);
    right -= chevron.w + r3(12);
  }
  if (row.value && row.value[0]) {
    // The value keeps up to two fifths of the row; the label gets the rest.
    const int font = valueFont();
    const auto style = row.strongValue ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
    const int width = std::min(rect.width * 2 / 5, renderer.getTextWidth(font, row.value, style));
    OrbitInkUi::drawText(renderer, font, Rect{right - width, rect.y, width, rect.height},
                         baselineIn(renderer, rect, font), row.value, Align::End, style);
    right -= width + r3(12);
  }
  const int width = std::max(1, right - textX);
  // A label too long for the body role takes the smaller one before it is cut.
  const int font =
      renderer.getTextWidth(UI_12_FONT_ID, row.label, EpdFontFamily::BOLD) <= width ? UI_12_FONT_ID : UI_10_FONT_ID;
  const bool hasDetail = row.detail && row.detail[0];
  OrbitInkUi::drawText(renderer, font, Rect{textX, rect.y, width, rect.height},
                       hasDetail ? rect.y + kDetailLabelBase : baselineIn(renderer, rect, font), row.label,
                       Align::Start, EpdFontFamily::BOLD);
  if (hasDetail)
    OrbitInkUi::drawText(renderer, valueFont(), Rect{textX, rect.y, width, rect.height}, rect.y + kDetailBase,
                         row.detail);
  if (!row.enabled) {
    // Unavailable here: struck out, never shaded like a selection.
    const int struck = std::min(width, renderer.getTextWidth(font, row.label, EpdFontFamily::BOLD));
    renderer.fillRect(textX, middle, struck, kRule + 1);
  }
  OrbitInkUi::drawRule(renderer, rect.x, rect.y + rect.height - kRule, rect.width);
  if (focused) OrbitInkUi::drawFocus(renderer, rect);
}

void drawRail(const GfxRenderer& renderer, const List& list, const int first) {
  const int shown = visibleRows(list, first);
  if (shown >= list.count) return;
  const int track = list.bottom - list.top;
  const int thumb = std::max(r3(24), track * shown / list.count);
  const int steps = std::max(1, list.count - shown);
  int insets[4]{};
  renderer.getOrientedViewableTRBL(&insets[0], &insets[1], &insets[2], &insets[3]);
  const int railWidth = r3Span(535, 2);
  const int x = std::min(r3(535), renderer.getScreenWidth() - insets[1] - r3(8) - railWidth);
  renderer.fillRect(x, list.top + (track - thumb) * std::min(first, steps) / steps, railWidth, thumb);
}

Rect footerRect(const GfxRenderer& renderer, const int button) {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  const int half = (width - kGap) / 2;
  const int y = renderer.getScreenHeight() - kFooterFoot - kFooterHeight;
  return button == 0 ? Rect{kMargin, y, half, kFooterHeight}
                     : Rect{kMargin + half + kGap, y, width - half - kGap, kFooterHeight};
}

namespace {
// The A4 names the page after a question short enough for its heading, when a detail follows.
// The 4 Plus keeps its card whole.
bool questionIsTitle(const GfxRenderer& renderer, const Confirmation& content) {
#if ORBITINK_UI_DENSITY_HIGH
  return false;
#else
  if (!content.secondary || !content.detail || !content.detail[0]) return false;
  const int width = renderer.getScreenWidth() - r3(20) - kTitleAfterBackX;
  return renderer.getTextWidth(OrbitInkUi::headingFont(renderer, content.question, width), content.question,
                               EpdFontFamily::BOLD) <= width;
#endif
}
}  // namespace

ConfirmationRects confirmationRects(const GfxRenderer& renderer, const Confirmation& content) {
  ConfirmationRects rects;
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int inset = 25;
#else
  constexpr int inset = 0;
#endif
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  const int inner = width - 2 * inset;
  const int x = kMargin + inset;
  int y = kConfirmTop + inset;
  if (!questionIsTitle(renderer, content)) {
    const int font = questionFont(renderer, content.question);
    const auto question = renderer.wrappedText(font, content.question, inner, kMaxQuestionLines, EpdFontFamily::BOLD);
    rects.question = Rect{x, y, inner, static_cast<int>(question.size()) * renderer.getLineHeight(font)};
    y += rects.question.height;
  }
  if (content.detail && content.detail[0]) {
    const auto detail = renderer.wrappedText(SMALL_FONT_ID, content.detail, inner, kMaxDetailLines);
    if (rects.question.height > 0) y += r3(8);
    rects.detail = Rect{x, y, inner, static_cast<int>(detail.size()) * kNoteLine};
    y += rects.detail.height;
  }
  y += r3(18);
  const auto buttonWidth = [&](const int labelFont, const char* label) {
    return std::min(inner,
                    std::max(r3(124), renderer.getTextWidth(labelFont, label, EpdFontFamily::BOLD) + 2 * r3(18)));
  };
  constexpr int height = r3(60);
  const int primary = buttonWidth(UI_12_FONT_ID, content.primary);
  if (!content.secondary) {
    rects.primary = Rect{x + inner - primary, y, primary, height};
  } else {
    const int secondary = buttonWidth(SMALL_FONT_ID, content.secondary);
    if (primary + secondary + kGap <= inner) {
      rects.secondary = Rect{x, y, secondary, height};
      rects.primary = Rect{x + inner - primary, y, primary, height};
    } else {
      rects.primary = Rect{x, y, inner, height};
      y += height + kGap;
      rects.secondary = Rect{x, y, inner, height};
    }
  }
  y += height + inset;
  rects.frame = Rect{kMargin, kConfirmTop, width, y - kConfirmTop};
  return rects;
}

void drawConfirmation(const GfxRenderer& renderer, const Confirmation& content, const int focus) {
  drawHeader(renderer, questionIsTitle(renderer, content) ? content.question : content.heading);
  const auto rects = confirmationRects(renderer, content);
#if ORBITINK_UI_DENSITY_HIGH
  OrbitInkUi::drawCard(renderer, rects.frame);
#endif
  const int font = questionFont(renderer, content.question);
  if (rects.question.height > 0)
    OrbitInkUi::drawWrapped(renderer, font, rects.question, rects.question.y + renderer.getFontAscenderSize(font),
                            renderer.getLineHeight(font), content.question, kMaxQuestionLines, Align::Start,
                            EpdFontFamily::BOLD);
  if (rects.detail.height > 0) {
    OrbitInkUi::drawWrapped(renderer, SMALL_FONT_ID, rects.detail, rects.detail.y + r3(17), kNoteLine, content.detail,
                            kMaxDetailLines);
  }
  if (content.secondary) OrbitInkUi::drawButton(renderer, rects.secondary, content.secondary, false, focus == 0);
  OrbitInkUi::drawButton(renderer, rects.primary, content.primary, true, focus == 1);
}

Rect backRect() { return OrbitInkUi::headingBackRect(); }
}  // namespace MenuPage
