#include <gtest/gtest.h>

#include <string>

#include "OrbitInkFormat.h"

namespace {
std::string duration(const uint32_t minutes) {
  char text[16];
  OrbitInkFormat::duration(minutes, text, sizeof(text));
  return text;
}
}  // namespace

TEST(OrbitInkFormatTest, BatterySegmentsFollowTheR3Thresholds) {
  EXPECT_EQ(OrbitInkFormat::batterySegments(0), 0);
  EXPECT_EQ(OrbitInkFormat::batterySegments(1), 1);
  EXPECT_EQ(OrbitInkFormat::batterySegments(33), 1);
  EXPECT_EQ(OrbitInkFormat::batterySegments(34), 2);
  EXPECT_EQ(OrbitInkFormat::batterySegments(66), 2);
  EXPECT_EQ(OrbitInkFormat::batterySegments(67), 3);
  EXPECT_EQ(OrbitInkFormat::batterySegments(100), 3);
}

TEST(OrbitInkFormatTest, AnOutOfRangeReadingIsUnknownNotEmpty) {
  EXPECT_TRUE(OrbitInkFormat::batteryKnown(0));
  EXPECT_TRUE(OrbitInkFormat::batteryKnown(100));
  EXPECT_FALSE(OrbitInkFormat::batteryKnown(101));
  EXPECT_FALSE(OrbitInkFormat::batteryKnown(0xFFFF));
  EXPECT_FALSE(OrbitInkFormat::batteryKnown(-1));
}

TEST(OrbitInkFormatTest, DurationsReadAsTheDesignWritesThem) {
  EXPECT_EQ(duration(0), "0 h");
  EXPECT_EQ(duration(1), "1 min");
  EXPECT_EQ(duration(45), "45 min");
  EXPECT_EQ(duration(60), "1 h");
  EXPECT_EQ(duration(192), "3 h 12");
  EXPECT_EQ(duration(308), "5 h 08");
  EXPECT_EQ(duration(1440), "24 h");
}

TEST(OrbitInkFormatTest, DecimalsUseTheInterfaceLanguageSeparator) {
  EXPECT_EQ(OrbitInkFormat::decimalSeparator("FR"), ',');
  EXPECT_EQ(OrbitInkFormat::decimalSeparator("EN"), '.');
  EXPECT_EQ(OrbitInkFormat::decimalSeparator("FRX"), '.');
  EXPECT_EQ(OrbitInkFormat::decimalSeparator(nullptr), '.');
  char out[16];
  OrbitInkFormat::tenths(0, ',', out, sizeof(out));
  EXPECT_STREQ(out, "0,0");
  OrbitInkFormat::tenths(12, '.', out, sizeof(out));
  EXPECT_STREQ(out, "1.2");
  OrbitInkFormat::tenths(305, ',', out, sizeof(out));
  EXPECT_STREQ(out, "30,5");
}
