#pragma once

// Whether the user is steering with the physical buttons. Touch screens hide the
// keyboard-style focus ring until a button is pressed (a tap needs no ring), then show it
// until the next touch. MappedInputManager::update() records each frame's input; screens
// read focusVisible() instead of each keeping its own flag.
namespace InputFocus {
inline bool& buttonsInUse() {
  static bool inUse = false;
  return inUse;
}
// A device without touch always shows its focus.
inline bool focusVisible(const bool hasTouch) { return !hasTouch || buttonsInUse(); }
}  // namespace InputFocus
