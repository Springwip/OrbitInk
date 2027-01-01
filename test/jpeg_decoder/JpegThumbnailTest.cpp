#include <Arduino.h>
#include <JpegToBmpConverter.h>
#include <gtest/gtest.h>

#include <fstream>
#include <iterator>
#include <vector>

namespace {
class JpegThumbnailTest : public ::testing::TestWithParam<const char*> {};

TEST_P(JpegThumbnailTest, BothCarouselOutputsMatchIndependentDecodes) {
  std::ifstream input(std::string(JPEG_FIXTURE_DIR) + "/" + GetParam() + ".jpg", std::ios::binary);
  ASSERT_TRUE(input.is_open());
  Storage.reset();
  Storage.put("cover", {std::istreambuf_iterator<char>(input), {}});
  FsFile jpeg, center, side;
  ASSERT_TRUE(Storage.openFileForRead("TEST", "cover", jpeg));
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "center", center));
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "side", side));
  ASSERT_TRUE(JpegToBmpConverter::jpegFileToThumbnailPair(jpeg, {center, 296, 468}, {side, 200, 390}));
  center.close();
  side.close();
  const auto pairReads = Storage.readCalls("cover");
  FsFile single;
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "single", single));
  ASSERT_TRUE(JpegToBmpConverter::jpegFileToCoverBmp(jpeg, single, 296, 468));
  single.close();
  EXPECT_EQ(Storage.readCalls("cover") - pairReads, pairReads);
  EXPECT_EQ(Storage.bytes("center"), Storage.bytes("single"));
  EXPECT_EQ(Storage.bytes("center").size(), 62u + 40u * 468);
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "single", single));
  ASSERT_TRUE(JpegToBmpConverter::jpegFileToCoverBmp(jpeg, single, 200, 390));
  single.close();
  EXPECT_EQ(Storage.bytes("side"), Storage.bytes("single"));
  EXPECT_EQ(Storage.bytes("side").size(), 62u + 28u * 390);
  jpeg.close();
}

TEST(JpegThumbnailWrites, ReportsFailureWhenSecondOutputRunsOutOfSpace) {
  std::ifstream input(std::string(JPEG_FIXTURE_DIR) + "/baseline-422.jpg", std::ios::binary);
  ASSERT_TRUE(input.is_open());
  Storage.reset();
  Storage.put("cover", {std::istreambuf_iterator<char>(input), {}});
  FsFile jpeg, center, side;
  ASSERT_TRUE(Storage.openFileForRead("TEST", "cover", jpeg));
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "center", center));
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "side", side));
  Storage.failWritesAt("side", 100);
  EXPECT_FALSE(JpegToBmpConverter::jpegFileToThumbnailPair(jpeg, {center, 296, 468}, {side, 200, 390}));
  center.close();
  side.close();
  jpeg.close();
}

// Only a failure caused by the image is reported as such: the Home thumbnail keeps a
// failure marker for those alone (Epub::thumbFailurePath).
TEST(JpegThumbnailFailures, ReportsBadImageOnlyForTheImagesOwnFailures) {
  std::ifstream input(std::string(JPEG_FIXTURE_DIR) + "/baseline-422.jpg", std::ios::binary);
  ASSERT_TRUE(input.is_open());
  Storage.reset();
  Storage.put("cover", {std::istreambuf_iterator<char>(input), {}});
  std::vector<uint8_t> garbage{0xFF, 0xD8, 0xFF, 0xE0};
  for (int i = 0; i < 100; ++i) garbage.insert(garbage.end(), {'g', 'a', 'r', 'b', 'a', 'g', 'e'});
  Storage.put("garbage", garbage);
  FsFile jpeg, out;

  ASSERT_TRUE(Storage.openFileForRead("TEST", "garbage", jpeg));
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "out", out));
  EXPECT_FALSE(JpegToBmpConverter::jpegFileToCoverBmp(jpeg, out, 120, 182));
  EXPECT_TRUE(JpegToBmpConverter::lastFailureWasBadImage());
  jpeg.close();
  out.close();

  ASSERT_TRUE(Storage.openFileForRead("TEST", "cover", jpeg));
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "out", out));
  Storage.failWritesAt("out", 100);
  EXPECT_FALSE(JpegToBmpConverter::jpegFileToCoverBmp(jpeg, out, 120, 182));
  EXPECT_FALSE(JpegToBmpConverter::lastFailureWasBadImage()) << "a short write is not the image's fault";
  jpeg.close();
  out.close();

  ASSERT_TRUE(Storage.openFileForRead("TEST", "cover", jpeg));
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "low-memory", out));
  ESP.freeHeap = 1024;
  EXPECT_FALSE(JpegToBmpConverter::jpegFileToCoverBmp(jpeg, out, 120, 182));
  ESP.freeHeap = UINT32_MAX;
  EXPECT_FALSE(JpegToBmpConverter::lastFailureWasBadImage()) << "a lack of memory is not the image's fault";
  jpeg.close();
  out.close();

  ASSERT_TRUE(Storage.openFileForRead("TEST", "cover", jpeg));
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "good", out));
  EXPECT_TRUE(JpegToBmpConverter::jpegFileToCoverBmp(jpeg, out, 120, 182));
  EXPECT_FALSE(JpegToBmpConverter::lastFailureWasBadImage());
  jpeg.close();
  out.close();
}

