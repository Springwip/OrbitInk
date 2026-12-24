#include "AnnotationsR3.h"

#include <DisplayCharset.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>
#include <cstring>

#include "MappedInputManager.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

namespace AnnotationsR3 {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

namespace {
// R3 annotation-type segments at y 132, 76 high; with two types each takes half the row
// (26-274 and 278-526) instead of R3's three 164-wide thirds.
constexpr int kSegmentTop = 132;
constexpr int kSegmentLeft[] = {26, 278};
constexpr int kSegmentWidth = 248;
// annotation0 rows: title box from 231, a row every 104, the rule at +89 under the title.
constexpr int kFirstRowTop = 218;
constexpr int kRowStep = 104;
constexpr int kButtonTop = 668;  // Return to book: 100 reference px above the bottom edge
constexpr int kEmptyTop = 262;

// The reader's Sommaire: tabs 112-164 under the title, rows from 176, chapter rows of 46,
// and the reading position in the last 64 px.
constexpr int kTabTop = 112;
constexpr int kTabBottom = 164;
constexpr int kReaderFirstRowTop = 176;
constexpr int kChapterRow = 46;
constexpr int kFooterHeight = 64;

struct ReaderContext {
  bool active = false;
  char title[96] = {};
  int permille = 0;
  uint32_t page = 0;
  uint32_t pageCount = 0;
};
ReaderContext context;

bool inside(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}

Rect segmentRect(const int index) {
  if (context.active) {
    // Chapters, Bookmarks, Notes: thirds of the content width, in the mockup's order.
    static constexpr int kOrder[] = {1, 2, 0};  // Tab::Bookmarks -> slot 1, Clippings -> 2, Chapters -> 0
    const int slot = kOrder[index];
    const int width = r3(552) - 2 * kMargin;
    return Rect{kMargin + width * slot / 3, r3(kTabTop), width / 3, r3Span(kTabTop, kTabBottom - kTabTop)};
  }
  return Rect{r3(kSegmentLeft[index]), r3(kSegmentTop), r3Span(kSegmentLeft[index], kSegmentWidth),
              r3Span(kSegmentTop, 76)};
}

Rect returnRect(const GfxRenderer& renderer) {
  return Rect{kMargin, renderer.getScreenHeight() - (r3(768) - r3(kButtonTop)), renderer.getScreenWidth() - 2 * kMargin,
              r3Span(kButtonTop, 76)};
}

int firstRowTop() { return r3(context.active ? kReaderFirstRowTop : kFirstRowTop); }
int rowTop(const int slot) { return firstRowTop() + slot * r3(kRowStep); }
int footerTop(const GfxRenderer& renderer) { return renderer.getScreenHeight() - r3(kFooterHeight); }

void drawReaderFooter(const GfxRenderer& renderer) {
  const int width = renderer.getScreenWidth();
  const int top = footerTop(renderer);
  OrbitInkUi::drawRule(renderer, kMargin, top, width - 2 * kMargin);
  const int middle = top + r3(kFooterHeight) / 2;
  const int baseline = middle + renderer.getFontAscenderSize(UI_10_FONT_ID) * 2 / 5;
  char reading[32];
  snprintf(reading, sizeof(reading), tr(STR_CONTENTS_READING_FORMAT), (context.permille + 5) / 10);
  const int readingWidth = renderer.getTextWidth(UI_10_FONT_ID, reading);
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{kMargin, top, readingWidth, r3(kFooterHeight)}, baseline, reading);
  char pages[32] = {};
  if (context.pageCount > 0) {
    snprintf(pages, sizeof(pages), "%lu / %lu", static_cast<unsigned long>(context.page),
             static_cast<unsigned long>(context.pageCount));
  }
  const int pagesWidth = pages[0] ? renderer.getTextWidth(UI_10_FONT_ID, pages) : 0;
  if (pages[0]) {
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID,
                         Rect{width - kMargin - pagesWidth, top, pagesWidth, r3(kFooterHeight)}, baseline, pages);
  }
  const int trackLeft = kMargin + readingWidth + r3(16);
  const int trackRight = width - kMargin - (pagesWidth > 0 ? pagesWidth + r3(16) : 0);
  if (trackRight - trackLeft > r3(40)) {
    OrbitInkUi::drawProgress(renderer, Rect{trackLeft, middle - r3(3), trackRight - trackLeft, r3(7)},
                             context.permille);
  }
}

Rect rowRect(const GfxRenderer& renderer, const int slot) {
  return Rect{kMargin, rowTop(slot), renderer.getScreenWidth() - 2 * kMargin, r3(kRowStep)};
}
}  // namespace

void setReaderContext(const char* bookTitle, const int permille, const uint32_t page, const uint32_t pageCount) {
  context.active = true;
  snprintf(context.title, sizeof(context.title), "%s", bookTitle ? bookTitle : "");
  context.permille = permille < 0 ? 0 : (permille > 1000 ? 1000 : permille);
  context.page = page;
  context.pageCount = pageCount;
}

void clearReaderContext() { context = ReaderContext{}; }

