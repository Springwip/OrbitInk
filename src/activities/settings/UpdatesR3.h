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
enum class Hit { None, Back, More, Installed, Channel, Check, SdInstall, Rollback, Retry };

bool applies(const GfxRenderer& renderer, const MappedInputManager& mappedInput);
// `error` is the failure text, or nullptr for the normal screen; `withMore` adds the header
// action that opens the full firmware list (SD card update, release notes, About).
void draw(const GfxRenderer& renderer, const char* channel, const char* error, bool withMore);
Hit hitTest(const GfxRenderer& renderer, int x, int y, bool error, bool withMore);
}  // namespace UpdatesR3
