#pragma once

#include "components/themes/BaseTheme.h"

class GfxRenderer;
class MappedInputManager;

// The Update page: the installed version, then one row for each action (the channel, the online
// check, the install from the card, the release notes, the previous version in the other OTA
// slot). Settings draws it alone; the online update screen adds a panel over the rows, which says
// where the check or the install is.
namespace UpdatesR3 {
enum class Hit { None, Back, Notes, Channel, Check, SdInstall, Rollback, Install };

// The rows, top to bottom, which the physical buttons walk too.
#if ORBITINK_UI_DENSITY_HIGH
constexpr Hit kEntries[] = {Hit::Check, Hit::Channel, Hit::SdInstall, Hit::Notes, Hit::Rollback};
#else
constexpr Hit kEntries[] = {Hit::Channel, Hit::Check, Hit::SdInstall, Hit::Notes, Hit::Rollback};
#endif
constexpr int kEntryCount = sizeof(kEntries) / sizeof(kEntries[0]);

bool applies(const GfxRenderer& renderer, const MappedInputManager& mappedInput);
// What the online update has to say. A panel with a `permille` is at work: it shows a bar in place
// of its actions, and `note` under it. `offer` adds the release notes and the install.
struct Panel {
  const char* title = "";
  const char* text = nullptr;
  int permille = -1;
  bool offer = false;
  const char* note = nullptr;
};
// `focus` is the entry the physical buttons stand on (None: no focus shown). Without `rows` only
// the version and the panel are drawn: nothing else can be done meanwhile.
void draw(const GfxRenderer& renderer, const char* channel, const Panel* panel = nullptr, Hit focus = Hit::None,
          bool rows = true);
// The end of an update, online or from the card: the start screen's drawing, as a restart follows.
void drawFinished(const GfxRenderer& renderer);
Hit hitTest(const GfxRenderer& renderer, int x, int y, const Panel* panel = nullptr);
}  // namespace UpdatesR3
