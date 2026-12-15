#include <ClockZone.h>
#include <gtest/gtest.h>

#include <ctime>

namespace {

// UTC seconds of a calendar date and time, computed with the library's own day count; the
// first test checks that count against timegm.
int64_t utc(const int year, const unsigned month, const unsigned day, const int hour, const int minute = 0) {
  return clockzone::daysFromCivil(year, month, day) * 86400 + hour * 3600 + minute * 60;
}

int offsetAt(const uint8_t index, const int64_t when) {
  return (static_cast<int>(clockzone::offsetQAt(index, 48, when)) - 48) * 15;
}

constexpr uint8_t WESTERN_EUROPE = 2;
constexpr uint8_t CENTRAL_EUROPE = 3;
constexpr uint8_t EASTERN_EUROPE = 4;
constexpr uint8_t INDIA = 7;
constexpr uint8_t SYDNEY = 10;
constexpr uint8_t AUCKLAND = 12;
constexpr uint8_t US_EASTERN = 19;
constexpr uint8_t US_PACIFIC = 15;

TEST(ClockZone, DayCountMatchesTimegm) {
  for (const int year : {1970, 1999, 2000, 2024, 2026, 2038, 2100}) {
    for (const unsigned month : {1u, 2u, 3u, 10u, 12u}) {
      std::tm tm{};
      tm.tm_year = year - 1900;
      tm.tm_mon = static_cast<int>(month) - 1;
      tm.tm_mday = 28;
      EXPECT_EQ(utc(year, month, 28, 0), static_cast<int64_t>(timegm(&tm))) << year << "-" << month;
    }
  }
}

// Europe changes at 01:00 UTC on the last Sunday of March and of October, in every zone.
TEST(ClockZone, CentralEuropeChangesOnTheLastSundays2026) {
  EXPECT_EQ(offsetAt(CENTRAL_EUROPE, utc(2026, 3, 29, 0, 59)), 60);
  EXPECT_EQ(offsetAt(CENTRAL_EUROPE, utc(2026, 3, 29, 1, 0)), 120);
  EXPECT_EQ(offsetAt(CENTRAL_EUROPE, utc(2026, 10, 25, 0, 59)), 120);
  EXPECT_EQ(offsetAt(CENTRAL_EUROPE, utc(2026, 10, 25, 1, 0)), 60);
  EXPECT_EQ(offsetAt(CENTRAL_EUROPE, utc(2026, 12, 15, 9, 0)), 60);
  EXPECT_EQ(offsetAt(CENTRAL_EUROPE, utc(2026, 7, 1, 12, 0)), 120);
  // 2027: 28 March and 31 October.
  EXPECT_EQ(offsetAt(CENTRAL_EUROPE, utc(2027, 3, 28, 0, 59)), 60);
  EXPECT_EQ(offsetAt(CENTRAL_EUROPE, utc(2027, 3, 28, 1, 0)), 120);
  EXPECT_EQ(offsetAt(CENTRAL_EUROPE, utc(2027, 10, 31, 1, 0)), 60);
  EXPECT_EQ(offsetAt(WESTERN_EUROPE, utc(2026, 3, 29, 1, 0)), 60);
  EXPECT_EQ(offsetAt(WESTERN_EUROPE, utc(2026, 3, 29, 0, 59)), 0);
  EXPECT_EQ(offsetAt(EASTERN_EUROPE, utc(2026, 10, 25, 0, 59)), 180);
  EXPECT_EQ(offsetAt(EASTERN_EUROPE, utc(2026, 10, 25, 1, 0)), 120);
}

// United States: second Sunday of March and first Sunday of November, 02:00 local.
TEST(ClockZone, UnitedStatesChangeAtTwoLocal) {
  // 8 March 2026 02:00 EST = 07:00 UTC; 1 November 2026 02:00 EDT = 06:00 UTC.
  EXPECT_EQ(offsetAt(US_EASTERN, utc(2026, 3, 8, 6, 59)), -300);
  EXPECT_EQ(offsetAt(US_EASTERN, utc(2026, 3, 8, 7, 0)), -240);
  EXPECT_EQ(offsetAt(US_EASTERN, utc(2026, 11, 1, 5, 59)), -240);
  EXPECT_EQ(offsetAt(US_EASTERN, utc(2026, 11, 1, 6, 0)), -300);
  EXPECT_EQ(offsetAt(US_PACIFIC, utc(2026, 3, 8, 10, 0)), -420);
  EXPECT_EQ(offsetAt(US_PACIFIC, utc(2026, 3, 8, 9, 59)), -480);
}

// Southern hemisphere: summer time spans the new year.
TEST(ClockZone, SouthernHemisphereSummerSpansNewYear) {
  // Sydney: ends 5 April 2026 03:00 AEDT (16:00 UTC on the 4th), starts 4 October 2026 02:00 AEST (16:00 UTC on the
  // 3rd).
  EXPECT_EQ(offsetAt(SYDNEY, utc(2026, 1, 1, 0, 0)), 660);
  EXPECT_EQ(offsetAt(SYDNEY, utc(2026, 4, 4, 15, 59)), 660);
  EXPECT_EQ(offsetAt(SYDNEY, utc(2026, 4, 4, 16, 0)), 600);
  EXPECT_EQ(offsetAt(SYDNEY, utc(2026, 10, 3, 15, 59)), 600);
  EXPECT_EQ(offsetAt(SYDNEY, utc(2026, 10, 3, 16, 0)), 660);
  EXPECT_EQ(offsetAt(SYDNEY, utc(2026, 12, 31, 14, 0)), 660);  // already 1 January locally
  // Auckland: starts 27 September 2026 02:00 NZST (14:00 UTC on the 26th).
  EXPECT_EQ(offsetAt(AUCKLAND, utc(2026, 9, 26, 13, 59)), 720);
  EXPECT_EQ(offsetAt(AUCKLAND, utc(2026, 9, 26, 14, 0)), 780);
}

TEST(ClockZone, FixedZonesAndManual) {
  EXPECT_EQ(offsetAt(INDIA, utc(2026, 7, 1, 0)), 330);
  EXPECT_EQ(offsetAt(clockzone::UTC_ZONE, utc(2026, 7, 1, 0)), 0);
  EXPECT_EQ(clockzone::offsetQAt(clockzone::MANUAL, 52, utc(2026, 7, 1, 0)), 52);
  EXPECT_EQ(clockzone::offsetQAt(clockzone::ZONE_COUNT, 60, utc(2026, 7, 1, 0)), 60);
  EXPECT_EQ(clockzone::zone(clockzone::MANUAL), nullptr);
}

// An older firmware's fixed offset: +1 and +2 are Central Europe (winter and summer time),
// UTC (the factory default) and unknown offsets stay manual.
TEST(ClockZone, GuessFromAnOlderFixedOffset) {
  EXPECT_EQ(clockzone::guessFromOffsetQ(52), CENTRAL_EUROPE);
  EXPECT_EQ(clockzone::guessFromOffsetQ(56), CENTRAL_EUROPE);
  EXPECT_EQ(clockzone::guessFromOffsetQ(60), EASTERN_EUROPE);
  EXPECT_EQ(clockzone::guessFromOffsetQ(48), clockzone::MANUAL);
  EXPECT_EQ(clockzone::guessFromOffsetQ(48 - 20), US_EASTERN);  // UTC-5
  EXPECT_EQ(clockzone::guessFromOffsetQ(48 + 22), INDIA);       // UTC+5:30
  EXPECT_EQ(clockzone::guessFromOffsetQ(48 + 1), clockzone::MANUAL);
  EXPECT_EQ(clockzone::guessFromOffsetQ(200), clockzone::MANUAL);
}

// With the date known, the offset in force decides: UTC+2 saved in winter is Eastern Europe,
// in summer Central Europe; UTC+1 in summer is Western Europe, in winter Central Europe.
TEST(ClockZone, GuessUsesTheOffsetInForceWhenTheDateIsKnown) {
  const int64_t winter = utc(2026, 12, 15, 9);
  const int64_t summer = utc(2026, 7, 1, 9);
  EXPECT_EQ(clockzone::guessFromOffsetQ(56, winter), EASTERN_EUROPE);
  EXPECT_EQ(clockzone::guessFromOffsetQ(56, summer), CENTRAL_EUROPE);
  EXPECT_EQ(clockzone::guessFromOffsetQ(52, summer), WESTERN_EUROPE);
  EXPECT_EQ(clockzone::guessFromOffsetQ(52, winter), CENTRAL_EUROPE);
  EXPECT_EQ(clockzone::guessFromOffsetQ(48, winter), clockzone::MANUAL);
  EXPECT_EQ(clockzone::guessFromOffsetQ(48 - 16, winter), 20);      // UTC-4 in winter: Atlantic
  EXPECT_EQ(clockzone::guessFromOffsetQ(48 + 44, summer), SYDNEY);  // UTC+11 in July: none in force, rule match
}

// Every zone's offset stays in the setting's range (UTC-12 to UTC+14) all year.
TEST(ClockZone, EveryZoneStaysInTheSettingRange) {
  for (uint8_t index = 1; index < clockzone::ZONE_COUNT; ++index) {
    for (int day = 0; day < 366; day += 3) {
      const uint8_t q = clockzone::offsetQAt(index, 48, utc(2026, 1, 1, 12) + day * 86400LL);
      EXPECT_LE(q, 104) << int(index);
    }
  }
}

}  // namespace
