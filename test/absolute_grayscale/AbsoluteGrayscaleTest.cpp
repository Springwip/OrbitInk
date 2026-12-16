#include <gtest/gtest.h>

#include "lib/Epub/Epub/converters/DitherUtils.h"
#include "lib/GfxRenderer/BitmapHelpers.h"

namespace {
thread_local int rowAllocationToFail = -1;
}

// Fail one row allocation without changing production allocator APIs.
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
  if (rowAllocationToFail >= 0 && rowAllocationToFail-- == 0) return nullptr;
  return ::operator new[](size);
}

TEST(AbsoluteGrayscale, DitherersReportScratchAllocationFailure) {
  rowAllocationToFail = 0;
  AtkinsonDitherer failedAtkinson(8);
  rowAllocationToFail = -1;
  EXPECT_FALSE(failedAtkinson.isValid());

  rowAllocationToFail = 0;
  Atkinson1BitDitherer failedOneBit(8);
  rowAllocationToFail = -1;
  EXPECT_FALSE(failedOneBit.isValid());

  rowAllocationToFail = 0;
  FloydSteinbergDitherer failedFloyd(8);
  rowAllocationToFail = -1;
  EXPECT_FALSE(failedFloyd.isValid());

  EXPECT_FALSE(AtkinsonDitherer(0).isValid());
  EXPECT_FALSE(Atkinson1BitDitherer(-1).isValid());
  EXPECT_FALSE(FloydSteinbergDitherer(0).isValid());

  AtkinsonDitherer atkinson(8);
  Atkinson1BitDitherer oneBit(8);
  FloydSteinbergDitherer floyd(8);
  EXPECT_TRUE(atkinson.isValid());
  EXPECT_TRUE(oneBit.isValid());
  EXPECT_TRUE(floyd.isValid());
}

TEST(AbsoluteGrayscale, FullPlanesIncludeBlackWhiteAndBothGrayLevels) {
  uint8_t planes[2] = {0xff, 0xff};
  for (unsigned p = 0; p < 2; ++p) {
    for (unsigned x = 0; x < 8; ++x) {
      const auto pixel = grayPlanePixel(x % 4, p == 1, true);
      ASSERT_TRUE(pixel.write);
      if (pixel.black)
        planes[p] &= ~(0x80 >> x);
      else
        planes[p] |= 0x80 >> x;
    }
  }
  EXPECT_EQ(planes[0], 0x55);  // black/dark/light/white = 0/1/0/1
  EXPECT_EQ(planes[1], 0x33);  // black/dark/light/white = 0/0/1/1
}

TEST(AbsoluteGrayscale, OverlayStillLeavesBlackAndWhiteToTheBase) {
  uint8_t planes[2] = {0, 0};
  for (unsigned p = 0; p < 2; ++p) {
    for (unsigned x = 0; x < 8; ++x) {
      const auto pixel = grayPlanePixel(x % 4, p == 1, false);
      if (x % 4 == 0 || x % 4 == 3) EXPECT_FALSE(pixel.write);
      if (pixel.write && !pixel.black) planes[p] |= 0x80 >> x;
    }
  }
  EXPECT_EQ(planes[0], 0x44);
  EXPECT_EQ(planes[1], 0x66);
}

TEST(AbsoluteGrayscale, ImageQuantizersRetainFourEvenLevels) {
  for (uint8_t level = 0; level < 4; ++level) {
    AtkinsonDitherer atkinson(1, ImageToneProfile::Even);
    FloydSteinbergDitherer floyd(1, ImageToneProfile::Even);
    EXPECT_EQ(atkinson.processPixel(level * 85, 0), level);
    EXPECT_EQ(floyd.processPixel(level * 85, 0), level);
  }
  AtkinsonDitherer overlay(1);
  EXPECT_EQ(overlay.processPixel(85, 0), 2);
}

TEST(AbsoluteGrayscale, NonDitheredPngQuantizationUsesFourEvenLevels) {
  EXPECT_EQ(quantizeGrayTo4Level(0), 0);
  EXPECT_EQ(quantizeGrayTo4Level(63), 0);
  EXPECT_EQ(quantizeGrayTo4Level(64), 1);
  EXPECT_EQ(quantizeGrayTo4Level(127), 1);
  EXPECT_EQ(quantizeGrayTo4Level(128), 2);
  EXPECT_EQ(quantizeGrayTo4Level(191), 2);
  EXPECT_EQ(quantizeGrayTo4Level(192), 3);
  EXPECT_EQ(quantizeGrayTo4Level(255), 3);
}

