#pragma once

#include <cstddef>
#include <cstdint>

// Time zones with their daylight-saving rules, so the clock changes hour by itself twice a
// year (beta.3 n° 7). Pure arithmetic on UTC seconds: no TZ environment variable, no tzset(),
// the same results on the device, the simulator and the native tests.
//
// Offsets are in minutes east of UTC. The app stores them as quarter hours biased by 48
// (SETTINGS.clockUtcOffsetQ: 48 = UTC); offsetQAt() returns that form.
namespace clockzone {

// One daylight-saving change: the `week`-th `weekday` (0 = Sunday) of `month` (1-12), week 5
// meaning the last one, at `minute` minutes after midnight local time (standard time for the
// start of summer time, summer time for its end), as in POSIX TZ "Mm.w.d/time".
struct Change {
  uint8_t month;
  uint8_t week;
  uint8_t weekday;
  int16_t minute;
};

struct Zone {
  int16_t standardMinutes;
  int16_t summerMinutes;  // equal to standardMinutes when the zone keeps one time all year
  Change summerStart;
  Change summerEnd;
};

// Index 0 is "manual": the fixed offset the user typed, no zone rule.
inline constexpr uint8_t MANUAL = 0;
inline constexpr uint8_t UTC_ZONE = 1;
// Order shown in Settings; the setting stores the index, so entries are only ever added at the end.
inline constexpr uint8_t ZONE_COUNT = 22;

// nullptr for MANUAL or an index out of range.
const Zone* zone(uint8_t index);

bool observesSummerTime(const Zone& zone);
bool isSummerTime(const Zone& zone, int64_t utcSeconds);
int offsetMinutesAt(const Zone& zone, int64_t utcSeconds);

// Biased quarter hours (48 = UTC) of zone `index` at `utcSeconds`; `manualQ` for MANUAL.
uint8_t offsetQAt(uint8_t index, uint8_t manualQ, int64_t utcSeconds);

// The zone an older firmware's fixed offset most likely meant, or MANUAL when none fits or
// the offset is UTC (also the factory default, so no guess). With a known date, a zone whose
// offset *in force at that date* is the saved one comes first (UTC+2 in winter is Eastern
// Europe, in summer Central Europe); without one, Central Europe first.
uint8_t guessFromOffsetQ(uint8_t offsetQ);
uint8_t guessFromOffsetQ(uint8_t offsetQ, int64_t utcSeconds);

// Days since 1970-01-01 of a proleptic Gregorian date (month 1-12).
int64_t daysFromCivil(int year, unsigned month, unsigned day);
// UTC seconds of a zone change in `year`, given the offset in force before it.
int64_t changeUtc(const Change& change, int year, int offsetBeforeMinutes);

}  // namespace clockzone
