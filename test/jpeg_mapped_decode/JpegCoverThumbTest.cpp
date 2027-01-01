// 1-bit cover thumbnails (Home, Library): a progressive cover goes through the SDK decoder
// at the smallest scale that keeps two source pixels per output pixel when PSRAM holds its
// store, then the area average and the usual 1-bit dithering; without PSRAM, JPEGDEC's 1/8
// picture as before.
#include <HalStorage.h>
#include <JpegToBmpConverter.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <tuple>
#include <vector>

namespace {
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

// The source luma (djpeg) area-averaged to w x h.
std::vector<double> reference(int w, int h) {
  const auto pgm = fixture("scene-420.pgm");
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

int32_t le32(const std::vector<uint8_t>& b, size_t at) {
  return static_cast<int32_t>(b[at] | (b[at + 1] << 8) | (b[at + 2] << 16) | (static_cast<uint32_t>(b[at + 3]) << 24));
}

// The 1-bit BMP as black and white (top-down or bottom-up rows).
std::vector<double> shown(const std::string& name, int w, int h) {
  const auto& bmp = Storage.bytes(name);
  EXPECT_GE(bmp.size(), 54u);
  EXPECT_EQ(bmp[28] | bmp[29] << 8, 1);
  EXPECT_EQ(le32(bmp, 18), w);
  EXPECT_EQ(std::abs(le32(bmp, 22)), h);
  const bool topDown = le32(bmp, 22) < 0;
  const size_t rowBytes = static_cast<size_t>((w + 31) / 32 * 4);
  const size_t data = static_cast<size_t>(le32(bmp, 10));
  EXPECT_EQ(bmp.size(), data + rowBytes * h);
  std::vector<double> out(static_cast<size_t>(w) * h);
  for (int y = 0; y < h; ++y) {
    const size_t row = data + rowBytes * static_cast<size_t>(topDown ? y : h - 1 - y);
    for (int x = 0; x < w; ++x) out[static_cast<size_t>(y) * w + x] = ((bmp[row + x / 8] >> (7 - x % 8)) & 1) ? 255 : 0;
  }
  return out;
}

// Mean tone error over 5 x 5 neighbourhoods (the eye averages 1-bit dots).
double toneError(const std::vector<double>& got, const std::vector<double>& want, int w, int h) {
  double total = 0;
  int count = 0;
  for (int y = 2; y + 2 < h; ++y)
    for (int x = 2; x + 2 < w; ++x, ++count) {
      double a = 0, b = 0;
      for (int dy = -2; dy <= 2; ++dy)
        for (int dx = -2; dx <= 2; ++dx) {
          a += got[(y + dy) * w + x + dx];
          b += want[(y + dy) * w + x + dx];
        }
      total += std::abs(a - b) / 25;
    }
  return total / count;
}

class JpegCoverThumbTest : public testing::Test {
 protected:
  void SetUp() override {
    fakeheap::reset();
    Storage.reset();
    Storage.put("progressive.jpg", fixture("scene-420.jpg"));
  }
  void TearDown() override { EXPECT_TRUE(fakeheap::live.empty()); }

  // A fill (crop) thumbnail of the source's own shape, so the reference needs no crop.
  bool convert(const char* out, int w, int h) {
    FsFile jpeg, bmp;
    if (!Storage.openFileForRead("TEST", "progressive.jpg", jpeg) || !Storage.openFileForWrite("TEST", out, bmp))
      return false;
    const bool ok = JpegToBmpConverter::jpegFileToCoverBmp(jpeg, bmp, w, h, false);
    bmp.close();
    jpeg.close();
    return ok;
  }
};

TEST_F(JpegCoverThumbTest, ProgressiveCoverBeatsTheEighthScaleWithPsram) {
  // 120 x 90 to 40 x 30: the SDK decoder keeps the full picture (1/2 would leave less
  // than two pixels per output pixel), JPEGDEC's 1/8 is 15 x 12 enlarged.
  ASSERT_TRUE(convert("sdk.bmp", 40, 30));
  const double sdk = toneError(shown("sdk.bmp", 40, 30), reference(40, 30), 40, 30);
  fakeheap::reset(false);
  ASSERT_TRUE(convert("eighth.bmp", 40, 30));
  const double eighth = toneError(shown("eighth.bmp", 40, 30), reference(40, 30), 40, 30);
  printf("1-bit thumbnail tone error: SDK %.2f, JPEGDEC 1/8 %.2f\n", sdk, eighth);
  EXPECT_LT(sdk, eighth);
}

// The Library carousel writes two sizes from one decode, at the scale the larger needs:
// the larger matches its own decode, the smaller averages at least as many pixels.
TEST_F(JpegCoverThumbTest, PairLargerOutputMatchesItsIndependentDecode) {
  FsFile jpeg, center, side;
  ASSERT_TRUE(Storage.openFileForRead("TEST", "progressive.jpg", jpeg));
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "center", center));
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "side", side));
  ASSERT_TRUE(JpegToBmpConverter::jpegFileToThumbnailPair(jpeg, {center, 40, 30}, {side, 20, 15}));
  center.close();
  side.close();
  jpeg.close();
  ASSERT_TRUE(convert("alone", 40, 30));
  EXPECT_EQ(Storage.bytes("center"), Storage.bytes("alone"));
  const double sideError = toneError(shown("side", 20, 15), reference(20, 15), 20, 15);
  fakeheap::reset(false);
  ASSERT_TRUE(convert("eighth", 20, 15));
  EXPECT_LT(sideError, toneError(shown("eighth", 20, 15), reference(20, 15), 20, 15));
}

// A sleep image takes the same way, in 2 bits: fitted, cropped and enlarged.
TEST_F(JpegCoverThumbTest, ProgressiveSleepPictureFillsItsBox) {
  for (const bool psram : {true, false}) {
    for (const auto [width, height, crop] :
         {std::tuple{40, 30, true}, {40, 60, false}, {40, 60, true}, {200, 300, true}, {240, 400, false}}) {
      fakeheap::reset(psram);
      FsFile jpeg, bmp;
      ASSERT_TRUE(Storage.openFileForRead("TEST", "progressive.jpg", jpeg));
      ASSERT_TRUE(Storage.openFileForWrite("TEST", "picture.bmp", bmp));
      ASSERT_TRUE(JpegToBmpConverter::jpegFileToPictureBmp(jpeg, bmp, width, height, crop, ImageToneProfile::Even))
          << width << "x" << height << " crop " << crop << " psram " << psram;
      bmp.close();
      jpeg.close();
      const auto& bytes = Storage.bytes("picture.bmp");
      const int outHeight = crop ? height : width * 90 / 120;
      EXPECT_EQ(bytes[28], 2);
      EXPECT_EQ(le32(bytes, 18), width);
      EXPECT_EQ(le32(bytes, 22), -outHeight);
      EXPECT_EQ(bytes.size(), 70u + static_cast<size_t>((width * 2 + 31) / 32 * 4) * outHeight);
    }
  }
}

TEST_F(JpegCoverThumbTest, StoreAllocationFailureFallsBackToTheEighthScale) {
  fakeheap::external.failOnAttempt = 1;
  ASSERT_TRUE(convert("fallback.bmp", 40, 30));
  fakeheap::reset(false);
  ASSERT_TRUE(convert("eighth.bmp", 40, 30));
  EXPECT_EQ(Storage.bytes("fallback.bmp"), Storage.bytes("eighth.bmp"));
}
}  // namespace
