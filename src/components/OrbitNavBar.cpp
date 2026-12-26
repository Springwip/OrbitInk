#include "OrbitNavBar.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "CrossPointSettings.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkType.h"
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
#if ORBITINK_UI_DENSITY_HIGH
#define NAV_ICON(name) ORBITINK_NAV_ICON(name)
#else
#define NAV_ICON(name) ORBITINK_ICON(name)
#endif
  const freeink::Icon* icons[] = {&NAV_ICON(home), files ? &NAV_ICON(storage) : &NAV_ICON(library),
                                  &NAV_ICON(cloud_sync), &NAV_ICON(controls)};
#undef NAV_ICON
  const char* labels[] = {tr(STR_HOME), files ? tr(STR_NAV_FILES) : tr(STR_NAV_LIBRARY), tr(STR_BOOKORBIT),
                          tr(STR_SETTINGS_TITLE)};
  // The active destination is bold; a bar on the rule marks it on the A4, a black pill behind
  // the icon on the Metalio.
  for (int i = 0; i < static_cast<int>(Destination::Count); i++) {
    const Rect area = cell(renderer, i);
    const int center = area.x + area.width / 2;
    const bool active = i == static_cast<int>(current);
    const freeink::Icon& icon = *icons[i];
#if ORBITINK_UI_DENSITY_HIGH
    constexpr int kPillWidth = 52, kPillHeight = 39, kPillTop = 16, kIconTop = 19, kLabelBaseline = 79;
    if (active)
      renderer.fillRoundedRect(center - kPillWidth / 2, y + kPillTop, kPillWidth, kPillHeight, kPillHeight / 2,
                               Color::Black);
    drawLucideIcon(renderer, icon, center - icon.w / 2, y + kIconTop, !active);
    // The label's own size, then a smaller one, before a translation is cut.
    int font = OrbitInkType::navLabel(active);
    if (renderer.getTextWidth(font, labels[i]) > area.width - 4)
      font = uiFont(active ? UiFace::Sans700 : UiFace::Sans500, 21);
    OrbitInkUi::drawText(renderer, font, Rect{area.x + 2, y, area.width - 4, kNavHeight}, y + kLabelBaseline, labels[i],
                         OrbitInkUi::Align::Center);
#else
    if (active) renderer.fillRect(center - kNavMarkerWidth / 2, y + 1, kNavMarkerWidth, kNavMarkerHeight);
    drawLucideIcon(renderer, icon, center - icon.w / 2, y + kNavIconOffset);
    const Rect labelBox{area.x + 2, y + kNavLabelOffset, area.width - 4, kNavLabelHeight};
    const auto style = active ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
    // A smaller size before a translation is cut.
    const bool fits = renderer.getTextWidth(UI_10_FONT_ID, labels[i], style) <= labelBox.width;
    OrbitInkUi::drawTextInBox(renderer, fits ? UI_10_FONT_ID : SMALL_FONT_ID, labelBox, labels[i],
                              OrbitInkUi::Align::Center, style);
#endif
  }
}
}  // namespace OrbitNavBar
