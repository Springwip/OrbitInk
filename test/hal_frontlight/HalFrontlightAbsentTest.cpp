#include <HalFrontlight.h>
#include <gtest/gtest.h>

// Own executable: the singleton's first probe must find no controller (see
// HalFrontlightTest.cpp).

TEST(HalFrontlight, AbsentControllerDoesNotApplyBrightness) {
  frontlight_test::begun = false;
  frontlight_test::detected = false;
  frontlight_test::brightness = 0;
  Frontlight.begin(73, 42, true);
  EXPECT_FALSE(Frontlight.present());
  EXPECT_EQ(frontlight_test::brightness, 0);
}
