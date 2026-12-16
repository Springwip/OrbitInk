#pragma once

#include <cstdint>

// A look at the touch controller, without taking anything from the input state:
// is a finger on the panel right now? For optional work that blocks the main loop
// (a BookOrbit cover download) and must stop as soon as the user touches the
// screen. GT911 boards get this from their IRQ (InputWake::hasPendingEdge()), but
// the EEGO A4 GSLX680 has no IRQ line and the Metalio 4 Plus FT6336U pulses its
// own only while InputManager polls, so the probe reads the controller's contact
// register over I2C instead (beta.3 n° 11).
//
// Pure decoding and pacing here (natively tested); the I2C read lives in
// HalGPIO::touchContactNow().
namespace TouchContactProbe {

// Which register says "finger down", per controller family.
enum class Kind : uint8_t {
  None,        // no touch, or a controller this probe does not know: never reports contact
  GslData,     // GSLX680: data register 0x80, byte 0 = finger count
  FocalStatus  // FT5x06 / FT6336U / CST816S: register 0x02 TD_STATUS, then XH (event in bits 7-6)
};

constexpr uint8_t registerFor(const Kind kind) {
  return kind == Kind::GslData ? 0x80 : kind == Kind::FocalStatus ? 0x02 : 0;
}
constexpr uint8_t BYTES = 2;

// True when the bytes read at registerFor(kind) report a finger on the panel.
// Out-of-range counts (0xFF from a controller still booting, noise) are not a
// contact: a false stop only delays a cover, but must not happen on every read.
constexpr bool contactIn(const Kind kind, const uint8_t (&data)[BYTES]) {
  if (kind == Kind::GslData) return data[0] >= 1 && data[0] <= 10;
  if (kind == Kind::FocalStatus) {
    const uint8_t fingers = data[0] & 0x0F;
    const bool liftUp = (data[1] >> 6) == 1;  // the release frame still counts the finger
    return fingers >= 1 && fingers <= 5 && !liftUp;
  }
  return false;
}

// One I2C read per INTERVAL_MS at most, whatever the caller's pace: a download
// asks between every chunk, and the bus is shared with the battery gauge.
class Pacer {
 public:
  static constexpr uint32_t INTERVAL_MS = 20;

  // True when a new read is due at `now` (then remember() its result).
  bool due(const uint32_t now) const {
    return !read_ || static_cast<int32_t>(now - lastReadAt_) >= static_cast<int32_t>(INTERVAL_MS);
  }
  void remember(const uint32_t now, const bool contact) {
    read_ = true;
    lastReadAt_ = now;
    contact_ = contact;
  }
  bool last() const { return contact_; }

 private:
  bool read_ = false;
  bool contact_ = false;
  uint32_t lastReadAt_ = 0;
};

}  // namespace TouchContactProbe