bool inReader() { return context.active; }

bool applies(const GfxRenderer& renderer, const MappedInputManager& mappedInput) {
  return mappedInput.hasTouchHardware() && UITheme::hasBookOrbitHome() &&
         renderer.getOrientation() == GfxRenderer::Orientation::Portrait;
}

void drawFrame(const GfxRenderer& renderer, const Tab active, const bool withReturnButton) {
  const int width = renderer.getScreenWidth();
  OrbitInkUi::drawStatusBand(renderer);
  drawLucideIcon(renderer, ORBITINK_ICON(back), r3(43), r3(72));
  if (context.active) {
    // The book's title in the heading serif (the display font for a non-Latin title), the
    // three tabs with a bold underlined current one, and the reading position at the foot.
    const char* title = context.title[0] ? context.title : tr(STR_MENU_CONTENTS);
    const Rect titleBox{r3(104), kTitleTop, width - r3x(104) - kMargin, kTitleHeight};
    // Ellipsized in the serif like the other headings; a non-Latin title takes the display font.
    const int font = display_charset::fits(title) ? SERIF_FONT_ID : DISPLAY_FONT_ID;
    OrbitInkUi::drawText(renderer, font, titleBox, kTitleBaseline, title, Align::Start, EpdFontFamily::BOLD);
    const char* tabs[] = {tr(STR_BOOKMARKS), tr(STR_MENU_NOTES), tr(STR_CONTENTS_CHAPTERS)};
    for (int i = 0; i < 3; i++) {
      const Rect box = segmentRect(i);
      const bool on = static_cast<int>(active) == i;
      OrbitInkUi::drawText(renderer, UI_12_FONT_ID, box, box.y + r3(34), tabs[i], Align::Center,
                           on ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
      if (on) renderer.fillRect(box.x + r3(8), box.y + box.height - r3(4), box.width - 2 * r3(8), r3(4));
    }
    OrbitInkUi::drawRule(renderer, kMargin, r3(kTabBottom), width - 2 * kMargin);
    drawReaderFooter(renderer);
    return;
  }
  OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID, Rect{r3x(104), kTitleTop, width - r3x(104) - kMargin, kTitleHeight},
                       kTitleBaseline, tr(STR_ANNOTATIONS), Align::Start, EpdFontFamily::BOLD);

  const char* labels[] = {tr(STR_BOOKMARKS), tr(STR_CLIPPINGS)};
  for (int i = 0; i < 2; i++) {
    const Rect box = segmentRect(i);
    const bool on = static_cast<int>(active) == i;
    if (on) {
      renderer.fillRoundedRect(box.x, box.y, box.width, box.height, kButtonRadius, Color::Black);
    } else {
      renderer.drawRoundedRect(box.x, box.y, box.width, box.height, kFrame, kButtonRadius, true);
    }
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{box.x + r3(5), box.y, box.width - 2 * r3(5), box.height},
                         box.y + r3(176) - r3(kSegmentTop), labels[i], Align::Center, EpdFontFamily::BOLD, !on);
  }

  if (withReturnButton) {
    const Rect button = returnRect(renderer);
    renderer.drawRoundedRect(button.x, button.y, button.width, button.height, kFrame, kButtonRadius, true);
    drawLucideIcon(renderer, ORBITINK_ICON(back), button.x + r3(14), button.y + r3(25));
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID,
                         Rect{button.x + r3(48), button.y, button.width - r3(48) - r3(10), button.height},
                         button.y + r3(44), tr(STR_RETURN_TO_BOOK), Align::Start, EpdFontFamily::BOLD);
  }
}

int rowsPerPage(const GfxRenderer& renderer) {
  const int bottom = context.active ? footerTop(renderer) : returnRect(renderer).y - r3(8);
  const int rows = (bottom - firstRowTop()) / r3(kRowStep);
  return rows > 0 ? rows : 1;
}

void drawRow(const GfxRenderer& renderer, const int slot, const freeink::Icon& icon, const char* title,
             const char* subtitle, const bool focused) {
  const int width = renderer.getScreenWidth();
  const int top = rowTop(slot);
  const auto at = [top](const int reference) { return top + r3(reference) - r3(kFirstRowTop); };
  drawLucideIcon(renderer, icon, r3(28), at(261));
  const Rect text{r3(70), 0, r3(480) - kMarginShift - r3x(70), 0};
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{text.x, at(231), text.width, r3Span(231, 33)}, at(255), title,
                       Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{text.x, at(266), text.width, r3Span(266, 51)}, at(297), subtitle);
  drawLucideIcon(renderer, ORBITINK_ICON(chevron_right), width - r3(552) + r3(496) - kMarginShift, at(261));
  OrbitInkUi::drawRule(renderer, kMargin, at(320), width - 2 * kMargin);
  if (focused) {
    const Rect row = rowRect(renderer, slot);
    renderer.drawRoundedRect(row.x - r3(4), row.y + r3(6), row.width + 2 * r3(4), row.height - r3(12), 2, kButtonRadius,
                             true);
  }
}

