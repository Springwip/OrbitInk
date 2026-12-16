#pragma once

#include <FreeInkUICore.h>

#include <array>
#include <cstdint>

// Touches that arrive while a FreeInkUI screen is being redrawn. The render task
// rebuilds the screen's interaction table then, so routing has to wait; before
// this queue, such a tap was simply lost (OPDS-1 / UI-1). Taps and releases are
// kept in order and routed one per loop pass once the redraw ends.
//
// Only after the screen's first frame: before it, the finger aimed at the
// previous screen, and replaying that tap here could press something the user
// never saw. Drags (held-only frames) are not queued: a slider follows the live
// finger, not a replay. Fixed storage, no allocation; main-loop only.
class RedrawTouchQueue {
 public:
  static constexpr uint8_t CAPACITY = 4;  // two whole taps

  // On activity entry (or whenever the screen is replaced by another one).
  void reset() {
    head = count = 0;
    framed = false;
  }

  // Call once per loop pass with the routing state and this frame's snapshot.
  // Returns true with the snapshot to route now: a queued one first, in order,
  // else the current frame. While a redraw runs (ready false), taps after the
  // first frame are queued and nothing is routed.
  bool next(const bool ready, const freeink::ui::InputSnapshot& current, freeink::ui::InputSnapshot& out) {
    const bool tap = current.touchPressed || current.touchReleased;
    if (!ready) {
      if (framed && tap) push(current);
      return false;
    }
    framed = true;
    if (count == 0) {
      out = current;
      return tap || current.touchHeld;
    }
    if (tap) push(current);
    out = events[head];
    head = static_cast<uint8_t>((head + 1) % CAPACITY);
    --count;
    return true;
  }

  uint8_t pending() const { return count; }

 private:
  void push(const freeink::ui::InputSnapshot& snapshot) {
    if (count == CAPACITY) {
      // Never replay half a gesture: a release without its press, or the other
      // way round, could activate the wrong control.
      head = count = 0;
      return;
    }
    events[(head + count) % CAPACITY] = snapshot;
    ++count;
  }

  std::array<freeink::ui::InputSnapshot, CAPACITY> events{};
  uint8_t head = 0;
  uint8_t count = 0;
  bool framed = false;
};
