// Mono1BitDitherer (BitmapHelpers.h): the 1-bit dithering of every cover thumbnail since
// thumbnails revision 3 (docs/file-formats.md). The point of the change from Atkinson is
// that an area keeps its average gray; these tests hold that, at Home's cover sizes.
#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

#include "BitmapHelpers.h"

namespace {

// Dithers a width x height image given as a function of (x, y) and returns the share of
// white pixels, optionally inside a window only.
struct Result {
  std::vector<uint8_t> bits;
  int width = 0;
  int height = 0;
  double whiteShare(int x0, int y0, int x1, int y1) const {
    int white = 0;
    for (int y = y0; y < y1; y++)
      for (int x = x0; x < x1; x++) white += bits[static_cast<size_t>(y) * width + x];
    return static_cast<double>(white) / ((x1 - x0) * (y1 - y0));
  }
  double whiteShare() const { return whiteShare(0, 0, width, height); }
};

Result dither(const int width, const int height, const std::function<int(int, int)>& gray) {
  Mono1BitDitherer ditherer(width);
  EXPECT_TRUE(ditherer.isValid());
  Result out;
  out.width = width;
  out.height = height;
  out.bits.resize(static_cast<size_t>(width) * height);
  for (int y = 0; y < height; y++) {
    for (int x = 0; x < width; x++) {
      const uint8_t bit = ditherer.processPixel(gray(x, y), x);
      EXPECT_LE(bit, 1);
      out.bits[static_cast<size_t>(y) * width + x] = bit;
    }
    ditherer.nextRow();
  }
  return out;
}

}  // namespace

// Home's hero cover (132 x 164) and a row's (47 x 66): a flat gray keeps its tone within
// one percent. Atkinson dropped a quarter of the error: a 224 gray came out nearly all
// white and a 32 gray nearly all black, the "grainy" covers of the 19/12 report.
TEST(MonoDither, FlatGraysKeepTheirAverage) {
  for (const auto size : {std::pair{132, 164}, std::pair{47, 66}}) {
    for (const int gray : {16, 32, 64, 96, 128, 160, 192, 224, 240}) {
      const Result r = dither(size.first, size.second, [gray](int, int) { return gray; });
      EXPECT_NEAR(r.whiteShare(), gray / 255.0, 0.01) << "gray " << gray << " at " << size.first << "x" << size.second;
    }
  }
}

TEST(MonoDither, BlackAndWhiteStayPure) {
  EXPECT_EQ(dither(64, 64, [](int, int) { return 0; }).whiteShare(), 0.0);
  EXPECT_EQ(dither(64, 64, [](int, int) { return 255; }).whiteShare(), 1.0);
}

// A soft gradient (a face, a cloth cover): each band of 16 columns keeps its own tone, so
// the error does not pile up and dump into one side.
TEST(MonoDither, GradientKeepsLocalTone) {
  constexpr int kWidth = 128;
  constexpr int kHeight = 96;
  const Result r = dither(kWidth, kHeight, [](int x, int) { return x * 255 / (kWidth - 1); });
  for (int band = 0; band < kWidth / 16; band++) {
    const double expected = (band * 16 + 7.5) / (kWidth - 1);
    EXPECT_NEAR(r.whiteShare(band * 16, 0, band * 16 + 16, kHeight), expected, 0.04) << "band " << band;
  }
}

// A sharp black/white edge stays where it is: no error crosses into a pure area.
TEST(MonoDither, HardEdgesStayClean) {
  const Result r = dither(64, 32, [](int x, int) { return x < 32 ? 0 : 255; });
  EXPECT_EQ(r.whiteShare(0, 0, 32, 32), 0.0);
  EXPECT_EQ(r.whiteShare(32, 0, 64, 32), 1.0);
}

// One-pixel-wide images use the guard cells on both sides (address sanitizer build).
TEST(MonoDither, NarrowImagesStayInBounds) {
  for (const int width : {1, 2, 3}) {
    const Result r = dither(width, 200, [](int, int y) { return (y * 37) % 256; });
    EXPECT_GT(r.whiteShare(), 0.3);
    EXPECT_LT(r.whiteShare(), 0.7);
  }
}

TEST(MonoDither, ResetForgetsTheCarriedError) {
  Mono1BitDitherer ditherer(8);
  ASSERT_TRUE(ditherer.isValid());
  for (int x = 0; x < 8; x++) ditherer.processPixel(100, x);
  ditherer.reset();
  // With no error carried, a 127 gray rounds to black and a 128 gray to white.
  EXPECT_EQ(ditherer.processPixel(127, 0), 0);
  ditherer.reset();
  EXPECT_EQ(ditherer.processPixel(128, 0), 1);
}

TEST(MonoDither, InvalidWidthFallsBackToThreshold) {
  Mono1BitDitherer ditherer(0);
  EXPECT_FALSE(ditherer.isValid());
  EXPECT_EQ(ditherer.processPixel(10, 0), 0);
  EXPECT_EQ(ditherer.processPixel(250, 0), 1);
}
