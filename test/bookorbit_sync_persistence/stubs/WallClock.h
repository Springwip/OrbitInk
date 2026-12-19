#pragma once
#include <cstdint>
class WallClock {
 public:
  static bool now(uint32_t& epoch) {
    epoch = 0;
    return false;
  }
};
