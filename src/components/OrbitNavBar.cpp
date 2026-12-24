#include "OrbitNavBar.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "CrossPointSettings.h"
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
  // Swap Library/Files turns the Library tab into the file browser's Files tab.
  const bool files = SETTINGS.isLibraryFileBrowserSwapped();
  const freeink::Icon* icons[] = {&ORBITINK_ICON(home), files ? &ORBITINK_ICON(storage) : &ORBITINK_ICON(library),
                                  &ORBITINK_ICON(cloud_sync), &ORBITINK_ICON(controls)};
  const char* labels[] = {tr(STR_HOME), files ? tr(STR_NAV_FILES) : tr(STR_NAV_LIBRARY), tr(STR_BOOKORBIT),
                          tr(STR_SETTINGS_TITLE)};
  // The nav role, regular, the active destination bold (no smaller fallback size and no
  // overprinted faux bold: the labels fit their 122 px boxes). The A4 marks the destination
  // with a bar on the rule, the Metalio with a black pill behind the icon.
#if ORBITINK_UI_DENSITY_HIGH
  constexpr bool kPill = true;
  const int font = SMALL_FONT_ID;
#else
  constexpr bool kPill = false;
  const int font = UI_10_FONT_ID;
#endif
  for (int i = 0; i < static_cast<int>(Destination::Count); i++) {
    const Rect area = cell(renderer, i);
    const int center = area.x + area.width / 2;
    const bool active = i == static_cast<int>(current);
    // The marker sits on the rule, 40 x 3 centred over the icon (R3 nav-active-0: 67, 689).
    const freeink::Icon& icon = *icons[i];
    const int iconTop = y + kNavIconOffset;
    if (active && kPill) {
      const int height = icon.h + 2 * r3(3);
      const int width = r3(42);
      renderer.fillRoundedRect(center - width / 2, iconTop - r3(3), width, height, height / 2, Color::Black);
    } else if (active) {
      renderer.fillRect(center - kNavMarkerWidth / 2, y + 1, kNavMarkerWidth, kNavMarkerHeight);
    }
    drawLucideIcon(renderer, icon, center - icon.w / 2, iconTop, !(active && kPill));
    const auto style = active ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
    const Rect labelBox{area.x + 2, y + kNavLabelOffset, area.width - 4, kNavLabelHeight};
    OrbitInkUi::drawTextInBox(renderer, font, labelBox, labels[i], OrbitInkUi::Align::Center, style);
  }
}
}  // namespace OrbitNavBar
