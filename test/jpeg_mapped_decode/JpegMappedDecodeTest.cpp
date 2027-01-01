// JPEG book images through the beta.6 pipeline: decode scale, progressive files
// through the SDK decoder under the PSRAM budget, area average + tone mapper to
// the panel levels, the PXC the gray passes replay, and the fallbacks.
#include <DitherUtils.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <JpegToFramebufferConverter.h>
#include <MemoryBudget.h>
#include <ProgressiveJpeg.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {
constexpr uint8_t kA4Levels[4] = {0, 87, 168, 255};

// From CrossPoint d1039deb (#4822): 528x40 PGM, gray 104 except for the last eight columns (black).
// cjpeg -grayscale -quality 100 -optimize
constexpr uint8_t kWideJpeg[] = {
    0xff, 0xd8, 0xff, 0xe0, 0x00, 0x10, 0x4a, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00,
    0x00, 0xff, 0xdb, 0x00, 0x43, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0xff, 0xc0, 0x00, 0x0b, 0x08, 0x00,
    0x28, 0x02, 0x10, 0x01, 0x01, 0x11, 0x00, 0xff, 0xc4, 0x00, 0x16, 0x00, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0a, 0x08, 0xff, 0xc4, 0x00, 0x14, 0x10, 0x01, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xda, 0x00, 0x08,
    0x01, 0x01, 0x00, 0x00, 0x3f, 0x00, 0xc7, 0xe0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x08, 0xbf, 0x5a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x02, 0x2f, 0xd6, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x8b, 0xf5, 0xa0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x22, 0xfd, 0x68, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0xbf, 0x7f, 0xff, 0xd9,
};

std::vector<uint8_t> fixture(const std::string& name) {
  std::vector<uint8_t> data;
  FILE* f = fopen((std::string(PJ_FIXTURE_DIR) + "/" + name).c_str(), "rb");
  if (!f) return data;
  uint8_t buf[4096];
  size_t n;
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0) data.insert(data.end(), buf, buf + n);
  fclose(f);
  return data;
}

// The source luma (djpeg) area-averaged to w x h: what the panel should show.
std::vector<double> reference(int w, int h) {
  const auto pgm = fixture("scene-420.pgm");
  // "P5\n120 90\n255\n" header.
  const int sw = 120, sh = 90;
  const size_t start = pgm.size() - static_cast<size_t>(sw) * sh;
  std::vector<double> out(static_cast<size_t>(w) * h);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      double total = 0;
      int count = 0;
      for (int sy = y * sh / h; sy < (y + 1) * sh / h; ++sy)
        for (int sx = x * sw / w; sx < (x + 1) * sw / w; ++sx, ++count) total += pgm[start + sy * sw + sx];
      out[static_cast<size_t>(y) * w + x] = total / count;
    }
  return out;
}

// The levels a PXC holds, as the panel shows them.
std::vector<double> shown(const std::string& cache, int w, int h) {
  const auto& bytes = Storage.bytes(cache);
  EXPECT_EQ(bytes.size(), 4 + static_cast<size_t>((w + 3) / 4) * h);
  EXPECT_EQ(bytes[0] | bytes[1] << 8, w);
  EXPECT_EQ(bytes[2] | bytes[3] << 8, h);
  std::vector<double> out(static_cast<size_t>(w) * h);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const uint8_t byte = bytes[4 + static_cast<size_t>(y) * ((w + 3) / 4) + x / 4];
      out[static_cast<size_t>(y) * w + x] = kA4Levels[(byte >> (6 - (x & 3) * 2)) & 3];
    }
  return out;
}

// Mean tone error over 3 x 3 neighbourhoods (the eye averages dithering dots).
double toneError(const std::vector<double>& got, const std::vector<double>& want, int w, int h) {
  double total = 0;
  int count = 0;
  for (int y = 1; y + 1 < h; ++y)
    for (int x = 1; x + 1 < w; ++x, ++count) {
      double a = 0, b = 0;
      for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
          a += got[(y + dy) * w + x + dx];
          b += want[(y + dy) * w + x + dx];
        }
      total += std::abs(a - b) / 9;
    }
  return total / count;
}

