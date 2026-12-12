#include "OrbitNavBar.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

namespace OrbitNavBar {
using namespace OrbitInkTokens;

int top(const GfxRenderer& renderer) { return renderer.getScreenHeight() - kNavHeight; }

// Four equal cells between the margins: 24-150-276-402-528 on the A4.
Rect cell(const GfxRenderer& renderer, const int index) {
  const int span = renderer.getScreenWidth() - 2 * kMargin;
  const int left = kMargin + span * index / 4;
  const int right = kMargin + span * (index + 1) / 4;
  return Rect{left, top(renderer), right - left, kNavHeight};
}

void draw(const GfxRenderer& renderer, const Destination current) {
  const int y = top(renderer);
  OrbitInkUi::drawRule(renderer, kMargin, y, renderer.getScreenWidth() - 2 * kMargin);
  const freeink::Icon* icons[] = {&ORBITINK_ICON(home), &ORBITINK_ICON(library), &ORBITINK_ICON(catalog),
                                  &ORBITINK_ICON(settings)};
  const char* labels[] = {tr(STR_HOME), tr(STR_NAV_LIBRARY), tr(STR_BOOKORBIT), tr(STR_SETTINGS_TITLE)};
  for (int i = 0; i < static_cast<int>(Destination::Count); i++) {
    const Rect area = cell(renderer, i);
    const int center = area.x + area.width / 2;
    const bool active = i == static_cast<int>(current);
    // The marker sits on the rule, 40 x 3 centred over the icon (R3 nav-active-0: 67, 689).
    if (active) renderer.fillRect(center - kNavMarkerWidth / 2, y + 1, kNavMarkerWidth, kNavMarkerHeight);
    const freeink::Icon& icon = *icons[i];
    drawLucideIcon(renderer, icon, center - icon.w / 2, y + kNavIconOffset);
    OrbitInkUi::drawTextInBox(renderer, UI_10_FONT_ID,
                              Rect{area.x + 2, y + kNavLabelOffset, area.width - 4, kNavLabelHeight}, labels[i],
                              OrbitInkUi::Align::Center, active ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
  }
}
}  // namespace OrbitNavBar
