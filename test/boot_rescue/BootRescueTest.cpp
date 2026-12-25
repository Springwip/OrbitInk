#include <gtest/gtest.h>

#include "util/BootRescue.h"

using namespace BootRescue;

TEST(BootRescue, ThreeCrashesInARowOpenTheRescueScreen) {
  CrashRecord record{0xDEADBEEF, 0xFFFFFFFF, 0x12345678};  // RTC memory after a power-on
  EXPECT_EQ(noteBoot(record, false), 0U);
  EXPECT_FALSE(crashedTooOften(noteBoot(record, true)));
  EXPECT_FALSE(crashedTooOften(noteBoot(record, true)));
  EXPECT_TRUE(crashedTooOften(noteBoot(record, true)));
  EXPECT_TRUE(crashedTooOften(noteBoot(record, true))) << "a rescue screen that crashes stays the way out";
}

TEST(BootRescue, AWorkingBootOrAnyOtherStartEndsTheSeries) {
  CrashRecord record{};
  noteBoot(record, true);
  noteBoot(record, true);
  store(record, 0);  // the reader ran for WORKING_AFTER_MS
  EXPECT_EQ(noteBoot(record, true), 1U);
  noteBoot(record, true);
  EXPECT_EQ(noteBoot(record, false), 0U);
  EXPECT_EQ(noteBoot(record, true), 1U);
}

TEST(BootRescue, GarbageInRtcMemoryIsNotACount) {
  CrashRecord record{RECORD_MAGIC, 3, 0};
  EXPECT_EQ(noteBoot(record, true), 1U);
  store(record, 4000);
  EXPECT_EQ(noteBoot(record, true), 1U);
}

TEST(BootRescue, KeysWorkOnEveryStartThePersonMade) {
  EXPECT_TRUE(keysAskForRescue(false, /*wokenByPower=*/true, /*powerHeld=*/false, /*upHeld=*/true));
  EXPECT_TRUE(keysAskForRescue(false, false, true, true)) << "Reset, cold start or crash";
  EXPECT_FALSE(keysAskForRescue(false, false, false, true)) << "Up left down by the A4's Up + Down reset";
  EXPECT_FALSE(keysAskForRescue(false, true, true, false));
  EXPECT_FALSE(keysAskForRescue(/*restartedItself=*/true, false, true, true));
}
