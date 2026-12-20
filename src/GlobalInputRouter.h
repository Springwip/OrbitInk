#pragma once

#include "CrossPointSettings.h"
#include "util/ButtonShortcutController.h"

// Global input routing (GlobalInputRouter.cpp): what main.cpp's loop asks before an
// activity sees the input. The power button actions themselves are in GlobalActions.h.

// Chords and side-button shortcuts, fed by the loop and reset around sleep.
extern ButtonShortcutController buttonShortcutController;

// The configured action of a short or long power button press, IGNORE when none is due.
CrossPointSettings::SHORT_PWRBTN getPowerButtonAction();
// Shows or clears the Quick Lock badge after the lock state changed.
void notifyQuickLockChanged();
ButtonShortcutController::ChordAction configuredChordAction();
ButtonShortcutController::ChordAction configuredSideButtonChordAction();
// Runs a recognised chord or side-button shortcut; true when it consumed the input.
bool dispatchButtonShortcut(const ButtonShortcutController::Result& result);
// The Home key: unlocks Quick Lock, then runs its tap, double-tap and long-press actions.
bool handleX4ProHomeKeyQuickLockUnlock();
bool handleX4ProHomeKeyShortcuts();
