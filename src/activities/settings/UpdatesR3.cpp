#include "UpdatesR3.h"

#include <AppVersion.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>

#include "MappedInputManager.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

namespace UpdatesR3 {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

namespace {
// Rows from y 137, one every 98 reference px (rule at +83); buttons 504 x 76 at 432 and 520
// (Retry at 522 under the two-line failure at 430); the rollback note from 618.
constexpr int kRowTop[] = {137, 235, 333};
constexpr int kCheckTop = 432;
constexpr int kRollbackTop = 520;
constexpr int kNoteTop = 618;
constexpr int kErrorTop = 430;
constexpr int kRetryTop = 522;

bool inside(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}

Rect rowRect(const GfxRenderer& renderer, const int row) {
  return Rect{kMargin, r3(kRowTop[row]) - r3(10), renderer.getScreenWidth() - 2 * kMargin, r3(98)};
}

Rect buttonRect(const GfxRenderer& renderer, const int top) {
  return Rect{kMargin, r3(top), renderer.getScreenWidth() - 2 * kMargin, r3Span(top, 76)};
}

void drawRow(const GfxRenderer& renderer, const int row, const freeink::Icon& icon, const char* title,
             const char* subtitle, const char* value) {
  const int width = renderer.getScreenWidth();
  const int ref = kRowTop[row];
  const int top = r3(ref);
  const auto at = [top, ref](const int reference) { return top + r3(reference) - r3(ref); };
  drawLucideIcon(renderer, icon, r3(28), at(ref + 27));
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{r3(70), top, r3(330), r3Span(ref, 33)}, at(ref + 24), title,
                       Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{r3(70), at(ref + 35), r3(330), r3Span(ref + 35, 45)}, at(ref + 61),
                       subtitle);
  // The value keeps the right column (128 px) and may reach left over the subtitle's end.
  const int valueRight = width - kMargin;
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{valueRight - r3(200), top, r3(200), r3Span(ref, 80)}, at(ref + 46),
                       value, Align::End, EpdFontFamily::BOLD);
  OrbitInkUi::drawRule(renderer, kMargin, at(ref + 83), width - 2 * kMargin);
}

void drawIconButton(const GfxRenderer& renderer, const Rect& rect, const freeink::Icon& icon, const char* label,
                    const bool primary) {
  if (primary) {
    renderer.fillRoundedRect(rect.x, rect.y, rect.width, rect.height, kButtonRadius, Color::Black);
  } else {
    renderer.drawRoundedRect(rect.x, rect.y, rect.width, rect.height, kFrame, kButtonRadius, true);
  }
  drawLucideIcon(renderer, icon, rect.x + r3(14), rect.y + r3(25), !primary);
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID,
                       Rect{rect.x + r3(48), rect.y, rect.width - r3(48) - r3(10), rect.height}, rect.y + r3(44), label,
                       Align::Start, EpdFontFamily::BOLD, !primary);
}
}  // namespace

bool applies(const GfxRenderer& renderer, const MappedInputManager& mappedInput) {
  return mappedInput.hasTouchHardware() && UITheme::hasBookOrbitHome() &&
         renderer.getOrientation() == GfxRenderer::Orientation::Portrait;
}

void draw(const GfxRenderer& renderer, const char* channel, const char* error, const bool withMore) {
  const int width = renderer.getScreenWidth();
  OrbitInkUi::drawStatusBand(renderer);
  drawLucideIcon(renderer, ORBITINK_ICON(back), r3(43), r3(72));
  OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID,
                       Rect{r3(104), kTitleTop, width - r3(104) - kMargin - kAction, kTitleHeight}, r3(91),
                       tr(STR_UPDATES_R3_TITLE), Align::Start, EpdFontFamily::BOLD);
  if (withMore) {
    const Rect action = OrbitInkUi::headingActionRect(renderer);
    drawLucideIcon(renderer, ORBITINK_ICON(more), action.x + (action.width - ORBITINK_ICON(more).w) / 2,
                   action.y + (action.height - ORBITINK_ICON(more).h) / 2);
  }

  char installed[48];
  snprintf(installed, sizeof(installed), "OrbitInk · %s", AppVersion::gitSha());
  drawRow(renderer, 0, ORBITINK_ICON(info), tr(STR_UPDATES_R3_INSTALLED), installed, AppVersion::version());
  drawRow(renderer, 1, ORBITINK_ICON(update), tr(STR_UPDATES_R3_CHANNEL), tr(STR_UPDATES_R3_CURRENT), channel);
  // The other slot is only read (a few seconds) when the user asks for it: a dash until then.
  drawRow(renderer, 2, ORBITINK_ICON(rollback), tr(STR_UPDATES_R3_PREVIOUS), tr(STR_UPDATES_R3_CHECK_SLOT), "—");

  if (error) {
    OrbitInkUi::drawWrapped(renderer, UI_12_FONT_ID,
                            Rect{kMargin, r3(kErrorTop), width - 2 * kMargin, r3Span(kErrorTop, 76)}, r3(461), r3(28),
                            error, 2, Align::Start, EpdFontFamily::BOLD);
    drawIconButton(renderer, buttonRect(renderer, kRetryTop), ORBITINK_ICON(refresh), tr(STR_UPDATES_R3_RETRY), true);
    return;
  }
  drawIconButton(renderer, buttonRect(renderer, kCheckTop), ORBITINK_ICON(update), tr(STR_UPDATES_R3_CHECK), true);
  drawIconButton(renderer, buttonRect(renderer, kRollbackTop), ORBITINK_ICON(rollback), tr(STR_UPDATES_R3_PREVIOUS),
                 false);
  OrbitInkUi::drawWrapped(renderer, UI_10_FONT_ID, Rect{kMargin, r3(kNoteTop), r3Span(24, 330), r3Span(kNoteTop, 84)},
                          r3(653), r3(26), tr(STR_UPDATES_R3_NOTE), 3);
}

Hit hitTest(const GfxRenderer& renderer, const int x, const int y, const bool error, const bool withMore) {
  if (inside(Rect{r3(24), r3(48), r3Span(24, 76), r3Span(48, 76)}, x, y)) return Hit::Back;
  if (withMore && inside(OrbitInkUi::headingActionRect(renderer), x, y)) return Hit::More;
  if (inside(rowRect(renderer, 1), x, y)) return Hit::Channel;
  if (inside(rowRect(renderer, 2), x, y)) return Hit::Previous;
  if (error) return inside(buttonRect(renderer, kRetryTop), x, y) ? Hit::Retry : Hit::None;
  if (inside(buttonRect(renderer, kCheckTop), x, y)) return Hit::Check;
  if (inside(buttonRect(renderer, kRollbackTop), x, y)) return Hit::Rollback;
  return Hit::None;
}
}  // namespace UpdatesR3
