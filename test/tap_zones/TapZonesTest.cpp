#include <gtest/gtest.h>

#include "util/TapZones.h"

namespace {

TEST(TapZonesTest, NumbersTheZonesRowByRowFromTheTopLeft) {
  // EEGO A4 portrait logical size.
  constexpr int w = 1200;
  constexpr int h = 1600;
  EXPECT_EQ(TapZones::index(10, 10, w, h), 0);
  EXPECT_EQ(TapZones::index(600, 10, w, h), 1);
  EXPECT_EQ(TapZones::index(1190, 10, w, h), 2);
  EXPECT_EQ(TapZones::index(10, 800, w, h), 3);
  EXPECT_EQ(TapZones::index(600, 800, w, h), 4);
  EXPECT_EQ(TapZones::index(1190, 800, w, h), 5);
  EXPECT_EQ(TapZones::index(10, 1590, w, h), 6);
  EXPECT_EQ(TapZones::index(600, 1590, w, h), 7);
  EXPECT_EQ(TapZones::index(1190, 1590, w, h), 8);
}

TEST(TapZonesTest, BordersBelongToTheLaterZone) {
  // The default page turn splits at width / 3 the same way (ReaderUtils::detectTouchPageTurn).
  EXPECT_EQ(TapZones::index(399, 0, 1200, 1600), 0);
  EXPECT_EQ(TapZones::index(400, 0, 1200, 1600), 1);
  EXPECT_EQ(TapZones::index(800, 0, 1200, 1600), 2);
  EXPECT_EQ(TapZones::index(0, 533, 1200, 1600), 3);
  EXPECT_EQ(TapZones::index(0, 1066, 1200, 1600), 6);
}

TEST(TapZonesTest, FollowsTheOrientation) {
  // Landscape: the same physical spot lands in a different zone of the turned page.
  EXPECT_EQ(TapZones::index(1590, 10, 1600, 1200), 2);
  EXPECT_EQ(TapZones::index(10, 1190, 1600, 1200), 6);
}

TEST(TapZonesTest, AnEmptyScreenCountsAsTheCentre) {
  EXPECT_EQ(TapZones::index(5, 5, 0, 1600), 4);
  EXPECT_EQ(TapZones::index(5, 5, 1200, 0), 4);
}

}  // namespace
