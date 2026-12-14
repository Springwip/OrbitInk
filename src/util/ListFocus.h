#pragma once

#include <cstdint>

#include "InputFocus.h"
#include "MappedInputManager.h"

// The focus ring of a list screen on a touch device (OrbitInk charter): a list opened with a
// finger shows no ring, the first button press only shows it, and the next touch hides it again.
// That first press must not act: a Confirm with no visible ring would open a row the reader
// cannot see. Screens opened with the buttons show the ring at once, and a device without
// touch always shows it.
//
//   onEnter():  focus.enter(mappedInput);
//   loop():     after Back, before Confirm and the navigation buttons:
//               bool repaint = false;
//               const bool stop = focus.update(mappedInput, repaint);
//               if (repaint) requestUpdate();
//               if (stop) return;
//   render():   props.selectedIndex = focus.index(selected);
class ListFocus {
 public:
  void enter(const MappedInputManager& input) { shown = InputFocus::focusVisible(input.hasTouchHardware()); }
  bool isShown() const { return shown; }
  int16_t index(const int selected) const { return shown ? static_cast<int16_t>(selected) : int16_t{-1}; }
  // A row chosen with a finger keeps no ring; a screen that moves the selection itself (a
  // search, a restored position) can call show() so the reader sees where it went.
  void show() { shown = true; }

  // Returns true when the frame stops here: a navigation or Confirm button held or released
  // while the ring was hidden only shows it. Sets repaint when the ring appeared or a touch
  // hid it.
  bool update(const MappedInputManager& input, bool& repaint) { return step(input, shown, repaint); }

  // The same rule for a screen that keeps its own flag (the BookOrbit catalog shares one
  // between its root and its lists).
  static bool step(const MappedInputManager& input, bool& shown, bool& repaint) {
    if (!input.hasTouchHardware()) return false;
    if (shown) {
      if (InputFocus::buttonsInUse()) return false;
      shown = false;
      repaint = true;
      return false;
    }
    bool held = false;
    bool released = false;
    // Physical edges: wasReleased(Confirm) would spend a release suppression that the
    // screen's own Confirm check must still see.
    for (const auto button : kRevealButtons) {
      held = held || input.isPhysicalPressed(button);
      released = released || input.hasInjectedRelease(button) || input.wasPhysicallyReleased(button);
    }
    if (released) {
      shown = true;
      repaint = true;
      return true;
    }
    return held;
  }

 private:
  static constexpr MappedInputManager::Button kRevealButtons[] = {
      MappedInputManager::Button::Confirm,    MappedInputManager::Button::Up,    MappedInputManager::Button::Down,
      MappedInputManager::Button::Left,       MappedInputManager::Button::Right, MappedInputManager::Button::PageBack,
      MappedInputManager::Button::PageForward};
  bool shown = true;
};