class JpegMappedDecodeTest : public testing::Test {
 protected:
  void SetUp() override {
    fakeheap::reset();
    Storage.reset();
    Storage.put("progressive.jpg", fixture("scene-420.jpg"));
    Storage.put("baseline.jpg", fixture("baseline.jpg"));
  }
  void TearDown() override { EXPECT_TRUE(fakeheap::live.empty()); }

  bool decode(const char* path, int w, int h, const char* cache = "/img.pxc", const bool panelLevels = true) {
    GfxRenderer renderer;
    RenderConfig config{};
    config.maxWidth = w;
    config.maxHeight = h;
    config.useExactDimensions = true;
    config.panelLevels = panelLevels ? &kA4Levels : nullptr;
    config.cachePath = cache;
    JpegToFramebufferConverter converter;
    return converter.decodeToFramebuffer(path, renderer, config);
  }
  const JpegToFramebufferConverter::DecodeReport& report() { return JpegToFramebufferConverter::lastDecodeReport(); }
};

TEST_F(JpegMappedDecodeTest, BaselineDecodesAtTwoPixelsPerOutputPixel) {
  // 120 x 90 to 30 x 22: 1/2 keeps 60 x 45, two source pixels per output pixel.
  ASSERT_TRUE(decode("baseline.jpg", 30, 22));
  EXPECT_EQ(report().scaleDenom, 2);
  EXPECT_FALSE(report().progressiveSdk);
  EXPECT_TRUE(report().mapped);
  const double error = toneError(shown("/img.pxc", 30, 22), reference(30, 22), 30, 22);
  printf("tone error: baseline 1/2 %.2f\n", error);
  EXPECT_LT(error, 8.0);
}

// The frame of a missing picture, rather than noise.
TEST_F(JpegMappedDecodeTest, RefusesACmykPicture) {
  Storage.put("cmyk.jpg", fixture("../../jpeg_decoder/fixtures/cmyk.jpg"));
  EXPECT_FALSE(decode("cmyk.jpg", 12, 20));
}

TEST_F(JpegMappedDecodeTest, ProgressiveUsesTheSdkDecoderAndBeatsTheEighthScale) {
  ASSERT_TRUE(decode("progressive.jpg", 30, 22));
  EXPECT_EQ(report().scaleDenom, 2);
  EXPECT_TRUE(report().progressiveSdk);
  EXPECT_TRUE(report().mapped);
  const double sdk = toneError(shown("/img.pxc", 30, 22), reference(30, 22), 30, 22);

  // Without PSRAM the decoder cannot hold its coefficients: JPEGDEC's 1/8
  // picture (15 x 12) is enlarged with ordered dithering, as before.
  fakeheap::reset(false);
  ASSERT_TRUE(decode("progressive.jpg", 30, 22, "/eighth.pxc"));
  EXPECT_EQ(report().scaleDenom, 8);
  EXPECT_FALSE(report().progressiveSdk);
  EXPECT_FALSE(report().mapped);
  const double eighth = toneError(shown("/eighth.pxc", 30, 22), reference(30, 22), 30, 22);
  printf("tone error: SDK 1/2 %.2f, JPEGDEC 1/8 %.2f\n", sdk, eighth);
  EXPECT_LT(sdk, eighth);
}

TEST_F(JpegMappedDecodeTest, PsramBudgetShrinksTheProgressiveScale) {
  // 4:2:0, 120 x 90: 16 x 12 luma blocks (MCU-padded). 1/2 keeps 40 B per block,
  // 1/4 keeps 16: allow only the second beside the reader's PSRAM reserve.
  const size_t half = freeink::ProgressiveJpeg::storeBytes(120, 90, 2, 2, 2);
  const size_t quarter = freeink::ProgressiveJpeg::storeBytes(120, 90, 2, 2, 4);
  ASSERT_LT(quarter, half);
  fakeheap::external.free = MemoryBudget::EPUB_PSRAM_RESERVE + quarter + 64 * 1024;
  fakeheap::external.largest = quarter + 16;
  ASSERT_TRUE(decode("progressive.jpg", 30, 22));
  EXPECT_EQ(report().scaleDenom, 4);
  EXPECT_TRUE(report().progressiveSdk);
}

