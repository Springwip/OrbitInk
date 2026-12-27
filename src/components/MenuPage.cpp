#include "MenuPage.h"

#include <GfxRenderer.h>
#include <HalGPIO.h>

#include <algorithm>
#include <vector>

#include "components/CompactHeader.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkType.h"
#include "components/OrbitInkUi.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

namespace MenuPage {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

namespace {
// Interface v10, `options` and `history`: the first row under the header, the row, then the group
// label (its gap, its box closed by a rule). Native pixels of each reader.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kTop = 164;
constexpr int kRowHeight = 78;
constexpr int kDetailRowHeight = 89;
constexpr int kDetailLabelBase = 36;
constexpr int kDetailBase = 72;
constexpr int kGroupGap = 18;
constexpr int kGroupLabel = 50;
constexpr int kLabelX = 93;
constexpr int kChevronGap = 17;
constexpr int kNoteLine = 31;
constexpr int kNoteBase = 27;
constexpr int kNoteGap = 14;
#else
constexpr int kTop = 113;
constexpr int kRowHeight = 72;
constexpr int kDetailRowHeight = 77;
constexpr int kDetailLabelBase = 32;
constexpr int kDetailBase = 62;
constexpr int kGroupGap = 13;
constexpr int kGroupLabel = 32;
constexpr int kLabelX = 63;
constexpr int kChevronGap = 12;
constexpr int kNoteLine = 21;
constexpr int kNoteBase = 16;
constexpr int kNoteGap = 10;
#endif
constexpr int kGroupHeight = kGroupGap + kGroupLabel;
constexpr int kMaxNoteLines = 3;
constexpr int kFooterHeight = r3(60);
constexpr int kFooterFoot = r3(16);
constexpr int kMaxDetailLines = 12;
constexpr int kMaxQuestionLines = 4;

int heightOf(const List& list, const int row) { return kRowHeight + (list.startsGroup(row) ? kGroupHeight : 0); }

// The baseline that centres a line in a row, over its rule.
int baselineIn(const GfxRenderer& renderer, const Rect& box, const int font) {
  return OrbitInkUi::middleBaseline(renderer, font, box.y, box.height - kRule);
}
}  // namespace

bool applies(const GfxRenderer& renderer) {
  return OrbitInkUi::chromeApplies() && renderer.getOrientation() == GfxRenderer::Orientation::Portrait;
}

int rowHeight() { return kRowHeight; }
int detailRowHeight() { return kDetailRowHeight; }

namespace {
constexpr int kDetailLine = ORBITINK_UI_DENSITY_HIGH ? 31 : 20;

int valueWidth(const GfxRenderer& renderer, const Row& row, const int rowWidth) {
#if ORBITINK_UI_DENSITY_HIGH
  const int font = row.strongValue ? OrbitInkType::metaStrong() : valueFont();
#else
  const int font = valueFont();
#endif
  const auto style = row.strongValue ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
  return std::min(rowWidth * 2 / 5, renderer.getTextWidth(font, row.value, style));
}
}  // namespace

int detailRowHeight(const GfxRenderer& renderer, const Row& row) {
  if (!row.detail || !row.detail[0]) return kDetailRowHeight;
  int width = renderer.getScreenWidth() - kMargin - (row.icon ? kLabelX : kMargin);
  if (row.chevron) width -= ORBITINK_SMALL_ICON(chevron_right).w + kChevronGap;
  if (row.value && row.value[0]) width -= valueWidth(renderer, row, renderer.getScreenWidth() - 2 * kMargin) + r3(12);
  if (renderer.getTextWidth(valueFont(), row.detail) <= width) return kDetailRowHeight;
  return kDetailRowHeight + kDetailLine + (ORBITINK_UI_DENSITY_HIGH ? 5 : 0);
}
int contentTop() { return kTop; }

Rect column(const GfxRenderer& renderer, const Rect& safe) {
  int left = safe.x;
  int right = safe.x + safe.width;
  if (applies(renderer)) {
    left = std::max(left, kMargin);
    right = std::min(right, renderer.getScreenWidth() - kMargin);
  } else {
    const int padding = UITheme::getInstance().getMetrics().contentSidePadding;
    left += padding;
    right -= padding;
  }
  return Rect{left, safe.y, std::max(1, right - left), safe.height};
}

int valueFont() { return OrbitInkType::meta(); }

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
  OrbitInkUi::drawHeader(renderer, title, true);
}

