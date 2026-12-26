#pragma once

#include <HalDisplay.h>

#include <cstdint>

// Menus follow the reader's refresh frequency: one complete refresh every so many new screens. A
// fast refresh does not drive white that stays white, so the screens shown before stay faintly
// visible until a complete one. A frame that only changes the current screen (focus, value,
// progress) does not count and is never flashed.
class MenuRefreshCadence {
 public:
  // Another activity is on screen: its next frame is a new screen, whatever its key.
  void activityChanged() { newScreen_ = true; }

  // A complete refresh cleaned the panel, or a book, with its own cadence, takes it over.
  void reset() { shown_ = 0; }

  // `screenKey` tells the pages of one activity apart, `frequency` is screens per complete refresh.
  HalDisplay::RefreshMode modeFor(const HalDisplay::RefreshMode asked, const uint32_t screenKey, const int frequency) {
    const bool newScreen = newScreen_ || screenKey != lastKey_;
    newScreen_ = false;
    lastKey_ = screenKey;
    if (asked != HalDisplay::FAST_REFRESH) {
      reset();
      return asked;
    }
    if (!newScreen || ++shown_ < frequency) return asked;
    reset();
    return HalDisplay::HALF_REFRESH;
  }

 private:
  int shown_ = 0;
  uint32_t lastKey_ = 0;
  bool newScreen_ = true;
};
