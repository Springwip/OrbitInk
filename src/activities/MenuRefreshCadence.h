#pragma once

#include <HalDisplay.h>

#include <algorithm>
#include <cstdint>

// Menus follow the reader's refresh frequency: one complete refresh every so many new screens. A
// fast refresh does not drive white that stays white, so the screens shown before stay faintly
// visible until a complete one. A frame that only changes the current screen (focus, value) does not
// count and is never flashed.
//
// The progress frames of a long task do count: after dozens of them on the EEGO A4, the black that
// none of them drives turned gray in patches. They follow the same setting, but no more often than
// every MIN_PROGRESS_FRAMES, or "every page" would flash the screen at each one.
class MenuRefreshCadence {
 public:
  static constexpr int MIN_PROGRESS_FRAMES = 10;  // about 20 s with ProgressFramePacer

  // Another activity is on screen: its next frame is a new screen, whatever its key.
  void activityChanged() { newScreen_ = true; }

  // A complete refresh cleaned the panel, or a book, with its own cadence, takes it over.
  void reset() { shown_ = 0; }

  HalDisplay::RefreshMode modeForProgress(const uint32_t screenKey, const int frequency) {
    newScreen_ = false;
    lastKey_ = screenKey;
    if (++shown_ < std::max(frequency, MIN_PROGRESS_FRAMES)) return HalDisplay::FAST_REFRESH;
    reset();
    return HalDisplay::HALF_REFRESH;
  }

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