// After CrossPoint 326ab3e: Even images dither to the gray levels the panel's driver reports
// (EEGO A4: 0, 87, 168, 255), split at the midpoints, and their cached copies carry the levels.
TEST(AbsoluteGrayscale, EvenImagesDitherToThePanelsOwnGrayLevels) {
  const uint8_t a4[4] = {0, 87, 168, 255};
  setPanelGrayLevels(a4);
  EXPECT_STREQ(panelGrayLevelsTag(ImageToneProfile::Even), "_lv0057a8ff");
  EXPECT_STREQ(panelGrayLevelsTag(ImageToneProfile::Legacy), "");
  const ImageTonePalette& palette = paletteFor(ImageToneProfile::Even);
  EXPECT_EQ(palette.levels[1], 87);
  EXPECT_EQ(palette.levels[2], 168);
  EXPECT_EQ(palette.thresholds[0], 44);   // (0 + 87) / 2, rounded
  EXPECT_EQ(palette.thresholds[1], 128);  // (87 + 168) / 2, rounded
  EXPECT_EQ(palette.thresholds[2], 212);  // (168 + 255) / 2, rounded
  for (uint8_t level = 0; level < 4; ++level) {
    AtkinsonDitherer atkinson(1, ImageToneProfile::Even);
    EXPECT_EQ(atkinson.processPixel(a4[level], 0), level);
  }
  AtkinsonDitherer belowDark(1, ImageToneProfile::Even);
  EXPECT_EQ(belowDark.processPixel(43, 0), 0);
  // Legacy images keep their own palette.
  EXPECT_EQ(paletteFor(ImageToneProfile::Legacy).levels[1], legacyTonePalette.levels[1]);

  const uint8_t even[4] = {0, 85, 170, 255};
  setPanelGrayLevels(even);
  EXPECT_STREQ(panelGrayLevelsTag(ImageToneProfile::Even), "");
  EXPECT_EQ(paletteFor(ImageToneProfile::Even).thresholds[0], 43);
}

// beta.3 n° 12: in-book illustrations dither to the panel's measured grays.
namespace {
// Average displayed gray of a flat region of `gray` over one 4x4 Bayer tile.
int displayedAverage(const uint8_t gray, const uint8_t (&levels)[4]) {
  int sum = 0;
  for (int y = 0; y < 4; ++y)
    for (int x = 0; x < 4; ++x) sum += levels[applyBayerDitherToLevels(gray, x, y, levels)];
  return sum / 16;
}
}  // namespace

TEST(AbsoluteGrayscale, BookImagesKeepTheirAverageGrayOnThePanelsLevels) {
  const uint8_t a4[4] = {0, 87, 168, 255};
  for (int gray = 0; gray <= 255; ++gray) {
    // One Bayer step is 1/16 of the widest interval (87 gray values): at most 6;
    // the paper bands near black and white print solid (at most PAPER_SNAP).
    EXPECT_NEAR(displayedAverage(static_cast<uint8_t>(gray), a4), gray, PAPER_SNAP) << "gray " << gray;
  }
  // The measured levels themselves print solid, without dots.
  for (uint8_t level = 0; level < 4; ++level)
    for (int y = 0; y < 4; ++y)
      for (int x = 0; x < 4; ++x) EXPECT_EQ(applyBayerDitherToLevels(a4[level], x, y, a4), level);
}

TEST(AbsoluteGrayscale, EvenQuarterQuantizerStretchedBookImageContrast) {
  // Why n° 12: the previous quantizer shows a light 200 gray as white, a dark 45
  // as black, where the panel levels keep them gray.
  const uint8_t a4[4] = {0, 87, 168, 255};
  int even200 = 0, even45 = 0;
  for (int y = 0; y < 4; ++y)
    for (int x = 0; x < 4; ++x) {
      even200 += a4[applyBayerDither4Level(200, x, y)];
      even45 += a4[applyBayerDither4Level(45, x, y)];
    }
  EXPECT_GE(even200 / 16, 212);  // 217 on the panel
  EXPECT_LE(even45 / 16, 25);    // 21 on the panel
  EXPECT_NEAR(displayedAverage(200, a4), 200, 6);
  EXPECT_NEAR(displayedAverage(45, a4), 45, 6);
}

TEST(AbsoluteGrayscale, BookImagePaperBackgroundsPrintSolid) {
  const uint8_t a4[4] = {0, 87, 168, 255};
  for (int y = 0; y < 4; ++y)
    for (int x = 0; x < 4; ++x) {
      EXPECT_EQ(applyBayerDitherToLevels(250, x, y, a4), 3);  // JPEG off-white page
      EXPECT_EQ(applyBayerDitherToLevels(6, x, y, a4), 0);
    }
}

TEST(AbsoluteGrayscale, BookImageDitherSurvivesDegenerateLevels) {
  const uint8_t flat[4] = {0, 128, 128, 255};  // two equal levels: no division by zero
  for (int gray = 0; gray <= 255; ++gray) EXPECT_LE(applyBayerDitherToLevels(gray, 1, 2, flat), 3);
}