int noteLineCount(const GfxRenderer& renderer, const std::string& note) {
  if (note.empty()) return 0;
  return static_cast<int>(
      renderer.wrappedText(valueFont(), note.c_str(), renderer.getScreenWidth() - 2 * kMargin, kMaxNoteLines).size());
}

void drawNote(const GfxRenderer& renderer, const std::string& note) {
  if (note.empty()) return;
  const Rect box{kMargin, kTop, renderer.getScreenWidth() - 2 * kMargin, kMaxNoteLines * kNoteLine};
  OrbitInkUi::drawWrapped(renderer, valueFont(), box, noteBaseline(), kNoteLine, note.c_str(), kMaxNoteLines);
}

int noteBaseline() { return kTop + kNoteBase; }

int drawSubtitle(const GfxRenderer& renderer, const Rect& safe, const std::string& text) {
  if (applies(renderer)) {
    drawNote(renderer, text);
    return makeList(renderer, 0, 0, std::max(1, noteLineCount(renderer, text))).top;
  }
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int top = CompactHeader::contentTop(renderer);
  GUI.drawSubHeader(renderer, Rect{safe.x, top, safe.width, metrics.tabBarHeight}, text.c_str());
  return top + metrics.tabBarHeight + metrics.verticalSpacing;
}

void drawGroup(const GfxRenderer& renderer, const Rect& row, const char* label) {
  const Rect box{row.x, row.y - kGroupLabel, row.width, kGroupLabel};
#if ORBITINK_UI_DENSITY_HIGH
  const int font = OrbitInkType::groupLabel();
  OrbitInkUi::drawCaps(renderer, font, box, baselineIn(renderer, box, font), label, 0);
#else
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, box, box.y + 19, label, Align::Start, EpdFontFamily::BOLD);
#endif
  OrbitInkUi::drawRule(renderer, row.x, row.y - kRule, row.width);
}

void drawRow(const GfxRenderer& renderer, const Rect& rect, const Row& row, const bool focused) {
  const int middle = rect.y + (rect.height - kRule) / 2;
  int textX = rect.x;
  if (row.icon) {
    drawLucideIcon(renderer, *row.icon, rect.x, middle - row.icon->h / 2);
    textX = kLabelX;
  }
  int right = rect.x + rect.width;
  if (row.chevron) {
    const freeink::Icon& chevron = ORBITINK_SMALL_ICON(chevron_right);
    drawLucideIcon(renderer, chevron, right - chevron.w, middle - chevron.h / 2);
    right -= chevron.w + kChevronGap;
  }
  if (row.value && row.value[0]) {
    // The value keeps up to two fifths of the row; the label gets the rest.
#if ORBITINK_UI_DENSITY_HIGH
    const int font = row.strongValue ? OrbitInkType::metaStrong() : valueFont();
    constexpr int drop = 0;
#else
    const int font = valueFont();
    constexpr int drop = 2;
#endif
    const auto style = row.strongValue ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
    const int width = valueWidth(renderer, row, rect.width);
    OrbitInkUi::drawText(renderer, font, Rect{right - width, rect.y, width, rect.height},
                         baselineIn(renderer, rect, font) + drop, row.value, Align::End, style);
    right -= width + r3(12);
  }
  const int width = std::max(1, right - textX);
  // A label too long for the body role takes the smaller one before it is cut.
#if ORBITINK_UI_DENSITY_HIGH
  int font = OrbitInkType::rowLabel();
  if (renderer.getTextWidth(font, row.label) > width) font = OrbitInkType::link();
#else
  const int font =
      renderer.getTextWidth(UI_12_FONT_ID, row.label, EpdFontFamily::BOLD) <= width ? UI_12_FONT_ID : UI_10_FONT_ID;
#endif
  const bool hasDetail = row.detail && row.detail[0];
  OrbitInkUi::drawText(renderer, font, Rect{textX, rect.y, width, rect.height},
                       hasDetail ? rect.y + kDetailLabelBase : baselineIn(renderer, rect, font), row.label,
                       Align::Start, EpdFontFamily::BOLD);
  if (hasDetail)
    OrbitInkUi::drawWrapped(renderer, valueFont(), Rect{textX, rect.y, width, rect.height}, rect.y + kDetailBase,
                            kDetailLine, row.detail, rect.height > kDetailRowHeight ? 2 : 1);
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
  const int offset = (track - thumb) * std::min(first, steps) / steps;
#if ORBITINK_UI_DENSITY_HIGH
  OrbitInkUi::drawScrollRail(renderer, list.top, track, thumb, offset);
#else
  int insets[4]{};
  renderer.getOrientedViewableTRBL(&insets[0], &insets[1], &insets[2], &insets[3]);
  constexpr int kRailWidth = 2;
  const int x = std::min(535, renderer.getScreenWidth() - insets[1] - 8 - kRailWidth);
  renderer.fillRect(x, list.top + offset, kRailWidth, thumb);
#endif
}

