#include <HalFrontlight.h>
#include <gtest/gtest.h>

// HalFrontlight is a process-wide singleton that probes its controller once. Each case
// needs the first probe of its own process, so the absent-controller case lives in
// HalFrontlightAbsentTest.cpp, its own executable: no case depends on test order.

TEST(HalFrontlight, ProbesBeforeCheckingI2cPresenceAndRestoresSavedLevels) {
  frontlight_test::begun = false;
  frontlight_test::detected = true;
  Frontlight.begin(73, 42, true);
  EXPECT_TRUE(Frontlight.present());
  EXPECT_EQ(frontlight_test::brightness, 73);
  EXPECT_EQ(frontlight_test::warmth, 42);
  Frontlight.setOn(false);
  EXPECT_EQ(frontlight_test::brightness, 0);
  Frontlight.setOn(true);
  EXPECT_EQ(frontlight_test::brightness, 73);
}
