#pragma once

#include <cstddef>
#include <cstdint>

#include "activities/ScreenTransitionRefresh.h"
#include "components/themes/BaseTheme.h"

class GfxRenderer;
class MappedInputManager;

// The page of a running download, the same for the BookOrbit catalog, OPDS, the fonts, the
// dictionaries, the languages and the hyphenation packs: the state, what is fetched, the figures
// and Cancel. The A4 has a bar over the figures, the 4 Plus a grey band like its BookOrbit tab.
// Only where MenuPage::applies(); elsewhere each screen keeps its own drawing.
namespace DownloadPage {
struct Content {
  const char* heading = "";
  const char* state = "";
  const char* name = "";  // empty while the list loads
  uint64_t done = 0;
  uint64_t total = 0;  // 0: unknown, no percentage and no bar
  const char* detail = "";
};

Rect cancelRect(const GfxRenderer& renderer);
// The 4 Plus band; a stopped catalog download uses it too.
Rect band(const GfxRenderer& renderer);

// The status band, the heading and the download, without refreshing the screen.
void draw(const GfxRenderer& renderer, const Content& content);
// Shows a drawn page that reports a long task, with the refresh of OptionPopup::processTaskRender().
void presentTask(const GfxRenderer& renderer, ScreenTransitionRefresh& transition, uint8_t screenState, bool busy);

// Whether Cancel or the heading's back arrow was tapped.
bool cancelTapped(const MappedInputManager& input, const GfxRenderer& renderer);

// "48,3 Mo", and "21,0 / 48,3 Mo" in the unit of the total, in the interface language.
void sizeText(uint64_t bytes, char* out, size_t size);
void sizesText(uint64_t done, uint64_t total, char* out, size_t size);
}  // namespace DownloadPage
