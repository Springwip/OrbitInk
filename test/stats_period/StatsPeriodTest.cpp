#include <gtest/gtest.h>

#include "StatsPeriod.h"

TEST(StatsPeriod, NoDayIsHighlightedWithoutADate) {
  EXPECT_EQ(StatsPeriod::highlightedDay(false, 6), -1);
  EXPECT_EQ(StatsPeriod::highlightedDay(false, 0), -1);
  EXPECT_EQ(StatsPeriod::highlightedDay(true, 0), 0);
  EXPECT_EQ(StatsPeriod::highlightedDay(true, 6), 6);
  EXPECT_EQ(StatsPeriod::highlightedDay(true, 7), -1);
}

TEST(StatsPeriod, WeekCountsMondayToToday) {
  EXPECT_EQ(StatsPeriod::weekDaysSoFar(0), 1u);   // Monday
  EXPECT_EQ(StatsPeriod::weekDaysSoFar(2), 3u);   // Wednesday
  EXPECT_EQ(StatsPeriod::weekDaysSoFar(6), 7u);   // Sunday
  EXPECT_EQ(StatsPeriod::weekDaysSoFar(-1), 7u);  // date unknown: whole week
}

TEST(StatsPeriod, AverageIsOverDaysSoFarAndRounded) {
  // 90 min by Wednesday is 30 min a day, not 90 / 7.
  EXPECT_EQ(StatsPeriod::averagePerDay(90, StatsPeriod::weekDaysSoFar(2)), 30u);
  EXPECT_EQ(StatsPeriod::averagePerDay(10, 4), 3u);  // 2.5 rounds up
  EXPECT_EQ(StatsPeriod::averagePerDay(9, 4), 2u);   // 2.25 rounds down
  EXPECT_EQ(StatsPeriod::averagePerDay(0, 3), 0u);
  EXPECT_EQ(StatsPeriod::averagePerDay(45, 0), 45u);  // never divides by zero
}
