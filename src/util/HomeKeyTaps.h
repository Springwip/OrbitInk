#pragma once

#include <cstdint>

// Tells one tap of the Home key from two. A single tap waits for the second one only while that
// one can still begin: its touch, not its release, ends the wait.
class HomeKeyTaps {
 public:
  enum class Tap : uint8_t { None, Single, Double };

  // From the release of the first tap to the touch of the second.
  static constexpr uint32_t SECOND_TAP_MS = 200;
  // A second touch that never becomes a tap (the finger slid away) gives the first one back.
  static constexpr uint32_t SECOND_RELEASE_MS = 900;

  // Once per input frame. `pressed` and `tapped` are the edges of that frame.
  Tap update(const bool pressed, const bool tapped, const uint32_t now) {
    if (!pending_) {
      if (tapped) start(now);
      return Tap::None;
    }
    if (tapped) {
      // The main loop may have been busy: a tap that is seen this late is another one.
      const bool second = secondDown_ || now - at_ <= SECOND_TAP_MS + 100;
      if (second) {
        pending_ = false;
        return Tap::Double;
      }
      start(now);
      return Tap::Single;
    }
    if (pressed && !secondDown_ && now - at_ <= SECOND_TAP_MS) {
      secondDown_ = true;
      at_ = now;
    }
    if (now - at_ <= (secondDown_ ? SECOND_RELEASE_MS : SECOND_TAP_MS)) return Tap::None;
    pending_ = false;
    return Tap::Single;
  }

  bool pending() const { return pending_; }
  // Forgets the tap that waits; true when there was one.
  bool cancel() {
    const bool was = pending_;
    pending_ = false;
    return was;
  }

 private:
  void start(const uint32_t now) {
    pending_ = true;
    secondDown_ = false;
    at_ = now;
  }

  uint32_t at_ = 0;
  bool pending_ = false;
  bool secondDown_ = false;
};
