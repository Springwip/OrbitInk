#pragma once

#include <cstdint>
#include <cstdio>  // the real HalClock.h brings snprintf to ReadingStatsUtils.cpp

// Only what ReadingStatsUtils and ReadingDailyMinutes ask of the clock. Starts as a board
// without a clock chip: getDateTime fails while the system clock is set. A test can set a
// chip time (chipSet) to fix "now" instead of reading the host's clock.
class HalClock {
 public:
  bool getDateTime(uint16_t& y, uint8_t& mo, uint8_t& d, uint8_t& h, uint8_t& mi) const {
    if (!chipSet) return false;
    y = chipYear;
    mo = chipMonth;
    d = chipDay;
    h = chipHour;
    mi = chipMinute;
    return true;
  }
  bool hasCurrentTime() const { return systemClockSet; }
  bool getReadingDateTime(uint16_t&, uint8_t&, uint8_t&, uint8_t&, uint8_t&, uint8_t&) const { return false; }
  bool systemClockSet = true;
  bool chipSet = false;
  uint16_t chipYear = 0;
  uint8_t chipMonth = 0, chipDay = 0, chipHour = 0, chipMinute = 0;
};

inline HalClock halClock;