TEST_F(JpegMappedDecodeTest, StoreAllocationFailureFallsBackToTheEighthScale) {
  // The budget admits the store but the allocation itself fails.
  fakeheap::external.failOnAttempt = 1;
  ASSERT_TRUE(decode("progressive.jpg", 30, 22));
  EXPECT_FALSE(report().progressiveSdk);
  EXPECT_EQ(report().scaleDenom, 8);
}

TEST_F(JpegMappedDecodeTest, TruncatedProgressiveFileStillDraws) {
  auto cut = fixture("scene-420.jpg");
  cut.resize(cut.size() / 2);
  Storage.put("cut.jpg", cut);
  ASSERT_TRUE(decode("cut.jpg", 30, 22));
  EXPECT_TRUE(report().progressiveSdk);
  shown("/img.pxc", 30, 22);
}

TEST_F(JpegMappedDecodeTest, CardErrorIsNotATruncatedFile) {
  // A picture the card stops giving must not be kept as if it were whole: its cache would
  // replay the missing part for good. The next try, once the card reads, is complete.
  for (const char* path : {"progressive.jpg", "baseline.jpg"}) {
    ASSERT_TRUE(decode(path, 30, 22, "/whole.pxc"));
    Storage.data(path).readFailAt = Storage.bytes(path).size() / 2;
    EXPECT_FALSE(decode(path, 30, 22)) << path;
    EXPECT_FALSE(Storage.exists("/img.pxc")) << path;
    Storage.data(path).readFailAt = std::numeric_limits<size_t>::max();
    ASSERT_TRUE(decode(path, 30, 22));
    EXPECT_EQ(Storage.bytes("/img.pxc"), Storage.bytes("/whole.pxc"));
    Storage.remove("/img.pxc");
    Storage.remove("/whole.pxc");
  }
}

TEST_F(JpegMappedDecodeTest, SameSizeStillMapsAndEnlargementKeepsInterpolation) {
  ASSERT_TRUE(decode("baseline.jpg", 120, 90));
  EXPECT_EQ(report().scaleDenom, 1);
  EXPECT_TRUE(report().mapped);
  ASSERT_TRUE(decode("baseline.jpg", 240, 180, "/big.pxc"));
  EXPECT_FALSE(report().mapped);
}

TEST_F(JpegMappedDecodeTest, EnlargementStaysInsideTheDecodedBlock) {
  // At 1.5x, column 768 maps just below source column 512, where a decoded block starts.
  // Reading before the block blended the previous row's black last pixel into gray 104, one
  // step below a threshold of the four-level dither.
  Storage.put("wide.jpg", std::vector<uint8_t>(std::begin(kWideJpeg), std::end(kWideJpeg)));
  ASSERT_TRUE(decode("wide.jpg", 792, 60, "/wide.pxc", false));
  EXPECT_FALSE(report().mapped);
  const auto& bytes = Storage.bytes("/wide.pxc");
  ASSERT_EQ(bytes.size(), 4u + 198u * 60u);
  int wrong = 0;
  for (int y = 0; y < 60; ++y)
    for (int x = 0; x < 776; ++x) {  // Before the black stripe.
      const int level = bytes[4 + y * 198 + x / 4] >> (6 - (x & 3) * 2) & 3;
      if (level != applyBayerDither4Level(104, x, y)) ++wrong;
    }
  EXPECT_EQ(wrong, 0);
}

TEST_F(JpegMappedDecodeTest, NoCacheMeansNoMapping) {
  // Gray passes replay the BW pass's cache; without one, every pass must
  // quantise alike, so only the stateless ordered dithering is allowed.
  ASSERT_TRUE(decode("progressive.jpg", 30, 22, ""));
  EXPECT_FALSE(report().mapped);
  EXPECT_FALSE(report().progressiveSdk);
}

}  // namespace
