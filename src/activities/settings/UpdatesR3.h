#pragma once

#include "components/themes/BaseTheme.h"

class GfxRenderer;
class MappedInputManager;

// The Update page: the installed version, then one row for each action (the channel, the online
// check, the install from the card, the release notes, the previous version in the other OTA
// slot); or, after a failed check or install, the failure and Retry. Drawn by Settings and by
// the online update screen's failure state.
namespace UpdatesR3 {
enum class Hit { None, Back, Notes, Channel, Check, SdInstall, Rollback, Retry };

// The rows, top to bottom, which the physical buttons walk too.
#if ORBITINK_UI_DENSITY_HIGH
constexpr Hit kEntries[] = {Hit::Check, Hit::Channel, Hit::SdInstall, Hit::Notes, Hit::Rollback};
#else
constexpr Hit kEntries[] = {Hit::Channel, Hit::Check, Hit::SdInstall, Hit::Notes, Hit::Rollback};
#endif
constexpr int kEntryCount = sizeof(kEntries) / sizeof(kEntries[0]);

bool applies(const GfxRenderer& renderer, const MappedInputManager& mappedInput);
// `error` is the failure text, or nullptr for the normal screen; `focus` is the entry the
// physical buttons stand on (None: no focus shown).
void draw(const GfxRenderer& renderer, const char* channel, const char* error, Hit focus = Hit::None);
Hit hitTest(const GfxRenderer& renderer, int x, int y, bool error);
}  // namespace UpdatesR3
