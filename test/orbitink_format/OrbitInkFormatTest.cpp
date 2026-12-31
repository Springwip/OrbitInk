#include <gtest/gtest.h>

#include <string>

#include "OrbitInkFormat.h"

namespace {
std::string duration(const uint32_t minutes) {
  char text[16];
  OrbitInkFormat::duration(minutes, text, sizeof(text));
  return text;
}

std::string durationSeconds(const uint32_t seconds) {
  char text[16];
  OrbitInkFormat::durationSeconds(seconds, text, sizeof(text));
  return text;
}
}  // namespace

// Home's "per session" figure and the Statistics "Per session" card both format the
// all-time average with durationSeconds: these are the values both screens show.
TEST(OrbitInkFormatTest, AverageSessionSecondsRoundToTheNearestMinute) {
  EXPECT_EQ(durationSeconds(0), "0 h");
  EXPECT_EQ(durationSeconds(20), "< 1 min");
  EXPECT_EQ(durationSeconds(30), "< 1 min");
  EXPECT_EQ(durationSeconds(59), "< 1 min");
  EXPECT_EQ(durationSeconds(89), "1 min");
  EXPECT_EQ(durationSeconds(90), "2 min");
  EXPECT_EQ(durationSeconds(1410), "24 min");
  EXPECT_EQ(durationSeconds(1409), "23 min");
}

TEST(OrbitInkFormatTest, TheBatteryGaugeFollowsTheExactLevel) {
  EXPECT_EQ(OrbitInkFormat::batteryFill(0, 12), 0);
  EXPECT_EQ(OrbitInkFormat::batteryFill(1, 12), 1);  // never empty above 0 %
  EXPECT_EQ(OrbitInkFormat::batteryFill(50, 12), 6);
  EXPECT_EQ(OrbitInkFormat::batteryFill(57, 12), 7);
  EXPECT_EQ(OrbitInkFormat::batteryFill(100, 12), 12);
  for (int percent = 1; percent <= 100; ++percent) {
    EXPECT_GE(OrbitInkFormat::batteryFill(percent, 13), OrbitInkFormat::batteryFill(percent - 1, 13));
  }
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
  EXPECT_EQ(OrbitInkFormat::decimalSeparator("PT2"), ',');
  EXPECT_EQ(OrbitInkFormat::decimalSeparator(nullptr), '.');
  char out[16];
  OrbitInkFormat::tenths(0, ',', out, sizeof(out));
  EXPECT_STREQ(out, "0,0");
  OrbitInkFormat::tenths(12, '.', out, sizeof(out));
  EXPECT_STREQ(out, "1.2");
  OrbitInkFormat::tenths(305, ',', out, sizeof(out));
  EXPECT_STREQ(out, "30,5");
}

TEST(OrbitInkFormatTest, FileSizesFollowTheLanguageAndTheTotalsUnit) {
  constexpr OrbitInkFormat::ByteUnits english{"MB", "KB", '.'};
  constexpr OrbitInkFormat::ByteUnits french{"Mo", "Ko", ','};
  const auto size = [](const uint64_t bytes, const OrbitInkFormat::ByteUnits& units) {
    char text[24];
    OrbitInkFormat::byteSize(bytes, units, text, sizeof(text));
    return std::string(text);
  };
  const auto sizes = [](const uint64_t done, const uint64_t total, const OrbitInkFormat::ByteUnits& units) {
    char text[32];
    OrbitInkFormat::byteSizes(done, total, units, text, sizeof(text));
    return std::string(text);
  };
  constexpr uint64_t MB = 1024 * 1024;
  EXPECT_EQ(size(48 * MB + 3 * MB / 10, english), "48.3\xC2\xA0MB");
  EXPECT_EQ(size(48 * MB + 3 * MB / 10, french), "48,3\xC2\xA0Mo");
  EXPECT_EQ(size(26 * 1024, french), "26\xC2\xA0Ko");
  EXPECT_EQ(size(0, french), "0\xC2\xA0Ko");
  EXPECT_EQ(size(12, french), "1\xC2\xA0Ko");
  EXPECT_EQ(sizes(21 * MB, 48 * MB + 3 * MB / 10, french), "21,0 / 48,3\xC2\xA0Mo");
  EXPECT_EQ(sizes(300 * 1024, 2 * MB, french), "0,3 / 2,0\xC2\xA0Mo");
  EXPECT_EQ(sizes(26 * 1024, 61 * 1024, english), "26 / 61\xC2\xA0KB");
}
