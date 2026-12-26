// The RTC chip's calendar date to a UTC epoch (HalClock::utcEpoch forwards to civilUtcEpoch).
// Beta.3 n° 17: leap days, the day after them, and 2100, which is not a leap year.
#include <gtest/gtest.h>

#include <ctime>

#include "ChipSyncAge.h"
#include "CivilTime.h"
#include "DaysFromCivil.h"

namespace {

// The host C library's answer, the independent reference.
int64_t hostEpoch(const int year, const int month, const int day, const int hour, const int minute, const int second) {
  std::tm t{};
  t.tm_year = year - 1900;
  t.tm_mon = month - 1;
  t.tm_mday = day;
  t.tm_hour = hour;
  t.tm_min = minute;
  t.tm_sec = second;
  return static_cast<int64_t>(timegm(&t));
}

}  // namespace

TEST(CivilUtcEpoch, KnownInstants) {
  EXPECT_EQ(civilUtcEpoch(1970, 1, 1, 0, 0, 0), 0);
  EXPECT_EQ(civilUtcEpoch(2000, 1, 1, 0, 0, 0), 946684800);
  EXPECT_EQ(civilUtcEpoch(2020, 1, 1, 0, 0, 0), 1577836800);
  EXPECT_EQ(civilUtcEpoch(2038, 1, 19, 3, 14, 7), 2147483647);
}

TEST(CivilUtcEpoch, LeapDayAndTheDayAfter) {
  EXPECT_EQ(civilUtcEpoch(2024, 2, 29, 0, 0, 0), 1709164800);
  EXPECT_EQ(civilUtcEpoch(2024, 3, 1, 0, 0, 0) - civilUtcEpoch(2024, 2, 29, 0, 0, 0), 86400);
  EXPECT_EQ(civilUtcEpoch(2028, 2, 29, 23, 59, 59) + 1, civilUtcEpoch(2028, 3, 1, 0, 0, 0));
  // 2000 is a leap year (divisible by 400).
  EXPECT_EQ(civilUtcEpoch(2000, 3, 1, 0, 0, 0) - civilUtcEpoch(2000, 2, 28, 0, 0, 0), 2 * 86400);
}

TEST(CivilUtcEpoch, TwentyOneHundredHasNoLeapDay) {
  EXPECT_EQ(civilUtcEpoch(2100, 3, 1, 0, 0, 0) - civilUtcEpoch(2100, 2, 28, 0, 0, 0), 86400);
  EXPECT_EQ(civilUtcEpoch(2100, 3, 1, 0, 0, 0), 4107542400);
  EXPECT_EQ(civilUtcEpoch(2101, 1, 1, 0, 0, 0) - civilUtcEpoch(2100, 1, 1, 0, 0, 0), 365LL * 86400);
}

TEST(CivilUtcEpoch, MatchesTheHostAndTheDayCountOfTheStatsQueue) {
  for (int year = 1970; year <= 2199; ++year) {
    for (int month = 1; month <= 12; ++month) {
      for (const int day : {1, 28}) {
        const int64_t expected = hostEpoch(year, month, day, 13, 7, 42);
        ASSERT_EQ(civilUtcEpoch(year, month, day, 13, 7, 42), expected) << year << "-" << month << "-" << day;
        ASSERT_EQ(static_cast<int64_t>(daysFromCivil(year, month, day)) * 86400 + 13 * 3600 + 7 * 60 + 42, expected);
      }
    }
    if ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0) {
      ASSERT_EQ(civilUtcEpoch(year, 2, 29, 0, 0, 0), hostEpoch(year, 2, 29, 0, 0, 0)) << year;
    }
  }
}

// Whether a BookOrbit sync may keep the RTC chip's time instead of asking NTP again.
namespace {
constexpr int64_t SYNCED = 1798000000;
constexpr int64_t SIX_HOURS = 6 * 60 * 60;
bool recentAfter(const int64_t age, const int64_t systemGap = 0) {
  return chipSyncIsRecent(SYNCED, SYNCED + age, SYNCED + age + systemGap, SIX_HOURS);
}
}  // namespace

TEST(ChipSyncIsRecent, UntilTheMaximumAge) {
  EXPECT_TRUE(recentAfter(0));
  EXPECT_TRUE(recentAfter(377));
  EXPECT_TRUE(recentAfter(SIX_HOURS - 1));
  EXPECT_FALSE(recentAfter(SIX_HOURS));
  EXPECT_FALSE(recentAfter(30LL * 86400));
}

TEST(ChipSyncIsRecent, NeverWithoutAStoredSync) {
  EXPECT_FALSE(chipSyncIsRecent(0, SYNCED, SYNCED, SIX_HOURS));
  EXPECT_FALSE(chipSyncIsRecent(0, 60, 60, SIX_HOURS));
}

TEST(ChipSyncIsRecent, NotAfterTheChipRestartedFromAnOlderDate) {
  EXPECT_TRUE(recentAfter(-1));  // the chip counts whole seconds
  EXPECT_FALSE(recentAfter(-3));
  EXPECT_FALSE(chipSyncIsRecent(SYNCED, 946684800, 946684800, SIX_HOURS));
}

TEST(ChipSyncIsRecent, NotWhenTheSystemClockDisagrees) {
  EXPECT_TRUE(recentAfter(600, 2));
  EXPECT_TRUE(recentAfter(600, -2));
  EXPECT_FALSE(recentAfter(600, 3));
  EXPECT_FALSE(recentAfter(600, -3));
  EXPECT_FALSE(recentAfter(600, 35 * 60));
}
