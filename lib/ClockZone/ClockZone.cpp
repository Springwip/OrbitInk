#include "ClockZone.h"

namespace clockzone {
namespace {

constexpr Change NONE{0, 0, 0, 0};
// European Union: last Sunday of March 01:00 UTC to last Sunday of October 01:00 UTC.
constexpr Change EU_START_WET{3, 5, 0, 60};
constexpr Change EU_END_WET{10, 5, 0, 120};
constexpr Change EU_START_CET{3, 5, 0, 120};
constexpr Change EU_END_CET{10, 5, 0, 180};
constexpr Change EU_START_EET{3, 5, 0, 180};
constexpr Change EU_END_EET{10, 5, 0, 240};
// United States and Canada: second Sunday of March to first Sunday of November, 02:00 local.
constexpr Change US_START{3, 2, 0, 120};
constexpr Change US_END{11, 1, 0, 120};
// South-east Australia: first Sunday of October 02:00 to first Sunday of April 03:00.
constexpr Change AU_START{10, 1, 0, 120};
constexpr Change AU_END{4, 1, 0, 180};
// New Zealand: last Sunday of September 02:00 to first Sunday of April 03:00.
constexpr Change NZ_START{9, 5, 0, 120};
constexpr Change NZ_END{4, 1, 0, 180};

constexpr Zone fixed(const int minutes) {
  return Zone{static_cast<int16_t>(minutes), static_cast<int16_t>(minutes), NONE, NONE};
}

// Same order as the Settings list (SettingsList.cpp, the time zone names). Index 0 is MANUAL.
constexpr Zone ZONES[ZONE_COUNT] = {
    fixed(0),                                  // 0 manual (unused)
    fixed(0),                                  // 1 UTC
    Zone{0, 60, EU_START_WET, EU_END_WET},     // 2 Western Europe (London, Lisbon)
    Zone{60, 120, EU_START_CET, EU_END_CET},   // 3 Central Europe (Paris, Zurich, Berlin)
    Zone{120, 180, EU_START_EET, EU_END_EET},  // 4 Eastern Europe (Athens, Helsinki, Kyiv)
    fixed(180),                                // 5 Moscow, Istanbul
    fixed(240),                                // 6 Dubai
    fixed(330),                                // 7 India
    fixed(480),                                // 8 China, Singapore
    fixed(540),                                // 9 Japan, Korea
    Zone{600, 660, AU_START, AU_END},          // 10 Sydney, Melbourne
    fixed(600),                                // 11 Brisbane
    Zone{720, 780, NZ_START, NZ_END},          // 12 Auckland
    fixed(-600),                               // 13 Hawaii
    Zone{-540, -480, US_START, US_END},        // 14 Alaska
    Zone{-480, -420, US_START, US_END},        // 15 Pacific (Los Angeles)
    Zone{-420, -360, US_START, US_END},        // 16 Mountain (Denver)
    fixed(-420),                               // 17 Arizona; British Columbia since 2026-03-09
    Zone{-360, -300, US_START, US_END},        // 18 Central (Chicago)
    Zone{-300, -240, US_START, US_END},        // 19 Eastern (New York, Toronto, Montreal)
    Zone{-240, -180, US_START, US_END},        // 20 Atlantic (Halifax)
    fixed(-180),                               // 21 Sao Paulo, Buenos Aires
};

// Guess order: the zones a fixed offset most likely stood for, Europe first.
constexpr uint8_t GUESS_ORDER[] = {3, 2, 4, 19, 18, 16, 15, 14, 20, 10, 12, 5, 6, 7, 8, 9, 11, 13, 17, 21};

int64_t floorDiv(const int64_t a, const int64_t b) { return a / b - ((a % b != 0) && ((a < 0) != (b < 0))); }

int civilYear(const int64_t days) {
  // Inverse of daysFromCivil (H. Hinnant), year only.
  const int64_t z = days + 719468;
  const int64_t era = floorDiv(z, 146097);
  const int64_t doe = z - era * 146097;
  const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int64_t mp = (5 * doy + 2) / 153;
  const int64_t month = mp < 10 ? mp + 3 : mp - 9;
  return static_cast<int>(yoe + era * 400 + (month <= 2 ? 1 : 0));
}

unsigned daysInMonth(const int year, const unsigned month) {
  static constexpr uint8_t DAYS[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  return month == 2 && leap ? 29u : DAYS[month - 1];
}

}  // namespace

int64_t daysFromCivil(int year, const unsigned month, const unsigned day) {
  year -= month <= 2 ? 1 : 0;
  const int64_t era = floorDiv(year, 400);
  const int64_t yoe = year - era * 400;
  const int64_t doy = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
  const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

int64_t changeUtc(const Change& change, const int year, const int offsetBeforeMinutes) {
  const int64_t first = daysFromCivil(year, change.month, 1);
  // 1970-01-01 was a Thursday (4).
  const int firstWeekday = static_cast<int>(((first % 7) + 11) % 7);
  int day = 1 + (change.weekday - firstWeekday + 7) % 7 + 7 * (change.week - 1);
  while (day > static_cast<int>(daysInMonth(year, change.month))) day -= 7;  // week 5 = last
  const int64_t localSeconds = (first + day - 1) * 86400 + static_cast<int64_t>(change.minute) * 60;
  return localSeconds - static_cast<int64_t>(offsetBeforeMinutes) * 60;
}

const Zone* zone(const uint8_t index) { return index == MANUAL || index >= ZONE_COUNT ? nullptr : &ZONES[index]; }

bool observesSummerTime(const Zone& zone) { return zone.summerMinutes != zone.standardMinutes; }

bool isSummerTime(const Zone& zone, const int64_t utcSeconds) {
  if (!observesSummerTime(zone)) return false;
  const int year = civilYear(floorDiv(utcSeconds + static_cast<int64_t>(zone.standardMinutes) * 60, 86400));
  const int64_t start = changeUtc(zone.summerStart, year, zone.standardMinutes);
  const int64_t end = changeUtc(zone.summerEnd, year, zone.summerMinutes);
  // Southern hemisphere: summer time spans the new year.
  return start < end ? utcSeconds >= start && utcSeconds < end : utcSeconds >= start || utcSeconds < end;
}

int offsetMinutesAt(const Zone& zone, const int64_t utcSeconds) {
  return isSummerTime(zone, utcSeconds) ? zone.summerMinutes : zone.standardMinutes;
}

uint8_t offsetQAt(const uint8_t index, const uint8_t manualQ, const int64_t utcSeconds) {
  const Zone* rule = zone(index);
  if (!rule) return manualQ;
  return static_cast<uint8_t>(48 + offsetMinutesAt(*rule, utcSeconds) / 15);
}

uint8_t guessFromOffsetQ(const uint8_t offsetQ, const int64_t utcSeconds) {
  if (offsetQ == 48 || offsetQ > 104) return MANUAL;
  const int minutes = (static_cast<int>(offsetQ) - 48) * 15;
  for (const uint8_t index : GUESS_ORDER) {
    if (offsetMinutesAt(ZONES[index], utcSeconds) == minutes) return index;
  }
  return guessFromOffsetQ(offsetQ);
}

uint8_t guessFromOffsetQ(const uint8_t offsetQ) {
  if (offsetQ == 48 || offsetQ > 104) return MANUAL;
  const int minutes = (static_cast<int>(offsetQ) - 48) * 15;
  for (const uint8_t index : GUESS_ORDER) {
    const Zone& candidate = ZONES[index];
    if (candidate.standardMinutes == minutes || candidate.summerMinutes == minutes) return index;
  }
  return MANUAL;
}

}  // namespace clockzone
