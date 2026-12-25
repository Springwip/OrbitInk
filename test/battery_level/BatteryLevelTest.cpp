// src/util/BatteryLevel.h: an unknown battery level (a silent fuel gauge, SDK-1-b) is shown
// as "-" and blocks neither the BookOrbit sync before sleep nor the sleep plugins (BAT-t).
#include <BatteryLevel.h>
#include <gtest/gtest.h>

#include <string>

namespace {
std::string text(const uint16_t percent) {
  char out[8];
  battery_level::format(out, sizeof(out), percent);
  return out;
}

TEST(BatteryLevel, AnUnknownLevelIsADash) {
  EXPECT_EQ(text(battery_level::shown(false, 0)), "-");
  EXPECT_EQ(text(101), "-");
  EXPECT_EQ(text(battery_level::UNKNOWN), "-");
}

TEST(BatteryLevel, AKnownLevelIsAPercentage) {
  EXPECT_EQ(text(battery_level::shown(true, 0)), "0\xC2\xA0%");
  EXPECT_EQ(text(57), "57\xC2\xA0%");
  EXPECT_EQ(text(100), "100\xC2\xA0%");
}

TEST(BatteryLevel, OnlyAKnownLowLevelStopsTheSleepSync) {
  using battery_level::SleepSync;
  EXPECT_EQ(battery_level::sleepSync(false, 0, false, 10), SleepSync::SyncUnknownLevel);
  EXPECT_EQ(battery_level::sleepSync(true, 9, false, 10), SleepSync::TooLow);
  EXPECT_EQ(battery_level::sleepSync(true, 9, true, 10), SleepSync::Sync);
  EXPECT_EQ(battery_level::sleepSync(true, 10, false, 10), SleepSync::Sync);
}

TEST(BatteryLevel, OnlyAKnownLowLevelSkipsTheSleepPlugins) {
  EXPECT_TRUE(battery_level::sleepPluginsAllowed(false, 0));
  EXPECT_FALSE(battery_level::sleepPluginsAllowed(true, 19));
  EXPECT_TRUE(battery_level::sleepPluginsAllowed(true, 20));
}
}  // namespace
