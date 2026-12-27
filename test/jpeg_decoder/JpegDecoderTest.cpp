#include <JPEGDEC.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace {
struct DecodedImage {
  int width;
  int height;
  std::vector<uint8_t> pixels;
  std::vector<int> visits;
};

int collectPixels(JPEGDRAW* draw) {
  auto& image = *static_cast<DecodedImage*>(draw->pUser);
  const auto* pixels = reinterpret_cast<const uint8_t*>(draw->pPixels);
  for (int y = 0; y < draw->iHeight; ++y) {
    for (int x = 0; x < draw->iWidthUsed; ++x) {
      const int dstX = draw->x + x;
      const int dstY = draw->y + y;
      if (dstX < 0 || dstX >= image.width || dstY < 0 || dstY >= image.height) {
        ADD_FAILURE() << "JPEG callback outside output bounds";
        return 0;
      }
      const size_t index = static_cast<size_t>(dstY) * image.width + dstX;
      image.pixels[index] = pixels[y * draw->iWidth + x];
      ++image.visits[index];
    }
  }
  return 1;
}

std::vector<uint8_t> readFixture(const std::string& name) {
  std::ifstream file(std::string(JPEG_FIXTURE_DIR) + "/" + name + ".jpg", std::ios::binary);
  return {std::istreambuf_iterator<char>(file), {}};
}

class JpegDecoderTest : public ::testing::TestWithParam<const char*> {};

TEST_P(JpegDecoderTest, KeepsStripeColumnsAlignedAcrossRows) {
  std::vector<uint8_t> bytes = readFixture(GetParam());
  ASSERT_FALSE(bytes.empty());
  JPEGDEC decoder;
  ASSERT_EQ(decoder.openRAM(bytes.data(), static_cast<int>(bytes.size()), collectPixels), 1);
  const int width = (decoder.getWidth() + 7) / 8;
  const int height = (decoder.getHeight() + 7) / 8;
  DecodedImage image{width, height, std::vector<uint8_t>(width * height), std::vector<int>(width * height)};
  decoder.setPixelType(EIGHT_BIT_GRAYSCALE);
  decoder.setUserPointer(&image);
  ASSERT_EQ(decoder.decode(0, 0, JPEG_SCALE_EIGHTH), 1);
  decoder.close();

  constexpr std::array<int, 3> levels{32, 128, 224};
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const size_t index = static_cast<size_t>(y) * width + x;
      ASSERT_EQ(image.visits[index], 1) << "at " << x << "," << y;
      ASSERT_NEAR(image.pixels[index], levels[x % levels.size()], 2) << "at " << x << "," << y;
    }
  }
}

INSTANTIATE_TEST_SUITE_P(ScanLayouts, JpegDecoderTest,
                         ::testing::Values("luma-422", "luma-420", "luma-440", "luma-444", "luma-422-partial",
                                           "luma-422-wide", "interleaved-422", "interleaved-420", "baseline-422"));

// Input checks added to the pinned JPEGDEC by scripts/jpegdec_patches/0005.
int ignorePixels(JPEGDRAW*) { return 1; }

// Offset of the marker's length field.
size_t segment(const std::vector<uint8_t>& bytes, const uint8_t marker) {
  const std::array<uint8_t, 2> pattern{0xFF, marker};
  const auto found = std::search(bytes.begin(), bytes.end(), pattern.begin(), pattern.end());
  EXPECT_NE(found, bytes.end());
  return static_cast<size_t>(found - bytes.begin()) + 2;
}

// Returns JPEG_SUCCESS, or the error of the open or of the decode.
int decodeError(std::vector<uint8_t> bytes) {
  const auto decoder = std::make_unique<JPEGDEC>();
  if (decoder->openRAM(bytes.data(), static_cast<int>(bytes.size()), ignorePixels) == 1) {
    decoder->setPixelType(EIGHT_BIT_GRAYSCALE);
    decoder->decode(0, 0, 0);
  }
  const int error = decoder->getLastError();
  decoder->close();
  return error;
}

TEST(JpegInputTest, RefusesMoreComponentsThanItStores) {
  auto bytes = readFixture("baseline-422");
  constexpr int EXTRA = 60;
  const size_t length = segment(bytes, 0xC0);
  bytes[length + 1] = static_cast<uint8_t>(bytes[length + 1] + EXTRA * 3);
  bytes[length + 7] = static_cast<uint8_t>(bytes[length + 7] + EXTRA);
  bytes.insert(bytes.begin() + length + 17, EXTRA * 3, 0);
  EXPECT_EQ(decodeError(bytes), JPEG_DECODE_ERROR);
}

TEST(JpegInputTest, RefusesASamplingFactorWithoutAnMcuSize) {
  auto bytes = readFixture("baseline-422");
  bytes[segment(bytes, 0xC0) + 9] = 0x41;  // 4:1:1, valid but not supported.
  EXPECT_EQ(decodeError(bytes), JPEG_UNSUPPORTED_FEATURE);
}

TEST(JpegInputTest, RefusesAHuffmanTableItDoesNotStore) {
  auto bytes = readFixture("baseline-422");
  bytes[segment(bytes, 0xDA) + 4] = 0x20;  // DC table 2 for the first component.
  EXPECT_EQ(decodeError(bytes), JPEG_DECODE_ERROR);
}

TEST(JpegInputTest, IgnoresAnExifDirectoryOutsideOfTheHeader) {
  auto bytes = readFixture("baseline-422");
  const std::array<uint8_t, 34> exif{0xFF, 0xE1, 0x00, 0x20, 'E',  'x',  'i',  'f',  0, 0,
                                     'M',  'M',  0x00, 0x2A, 0x7F, 0x00, 0x00, 0x00, 0, 1};
  bytes.insert(bytes.begin() + 2, exif.begin(), exif.end());
  EXPECT_EQ(decodeError(bytes), JPEG_SUCCESS);
}
}  // namespace
