#include <gtest/gtest.h>

#include <limits>
#include <utility>

#include "MenuRefreshCadence.h"

namespace {
constexpr auto FAST = HalDisplay::FAST_REFRESH;
constexpr auto HALF = HalDisplay::HALF_REFRESH;
constexpr auto FULL = HalDisplay::FULL_REFRESH;

TEST(MenuRefreshCadence, CleansEveryNthScreen) {
  MenuRefreshCadence cadence;
  for (int round = 0; round < 3; ++round) {
    for (int screen = 1; screen <= 5; ++screen) {
      cadence.activityChanged();
      EXPECT_EQ(cadence.modeFor(FAST, 0, 5), screen == 5 ? HALF : FAST);
    }
  }
}

TEST(MenuRefreshCadence, PagesCountAndFramesOfTheSameScreenDoNot) {
  MenuRefreshCadence cadence;
  EXPECT_EQ(cadence.modeFor(FAST, 1, 3), FAST);
  for (int i = 0; i < 50; ++i) EXPECT_EQ(cadence.modeFor(FAST, 1, 3), FAST);
  EXPECT_EQ(cadence.modeFor(FAST, 2, 3), FAST);
  EXPECT_EQ(cadence.modeFor(FAST, 2, 3), FAST);
  EXPECT_EQ(cadence.modeFor(FAST, 1, 3), HALF);
  EXPECT_EQ(cadence.modeFor(FAST, 1, 3), FAST);
}

TEST(MenuRefreshCadence, ACompleteRefreshRestartsTheCount) {
  MenuRefreshCadence cadence;
  EXPECT_EQ(cadence.modeFor(FAST, 1, 2), FAST);
  EXPECT_EQ(cadence.modeFor(FULL, 2, 2), FULL);
  EXPECT_EQ(cadence.modeFor(FAST, 3, 2), FAST);
  cadence.reset();
  EXPECT_EQ(cadence.modeFor(FAST, 4, 2), FAST);
  EXPECT_EQ(cadence.modeFor(FAST, 5, 2), HALF);
}

TEST(MenuRefreshCadence, EveryScreenAndNever) {
  MenuRefreshCadence every, never;
  for (uint32_t key = 0; key < 100; ++key) {
    EXPECT_EQ(every.modeFor(FAST, key, 1), HALF);
    EXPECT_EQ(never.modeFor(FAST, key, std::numeric_limits<int>::max()), FAST);
  }
}

TEST(MenuRefreshCadence, ProgressFramesFollowTheSettingWithAFloor) {
  for (const auto& [frequency, expected] : {std::pair{1, 10}, {5, 10}, {15, 15}, {30, 30}}) {
    MenuRefreshCadence cadence;
    EXPECT_EQ(cadence.modeFor(HALF, 1, frequency), HALF);
    for (int frame = 1; frame <= 3 * expected; ++frame) {
      EXPECT_EQ(cadence.modeForProgress(1, frequency), frame % expected == 0 ? HALF : FAST);
    }
  }
  MenuRefreshCadence never;
  for (int frame = 0; frame < 200; ++frame) {
    EXPECT_EQ(never.modeForProgress(1, std::numeric_limits<int>::max()), FAST);
  }
}
}  // namespace
