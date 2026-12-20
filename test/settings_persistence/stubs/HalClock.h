#pragma once
#include <cstdint>
class HalClock {
 public:
  bool isAvailable() const { return false; }
  bool canDisplayTime() const { return true; }
  bool getDateTime(uint16_t&, uint8_t&, uint8_t&, uint8_t&, uint8_t&) const { return false; }
};
inline HalClock halClock;
