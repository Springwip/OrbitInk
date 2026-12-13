#pragma once

#include <cstdint>

#include "components/themes/BaseTheme.h"

class GfxRenderer;

// The OrbitInk main navigation (R3 components.md): Home, Library, BookOrbit and Settings along
// the bottom, never in the reader. With Swap Library/Files the Library tab is Files and opens
// the file browser (ActivityManager::goToLibraryTab), and the Library becomes a nested screen without
// the bar; `current` Count marks no tab. Statistics opens from the Home
// metric cards. One shared drawing for every top-level screen; each screen maps a tap on cell(i) to its navigation.
namespace OrbitNavBar {
enum class Destination : uint8_t { Home = 0, Library, Catalog, Settings, Count };

// The rule's y: A4 688, Metalio 1117 (the bottom 80 reference px).
int top(const GfxRenderer& renderer);
// The touch rectangle of destination `index`: 126 x 80 reference px, within the margins.
Rect cell(const GfxRenderer& renderer, int index);
void draw(const GfxRenderer& renderer, Destination current);
}  // namespace OrbitNavBar
