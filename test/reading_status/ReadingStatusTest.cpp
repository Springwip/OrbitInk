#include <gtest/gtest.h>

#include "util/ReadingStatus.h"

using reading_status::classify;
using reading_status::keeps;

TEST(ReadingStatus, UntrackedFormatStaysUnknown) {
  EXPECT_EQ(classify(false, true, true, true), ReadingStatus::Unknown);
  EXPECT_EQ(classify(false, false, false, false), ReadingStatus::Unknown);
}

TEST(ReadingStatus, NeverOpenedBookIsToRead) { EXPECT_EQ(classify(true, false, false, false), ReadingStatus::ToRead); }

TEST(ReadingStatus, CacheWithoutPositionIsToRead) {
  // The Library writes a cover thumbnail into the cache without opening the book.
  EXPECT_EQ(classify(true, true, false, false), ReadingStatus::ToRead);
}

TEST(ReadingStatus, SavedPositionIsInProgress) {
  EXPECT_EQ(classify(true, true, false, true), ReadingStatus::InProgress);
}

TEST(ReadingStatus, CompletionFlagWinsOverPosition) {
  EXPECT_EQ(classify(true, true, true, true), ReadingStatus::Finished);
  EXPECT_EQ(classify(true, true, true, false), ReadingStatus::Finished);
}

TEST(ReadingStatus, FilterKeepsOnlyTheChosenKnownStatus) {
  for (const auto status :
       {ReadingStatus::Unknown, ReadingStatus::ToRead, ReadingStatus::InProgress, ReadingStatus::Finished}) {
    EXPECT_TRUE(keeps(0, status));
  }
  EXPECT_TRUE(keeps(1, ReadingStatus::ToRead));
  EXPECT_TRUE(keeps(2, ReadingStatus::InProgress));
  EXPECT_TRUE(keeps(3, ReadingStatus::Finished));
  // An unknown state is never put under a status.
  EXPECT_FALSE(keeps(1, ReadingStatus::Unknown));
  EXPECT_FALSE(keeps(2, ReadingStatus::Unknown));
  EXPECT_FALSE(keeps(3, ReadingStatus::Unknown));
  EXPECT_FALSE(keeps(1, ReadingStatus::InProgress));
  EXPECT_FALSE(keeps(3, ReadingStatus::ToRead));
}
