#include <gtest/gtest.h>

#include "activities/library/SeriesContinueLabel.h"

// A series none of whose volumes was opened offered "Resume volume 1" (A4 review, beta.6).

TEST(SeriesContinueLabel, AVolumeNeverOpenedIsStarted) {
  EXPECT_EQ(library::seriesContinueLabel(true, false), StrId::STR_LIBRARY_START_VOLUME_FORMAT);
  EXPECT_EQ(library::seriesContinueLabel(false, false), StrId::STR_SHEET_START);
}

TEST(SeriesContinueLabel, AVolumeWithAPositionIsResumed) {
  EXPECT_EQ(library::seriesContinueLabel(true, true), StrId::STR_LIBRARY_RESUME_VOLUME_FORMAT);
  EXPECT_EQ(library::seriesContinueLabel(false, true), StrId::STR_HOME_RESUME);
}