void drawPageIndicator(const GfxRenderer& renderer, const int page, const int pageCount) {
  if (pageCount <= 1) return;
  char text[16];
  snprintf(text, sizeof(text), "%d/%d", page + 1, pageCount);
  if (context.active) {
    // Over the footer's rule, at the right.
    const int top = footerTop(renderer) - r3(30);
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, top, renderer.getScreenWidth() - 2 * kMargin, r3(28)},
                         top + r3(20), text, Align::End, EpdFontFamily::BOLD);
    return;
  }
  const Rect button = returnRect(renderer);
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{button.x, button.y, button.width - r3(16), button.height},
                       button.y + r3(44), text, Align::End, EpdFontFamily::BOLD);
}

Rect drawEmpty(const GfxRenderer& renderer, const Tab tab) {
  const bool bookmarks = tab == Tab::Bookmarks;
  return OrbitInkUi::drawEmptyState(
      renderer, r3(kEmptyTop), bookmarks ? ORBITINK_LARGE_ICON(bookmark) : ORBITINK_LARGE_ICON(highlight),
      bookmarks ? tr(STR_NO_BOOKMARKS) : (inReader() ? tr(STR_NO_NOTES) : tr(STR_NO_CLIPPINGS)),
      bookmarks ? tr(STR_ANNOTATIONS_EMPTY_BOOKMARKS)
                : (inReader() ? tr(STR_ANNOTATIONS_EMPTY_NOTES) : tr(STR_ANNOTATIONS_EMPTY_CLIPPINGS)),
      tr(STR_RETURN_TO_BOOK));
}

Hit hitTest(const GfxRenderer& renderer, const int x, const int y, const int listed, const bool empty, int& row) {
  if (inside(Rect{kMargin, r3(48), r3Span(24, 76), r3Span(48, 76)}, x, y)) return Hit::Back;
  if (inside(segmentRect(0), x, y)) return Hit::Bookmarks;
  if (inside(segmentRect(1), x, y)) return Hit::Clippings;
  if (context.active && inside(segmentRect(2), x, y)) return Hit::Chapters;
  if (empty) {
    const Rect button{r3(76), r3(kEmptyTop) + r3(358) - r3(168), renderer.getScreenWidth() - 2 * r3(76), kAction};
    return inside(button, x, y) ? Hit::ReturnToBook : Hit::None;
  }
  if (!context.active && inside(returnRect(renderer), x, y)) return Hit::ReturnToBook;
  for (int i = 0; i < listed; i++) {
    if (inside(rowRect(renderer, i), x, y)) {
      row = i;
      return Hit::Row;
    }
  }
  return Hit::None;
}

int chapterRowsPerPage(const GfxRenderer& renderer) {
  const int rows = (footerTop(renderer) - r3(kReaderFirstRowTop) - r3(8)) / r3(kChapterRow);
  return rows > 0 ? rows : 1;
}

void drawChapterRow(const GfxRenderer& renderer, const int slot, const char* title, const int level,
                    const uint32_t page, const bool current, const bool focused) {
  const int width = renderer.getScreenWidth();
  const int top = r3(kReaderFirstRowTop) + slot * r3(kChapterRow);
  const int height = r3(kChapterRow);
  const int baseline = top + height / 2 + renderer.getFontAscenderSize(UI_12_FONT_ID) * 2 / 5;
  char pageText[12] = {};
  if (page > 0) snprintf(pageText, sizeof(pageText), "%lu", static_cast<unsigned long>(page));
  const int pageWidth = pageText[0] ? renderer.getTextWidth(UI_12_FONT_ID, pageText) : 0;
  const int indent = r3(8) + (level > 1 ? (level - 1) * r3(16) : 0);
  const auto style = current ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID,
                       Rect{kMargin + indent, top, width - 2 * kMargin - indent - pageWidth - r3(16), height}, baseline,
                       title, Align::Start, style);
  if (pageText[0]) {
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{width - kMargin - pageWidth - r3(4), top, pageWidth, height},
                         baseline, pageText, Align::End, style);
  }
  // The current chapter: bold, with a bar in the margin.
  if (current)
    renderer.fillRoundedRect(kMargin - r3(14), top + r3(10), r3(5), height - 2 * r3(10), r3(2), Color::Black);
  OrbitInkUi::drawRule(renderer, kMargin, top + height - 1, width - 2 * kMargin);
  if (focused) {
    renderer.drawRoundedRect(kMargin - r3(4), top + r3(3), width - 2 * kMargin + 2 * r3(4), height - r3(6), 2,
                             kButtonRadius, true);
  }
}

int chapterRowAt(const GfxRenderer& renderer, const int x, const int y, const int listed) {
  for (int i = 0; i < listed; i++) {
    const Rect row{kMargin, r3(kReaderFirstRowTop) + i * r3(kChapterRow), renderer.getScreenWidth() - 2 * kMargin,
                   r3(kChapterRow)};
    if (inside(row, x, y)) return i;
  }
  return -1;
}
}  // namespace AnnotationsR3
