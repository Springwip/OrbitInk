#include "AnnotationsR3.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>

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

bool inside(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}

Rect segmentRect(const int index) {
  return Rect{r3(kSegmentLeft[index]), r3(kSegmentTop), r3Span(kSegmentLeft[index], kSegmentWidth),
              r3Span(kSegmentTop, 76)};
}

Rect returnRect(const GfxRenderer& renderer) {
  return Rect{kMargin, renderer.getScreenHeight() - (r3(768) - r3(kButtonTop)), renderer.getScreenWidth() - 2 * kMargin,
              r3Span(kButtonTop, 76)};
}

int rowTop(const int slot) { return r3(kFirstRowTop) + slot * r3(kRowStep); }

Rect rowRect(const GfxRenderer& renderer, const int slot) {
  return Rect{kMargin, rowTop(slot), renderer.getScreenWidth() - 2 * kMargin, r3(kRowStep)};
}
}  // namespace

bool applies(const GfxRenderer& renderer, const MappedInputManager& mappedInput) {
  return mappedInput.hasTouchHardware() && UITheme::hasBookOrbitHome() &&
         renderer.getOrientation() == GfxRenderer::Orientation::Portrait;
}

void drawFrame(const GfxRenderer& renderer, const Tab active, const bool withReturnButton) {
  const int width = renderer.getScreenWidth();
  OrbitInkUi::drawStatusBand(renderer);
  drawLucideIcon(renderer, ORBITINK_ICON(back), r3(43), r3(72));
  OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID, Rect{r3(104), kTitleTop, width - r3(104) - kMargin, kTitleHeight},
                       r3(91), tr(STR_ANNOTATIONS), Align::Start, EpdFontFamily::BOLD);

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
  const int bottom = returnRect(renderer).y - r3(8);
  const int rows = (bottom - r3(kFirstRowTop)) / r3(kRowStep);
  return rows > 0 ? rows : 1;
}

void drawRow(const GfxRenderer& renderer, const int slot, const freeink::Icon& icon, const char* title,
             const char* subtitle, const bool focused) {
  const int width = renderer.getScreenWidth();
  const int top = rowTop(slot);
  const auto at = [top](const int reference) { return top + r3(reference) - r3(kFirstRowTop); };
  drawLucideIcon(renderer, icon, r3(28), at(261));
  const Rect text{r3(70), 0, r3(480) - r3(70), 0};
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{text.x, at(231), text.width, r3Span(231, 33)}, at(255), title,
                       Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{text.x, at(266), text.width, r3Span(266, 51)}, at(297), subtitle);
  drawLucideIcon(renderer, ORBITINK_ICON(chevron_right), width - r3(552) + r3(496), at(261));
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
  const Rect button = returnRect(renderer);
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{button.x, button.y, button.width - r3(16), button.height},
                       button.y + r3(44), text, Align::End, EpdFontFamily::BOLD);
}

Rect drawEmpty(const GfxRenderer& renderer, const Tab tab) {
  const bool bookmarks = tab == Tab::Bookmarks;
  return OrbitInkUi::drawEmptyState(
      renderer, r3(kEmptyTop), bookmarks ? ORBITINK_LARGE_ICON(bookmark) : ORBITINK_LARGE_ICON(highlight),
      bookmarks ? tr(STR_NO_BOOKMARKS) : tr(STR_NO_CLIPPINGS),
      bookmarks ? tr(STR_ANNOTATIONS_EMPTY_BOOKMARKS) : tr(STR_ANNOTATIONS_EMPTY_CLIPPINGS), tr(STR_RETURN_TO_BOOK));
}

Hit hitTest(const GfxRenderer& renderer, const int x, const int y, const int listed, const bool empty, int& row) {
  if (inside(Rect{r3(24), r3(48), r3Span(24, 76), r3Span(48, 76)}, x, y)) return Hit::Back;
  if (inside(segmentRect(0), x, y)) return Hit::Bookmarks;
  if (inside(segmentRect(1), x, y)) return Hit::Clippings;
  if (empty) {
    const Rect button{r3(76), r3(kEmptyTop) + r3(358) - r3(168), renderer.getScreenWidth() - 2 * r3(76), kAction};
    return inside(button, x, y) ? Hit::ReturnToBook : Hit::None;
  }
  if (inside(returnRect(renderer), x, y)) return Hit::ReturnToBook;
  for (int i = 0; i < listed; i++) {
    if (inside(rowRect(renderer, i), x, y)) {
      row = i;
      return Hit::Row;
    }
  }
  return Hit::None;
}
}  // namespace AnnotationsR3