Rect footerRect(const GfxRenderer& renderer, const int button) {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  const int half = (width - kGap) / 2;
  const int y = renderer.getScreenHeight() - kFooterFoot - kFooterHeight;
  return button == 0 ? Rect{kMargin, y, half, kFooterHeight}
                     : Rect{kMargin + half + kGap, y, width - half - kGap, kFooterHeight};
}

// ---- The confirmation page: the text at the top, the buttons at the bottom ----
namespace {
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kTextTop = kTop + 28;
constexpr int kQuestionStep = 42;
constexpr int kDetailStep = 38;
constexpr int kTextGap = 18;
constexpr int kButtonHeight = 76;
constexpr int kButtonGap = 16;
int questionRole() { return OrbitInkType::dialogTitle(); }
int detailFont() { return OrbitInkType::body(); }
// The smallest size a page title takes before it is cut.
int titleFont(const GfxRenderer&, const char*, int) { return OrbitInkType::sectionTitle(); }
#else
constexpr int kTextTop = kTop + 26;
constexpr int kQuestionStep = 32;
constexpr int kDetailStep = 27;
constexpr int kTextGap = 10;
constexpr int kButtonHeight = 59;
constexpr int kButtonGap = 8;
int questionRole() { return TITLE_FONT_ID; }
int detailFont() { return UI_12_FONT_ID; }
int titleFont(const GfxRenderer& renderer, const char* title, const int width) {
  return OrbitInkUi::headingFont(renderer, title, width);
}
#endif

// The page is named after a question short enough for its heading, when a detail follows.
bool questionIsTitle(const GfxRenderer& renderer, const Confirmation& content) {
  if (!content.secondary || !content.detail || !content.detail[0]) return false;
  const int width = renderer.getScreenWidth() - kMargin - kTitleAfterBackX;
  return renderer.getTextWidth(titleFont(renderer, content.question, width), content.question, EpdFontFamily::BOLD) <=
         width;
}

int questionFont(const GfxRenderer& renderer, const char* text) {
  // The title role is Latin only: any other text takes the body font.
  return OrbitInkUi::headingFont(renderer, text, 0) == SERIF_FONT_ID ? questionRole() : UI_12_FONT_ID;
}
}  // namespace

ConfirmationRects confirmationRects(const GfxRenderer& renderer, const Confirmation& content) {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  ConfirmationRects rects;
  int y = renderer.getScreenHeight() - kMargin - kButtonHeight;
  if (content.secondary) {
    rects.secondary = Rect{kMargin, y, width, kButtonHeight};
    y -= kButtonHeight + kButtonGap;
  }
  rects.primary = Rect{kMargin, y, width, kButtonHeight};
  return rects;
}

void drawConfirmation(const GfxRenderer& renderer, const Confirmation& content, const int focus) {
  const bool titled = questionIsTitle(renderer, content);
  drawHeader(renderer, titled ? content.question : content.heading);
  const auto rects = confirmationRects(renderer, content);
  const Rect box{kMargin, kTextTop, rects.primary.width, rects.primary.y - kTextTop};
  int y = box.y;
  if (!titled) {
    const int font = questionFont(renderer, content.question);
    const int lines =
        OrbitInkUi::drawWrapped(renderer, font, box, OrbitInkUi::middleBaseline(renderer, font, y, kQuestionStep),
                                kQuestionStep, content.question, kMaxQuestionLines, Align::Start, EpdFontFamily::BOLD);
    y += lines * kQuestionStep + kTextGap;
  }
  if (content.detail && content.detail[0]) {
    OrbitInkUi::drawWrapped(renderer, detailFont(), box,
                            OrbitInkUi::middleBaseline(renderer, detailFont(), y, kDetailStep), kDetailStep,
                            content.detail, kMaxDetailLines);
  }
  OrbitInkUi::drawWideButton(renderer, rects.primary, content.primary, true, focus == 1);
  if (content.secondary) OrbitInkUi::drawWideButton(renderer, rects.secondary, content.secondary, false, focus == 0);
}

Rect backRect() { return OrbitInkUi::headingBackRect(); }
}  // namespace MenuPage
