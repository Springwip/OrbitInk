#include <gtest/gtest.h>

#include "activities/home/RecentBookProgress.h"

// B4-UI-02: "100 %" only for the last position; a book short of its end never rounds up to it.
TEST(ShownPercentTest, RoundsToTheNearestWholePercent) {
  EXPECT_EQ(RecentBookProgress::shownPercent(0.0f), 0);
  EXPECT_EQ(RecentBookProgress::shownPercent(41.4f), 41);
  EXPECT_EQ(RecentBookProgress::shownPercent(41.5f), 42);
  EXPECT_EQ(RecentBookProgress::shownPercent(99.4f), 99);
}

TEST(ShownPercentTest, NeverReadsHundredBeforeTheEnd) {
  EXPECT_EQ(RecentBookProgress::shownPercent(99.5f), 99);
  EXPECT_EQ(RecentBookProgress::shownPercent(99.99f), 99);
  EXPECT_EQ(RecentBookProgress::shownPercent(100.0f), 100);
}

TEST(ShownPercentTest, ClampsOutOfRangeValues) {
  EXPECT_EQ(RecentBookProgress::shownPercent(-3.0f), 0);
  EXPECT_EQ(RecentBookProgress::shownPercent(140.0f), 100);
}

// Maintainer, 22/12: a book marked finished counts as 100 %, and only a finished one does.
TEST(ShownPercentTest, AFinishedBookShowsItsEnd) {
  EXPECT_EQ(RecentBookProgress::shownBookPercent(99.2f, true), 100.0f);
  EXPECT_EQ(RecentBookProgress::shownPercent(RecentBookProgress::shownBookPercent(99.2f, true)), 100);
  EXPECT_EQ(RecentBookProgress::shownBookPercent(-1.0f, true), 100.0f);
  EXPECT_EQ(RecentBookProgress::shownBookPercent(99.2f, false), 99.2f);
  EXPECT_EQ(RecentBookProgress::shownPercent(RecentBookProgress::shownBookPercent(99.2f, false)), 99);
  EXPECT_EQ(RecentBookProgress::shownBookPercent(-1.0f, false), -1.0f);
}
