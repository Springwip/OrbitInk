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
                                  &ORBITINK_ICON(bookorbit), &ORBITINK_ICON(settings)};
  const char* labels[] = {tr(STR_HOME), files ? tr(STR_NAV_FILES) : tr(STR_NAV_LIBRARY), tr(STR_BOOKORBIT),
                          tr(STR_SETTINGS_TITLE)};
  // One size for the four labels: when one is too wide for its cell in the bold UI font
  // (French "Bibliothèque"), all four are set one size down rather than any being cut.
  // The second cell is measured with both of its labels so the size does not change
  // when Swap Library/Files is toggled.
  int labelWidth = cell(renderer, 0).width - 4;
  for (int i = 1; i < static_cast<int>(Destination::Count); i++) {
    if (cell(renderer, i).width - 4 < labelWidth) labelWidth = cell(renderer, i).width - 4;
  }
  const char* fitted[] = {labels[0], tr(STR_NAV_LIBRARY), tr(STR_NAV_FILES), labels[2], labels[3]};
  int font = UI_10_FONT_ID;
  for (const char* label : fitted) {
    if (renderer.getTextWidth(UI_10_FONT_ID, label, EpdFontFamily::BOLD) > labelWidth) font = SMALL_FONT_ID;
  }
  for (int i = 0; i < static_cast<int>(Destination::Count); i++) {
    const Rect area = cell(renderer, i);
    const int center = area.x + area.width / 2;
    const bool active = i == static_cast<int>(current);
    // The marker sits on the rule, 40 x 3 centred over the icon (R3 nav-active-0: 67, 689).
    if (active) renderer.fillRect(center - kNavMarkerWidth / 2, y + 1, kNavMarkerWidth, kNavMarkerHeight);
    const freeink::Icon& icon = *icons[i];
    drawLucideIcon(renderer, icon, center - icon.w / 2, y + kNavIconOffset);
    const auto style = active ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
    const Rect labelBox{area.x + 2, y + kNavLabelOffset, area.width - 4, kNavLabelHeight};
    OrbitInkUi::drawTextInBox(renderer, font, labelBox, labels[i], OrbitInkUi::Align::Center, style);
    // The small UI font has no bold face: overprint the active label one pixel to the
    // right so French keeps the bold active tab that English gets from UI_10 bold.
    if (active && font == SMALL_FONT_ID) {
      const Rect shifted{labelBox.x + 1, labelBox.y, labelBox.width, labelBox.height};
      OrbitInkUi::drawTextInBox(renderer, font, shifted, labels[i], OrbitInkUi::Align::Center, style);
    }
  }
}
}  // namespace OrbitNavBar