// It used to come out as noise, and no later try could do better.
TEST(JpegThumbnailFailures, RefusesACmykPicture) {
  std::ifstream input(std::string(JPEG_FIXTURE_DIR) + "/cmyk.jpg", std::ios::binary);
  ASSERT_TRUE(input.is_open());
  Storage.reset();
  Storage.put("cover", {std::istreambuf_iterator<char>(input), {}});
  FsFile jpeg, out;
  ASSERT_TRUE(Storage.openFileForRead("TEST", "cover", jpeg));
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "out", out));
  EXPECT_FALSE(JpegToBmpConverter::jpegFileToCoverBmp(jpeg, out, 24, 40));
  EXPECT_TRUE(JpegToBmpConverter::lastFailureWasBadImage());
  jpeg.close();
  out.close();
}

// A sleep picture: 2 bits, with the left half black and the right half white in the fixture.
TEST(JpegSleepPicture, AcceptsAPhoneSizedPhoto) {
  std::ifstream input(std::string(JPEG_FIXTURE_DIR) + "/photo-4032x3024.jpg", std::ios::binary);
  ASSERT_TRUE(input.is_open());
  const std::vector<uint8_t> photo{std::istreambuf_iterator<char>(input), {}};
  Storage.reset();
  Storage.put("photo", photo);
  Storage.put("cut", {photo.begin(), photo.begin() + 300});
  const auto convert = [](const char* source, const int width, const int height, const bool crop) {
    FsFile jpeg, out;
    EXPECT_TRUE(Storage.openFileForRead("TEST", source, jpeg));
    EXPECT_TRUE(Storage.openFileForWrite("TEST", "out", out));
    const bool ok = JpegToBmpConverter::jpegFileToPictureBmp(jpeg, out, width, height, crop, ImageToneProfile::Legacy);
    jpeg.close();
    out.close();
    return ok;
  };
  // 552 x 768 and 684 x 1216: the two readers' screens; 2500: no reduced scale.
  for (const auto [width, height] : {std::pair{552, 768}, {684, 1216}, {2500, 1875}}) {
    for (const bool crop : {true, false}) {
      ASSERT_TRUE(convert("photo", width, height, crop));
      const auto& bmp = Storage.bytes("out");
      const int w = bmp[18] | bmp[19] << 8;
      const int h = -static_cast<int16_t>(bmp[22] | bmp[23] << 8);
      EXPECT_EQ(w, width);
      EXPECT_EQ(h, crop ? height : 3024 * width / 4032);
      const size_t rowBytes = (w * 2 + 31) / 32 * 4;
      ASSERT_EQ(bmp.size(), 70 + rowBytes * h);
      for (const int y : {0, h / 2, h - 1}) {
        EXPECT_EQ(bmp[70 + y * rowBytes], 0x00) << w << "x" << h << " row " << y;
        EXPECT_EQ(bmp[70 + y * rowBytes + w / 4 - 1], 0xFF) << w << "x" << h << " row " << y;
      }
    }
  }
  FsFile jpeg, out;
  ASSERT_TRUE(Storage.openFileForRead("TEST", "photo", jpeg));
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "out", out));
  EXPECT_FALSE(JpegToBmpConverter::jpegFileToBmpStream(jpeg, out)) << "a book cover keeps its limit";
  jpeg.close();
  out.close();
  EXPECT_FALSE(convert("cut", 552, 768, true));
}

INSTANTIATE_TEST_SUITE_P(Covers, JpegThumbnailTest,
                         ::testing::Values("baseline-422", "interleaved-420", "luma-422-wide"));
}  // namespace
