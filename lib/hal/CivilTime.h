#pragma once
#include <cstdint>

// Seconds since 1970-01-01 00:00 UTC for a Gregorian date and time read from the RTC chip
// (Howard Hinnant's days_from_civil). Header-only so the native tests check the same code
// as HalClock::utcEpoch, which only forwards here. Years from 0 on.
inline int64_t civilUtcEpoch(const uint16_t year, const uint8_t month, const uint8_t day, const uint8_t hour,
                             const uint8_t minute, const uint8_t second) {
  const int y = year - (month <= 2);
  const int era = y / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const int64_t days = era * 146097LL + doe - 719468;
  return days * 86400 + hour * 3600 + minute * 60 + second;
}
