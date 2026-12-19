#pragma once
#include <cstdint>
// The events of these tests carry exact (RTC) times: nothing to correct.
class WallClock {
 public:
  static constexpr uint32_t MIN_PLAUSIBLE_EPOCH = 1577836800u;
  static constexpr uint32_t MAX_PLAUSIBLE_EPOCH = 4102444800u;
  static bool now(uint32_t& epoch) {
    epoch = 0;
    return false;
  }
  static uint32_t era() { return 1; }
  static bool correctionForEvent(uint16_t, uint32_t, int64_t&) { return false; }
};
