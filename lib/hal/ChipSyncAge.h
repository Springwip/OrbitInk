#pragma once
#include <cstdint>

// How far the system clock and the RTC chip may differ and still count as the same time:
// both are read in whole seconds, and an NTP sync found the chip up to 1 s off (A4 logs).
constexpr int64_t CHIP_CLOCK_TOLERANCE_SECS = 2;

// Whether the RTC chip still holds the time NTP gave it at `syncedEpoch` (0: never), less than
// `maxAgeSecs` ago. The chip counts through sleep and restarts, so its own reading gives the
// age. A chip that restarted from an older date, or that disagrees with the system clock, is
// not trusted: the caller asks NTP. Header-only so the native tests check the same code.
inline bool chipSyncIsRecent(const int64_t syncedEpoch, const int64_t chipEpoch, const int64_t systemEpoch,
                             const int64_t maxAgeSecs) {
  if (syncedEpoch <= 0) return false;
  const int64_t age = chipEpoch - syncedEpoch;
  if (age < -CHIP_CLOCK_TOLERANCE_SECS || age >= maxAgeSecs) return false;
  const int64_t gap = systemEpoch - chipEpoch;
  return gap >= -CHIP_CLOCK_TOLERANCE_SECS && gap <= CHIP_CLOCK_TOLERANCE_SECS;
}
