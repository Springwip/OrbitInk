#pragma once

#include "components/themes/BaseTheme.h"

class GfxRenderer;
class MappedInputManager;

// R3 11-firmware "Updates": the installed version (a tap opens its release notes) and the
// update channel as rows, then
// Check for update and Previous version (other OTA slot), or, after a
// failed check or install, the failure and Retry check. Drawn by Settings (R3 About) and by
// the online update screen's failure state.
namespace UpdatesR3 {
enum class Hit { None, Back, Installed, Channel, Check, SdInstall, Rollback, Retry };

bool applies(const GfxRenderer& renderer, const MappedInputManager& mappedInput);
// `error` is the failure text, or nullptr for the normal screen; `focus` is the entry the
// physical buttons stand on (None: no focus shown).
void draw(const GfxRenderer& renderer, const char* channel, const char* error, Hit focus = Hit::None);
Hit hitTest(const GfxRenderer& renderer, int x, int y, bool error);
}  // namespace UpdatesR3
