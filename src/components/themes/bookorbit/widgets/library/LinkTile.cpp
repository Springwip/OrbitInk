#include "LinkTile.h"

#include <GfxRenderer.h>

#include <cstdio>

#include "AppCapabilities.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

namespace BookOrbitHomeLinkTile {
namespace {
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kIconSize;
using BookOrbitHomeLayout::kPad;
constexpr int kBigValueBaseline = ORBITINK_UI_PX(38);  // BookOrbitHomeTiles::drawBigValue's baseline
}  // namespace

void drawLinkBody(const BookOrbitHomePageContext& context, const Rect& area, const char* title,
                  const freeink::Icon& icon, const int32_t value, const char* unit, const char* detail,
                  const int valueTop) {
  const BookOrbitHomeTiles& tiles = context.tiles;
  tiles.drawFitted(UI_10_FONT_ID, area.x + kPad, area.y + ORBITINK_UI_PX(7), title, area.width - 3 * kPad - kIconSize,
                   true);
  drawLucideIcon(context.renderer, icon, area.x + area.width - kPad - kIconSize, area.y + ORBITINK_UI_PX(7));
  if (value >= 0) {
    char number[12];
    snprintf(number, sizeof(number), "%ld", static_cast<long>(value));
    // A half-height link (OrbitInk heading, 0.1.0-beta.1 report) has no room for the big
    // figure between its title and its detail: the value takes the metric size on the line
    // above the detail, as "On the device" beside it does.
    const int detailTop = area.height - ORBITINK_UI_PX(26);
    if (detail != nullptr && valueTop + kBigValueBaseline + 3 > detailTop) {
      const GfxRenderer& renderer = context.renderer;
      const int baseline = area.y + detailTop - ORBITINK_UI_PX(6);
      const int x = area.x + kPad;
      renderer.drawText(UI_12_FONT_ID, x, baseline - renderer.getFontAscenderSize(UI_12_FONT_ID), number, true,
                        EpdFontFamily::BOLD);
      const int unitX = x + renderer.getTextWidth(UI_12_FONT_ID, number, EpdFontFamily::BOLD) + 5;
      if (unit != nullptr && renderer.getTextWidth(UI_10_FONT_ID, unit) <= area.x + area.width - kPad - unitX) {
        renderer.drawText(UI_10_FONT_ID, unitX, baseline - renderer.getFontAscenderSize(UI_10_FONT_ID), unit);
      }
    } else {
      tiles.drawBigValue(area, number, unit, valueTop);
    }
  }
  if (detail != nullptr) tiles.drawTileFooter(area, detail);
}

void drawLink(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at, const char* title,
              const freeink::Icon& icon, const int32_t value, const char* unit, const char* detail) {
  const Rect& tile = at.rect;
  if (at.size() == Size::S1x1) {
    char number[12] = "-";
    if (value >= 0) snprintf(number, sizeof(number), "%ld", static_cast<long>(value));
    return context.tiles.drawCell(tile, &icon, number, nullptr, title);
  }
  context.tiles.drawTileFrame(tile);
  const int valueTop = at.rows >= 2 ? tile.height / 2 - 34 : BookOrbitHomeTiles::kBigValueTop;
  drawLinkBody(context, tile, title, icon, value, unit, detail, valueTop);
}

}  // namespace BookOrbitHomeLinkTile
