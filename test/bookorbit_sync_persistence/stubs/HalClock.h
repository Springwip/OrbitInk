#pragma once
#include <cstdint>
// No RTC chip: the queue falls back to WallClock, which these tests never reach.
class HalClock {
 public:
  bool isAvailable() const { return false; }
  bool getDateTime(uint16_t&, uint8_t&, uint8_t&, uint8_t&, uint8_t&) const { return false; }
  bool getReadingDateTime(uint16_t&, uint8_t&, uint8_t&, uint8_t&, uint8_t&, uint8_t&) const { return false; }
};
inline HalClock halClock;
