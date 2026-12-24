#pragma once

#include <Icon.h>

#include "GfxRenderer.h"
#include "components/themes/BaseTheme.h"

// The page mode's drawing: the stubbed screen is landscape, where a popup stays a dialog.
namespace OrbitInkUi {
inline void drawButton(const GfxRenderer&, const Rect&, const char*, bool, bool = false, const freeink::Icon* = nullptr,
                       bool = false) {}
}  // namespace OrbitInkUi
