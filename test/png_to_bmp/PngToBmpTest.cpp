// PNG covers cropped in height (Home and Library thumbnails, full-screen sleep covers): the
// rows above the crop are not drawn, but the next row's filter still reads them.
#include <PngToBmpConverter.h>
#include <Print.h>
#include <gtest/gtest.h>
#include <zlib.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {
enum Filter : uint8_t { None, Sub, Up, Average, Paeth };

constexpr int WIDTH = 40;
constexpr int HEIGHT = 120;

class Output final : public Print {
 public:
  std::vector<uint8_t> bytes;
  size_t room = SIZE_MAX;
  size_t write(uint8_t value) override { return write(&value, 1); }
  size_t write(const uint8_t* data, size_t count) override {
    count = std::min(count, room - std::min(room, bytes.size()));
    bytes.insert(bytes.end(), data, data + count);
    return count;
  }
};

void be32(std::vector<uint8_t>& out, const uint32_t value) {
  for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<uint8_t>(value >> shift));
}

void chunk(std::vector<uint8_t>& out, const char* type, const std::vector<uint8_t>& data) {
  be32(out, static_cast<uint32_t>(data.size()));
  const size_t start = out.size();
  out.insert(out.end(), type, type + 4);
  out.insert(out.end(), data.begin(), data.end());
  be32(out, static_cast<uint32_t>(crc32(0, out.data() + start, static_cast<uInt>(out.size() - start))));
}

int predict(const Filter filter, const int left, const int up, const int upLeft) {
  switch (filter) {
    case None:
      return 0;
    case Sub:
      return left;
    case Up:
      return up;
    case Average:
      return (left + up) / 2;
    case Paeth: {
      const int p = left + up - upLeft;
      const int a = std::abs(p - left), b = std::abs(p - up), c = std::abs(p - upLeft);
      return a <= b && a <= c ? left : b <= c ? up : upLeft;
    }
  }
  return 0;
}

// The same grayscale picture whatever the filter: only its encoding differs.
std::vector<uint8_t> png(const Filter filter) {
  const auto pixel = [](const int x, const int y) {
    return x < 0 || y < 0 ? 0 : (x * 5 + y * 2 + (y / 7 % 2) * 60) % 256;
  };
  std::vector<uint8_t> raw;
  for (int y = 0; y < HEIGHT; ++y) {
    raw.push_back(filter);
    for (int x = 0; x < WIDTH; ++x) {
      raw.push_back(
          static_cast<uint8_t>(pixel(x, y) - predict(filter, pixel(x - 1, y), pixel(x, y - 1), pixel(x - 1, y - 1))));
    }
  }
  uLongf size = compressBound(raw.size());
  std::vector<uint8_t> packed(size);
  EXPECT_EQ(compress(packed.data(), &size, raw.data(), raw.size()), Z_OK);
  packed.resize(size);

  std::vector<uint8_t> out = {137, 80, 78, 71, 13, 10, 26, 10};
  std::vector<uint8_t> header;
  be32(header, WIDTH);
  be32(header, HEIGHT);
  header.insert(header.end(), {8, 0, 0, 0, 0});
  chunk(out, "IHDR", header);
  chunk(out, "IDAT", packed);
  chunk(out, "IEND", {});
  return out;
}

class PngToBmpTest : public ::testing::TestWithParam<Filter> {
 protected:
  std::filesystem::path path;
  void SetUp() override {
    std::string name = ::testing::UnitTest::GetInstance()->current_test_info()->name();
    for (char& c : name) {
      if (c == '/') c = '_';
    }
    path = std::filesystem::temp_directory_path() / ("orbitink-png-bmp-" + name);
  }
  void TearDown() override { std::filesystem::remove(path); }

  template <typename Convert>
  std::vector<uint8_t> convert(const Filter filter, Convert&& run) {
    const auto bytes = png(filter);
    {
      std::ofstream out(path, std::ios::binary);
      out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    HalFile file;
    Output out;
    EXPECT_TRUE(file.open(path.c_str(), "rb"));
    EXPECT_TRUE(run(file, out));
    return out.bytes;
  }
};

TEST_P(PngToBmpTest, ThumbnailCroppedInHeightIgnoresTheRowFilter) {
  const auto run = [](HalFile& file, Print& out) { return PngToBmpConverter::pngFileToCoverBmp(file, out, 32, 32); };
  EXPECT_EQ(convert(GetParam(), run), convert(None, run));
}

TEST_P(PngToBmpTest, FullCoverIgnoresTheRowFilter) {
  for (const bool crop : {false, true}) {
    const auto run = [crop](HalFile& file, Print& out) {
      return PngToBmpConverter::pngFileToBmpStream(file, out, crop);
    };
    EXPECT_EQ(convert(GetParam(), run), convert(None, run)) << "crop " << crop;
  }
}

std::string filterName(const ::testing::TestParamInfo<Filter>& info) {
  constexpr const char* names[] = {"None", "Sub", "Up", "Average", "Paeth"};
  return names[info.param];
}

INSTANTIATE_TEST_SUITE_P(Filters, PngToBmpTest, ::testing::Values(Sub, Up, Average, Paeth), filterName);

TEST(PngToBmpHeaderTest, AcceptsOnlyTheDepthsPngDefines) {
  const auto path = std::filesystem::temp_directory_path() / "orbitink-png-bmp-depths";
  // Enough for one row of 16-bit RGBA, the longest.
  const std::vector<uint8_t> raw(1 + WIDTH * 8);
  uLongf size = compressBound(raw.size());
  std::vector<uint8_t> packed(size);
  ASSERT_EQ(compress(packed.data(), &size, raw.data(), raw.size()), Z_OK);
  packed.resize(size);

  for (int type = 0; type <= 7; ++type) {
    for (int depth = 0; depth <= 17; ++depth) {
      const bool packedDepth = depth == 1 || depth == 2 || depth == 4;
      const bool valid = type == 0   ? packedDepth || depth == 8 || depth == 16
                         : type == 3 ? packedDepth || depth == 8
                                     : (type == 2 || type == 4 || type == 6) && (depth == 8 || depth == 16);
      std::vector<uint8_t> bytes = {137, 80, 78, 71, 13, 10, 26, 10};
      std::vector<uint8_t> header;
      be32(header, WIDTH);
      be32(header, 1);
      header.insert(header.end(), {static_cast<uint8_t>(depth), static_cast<uint8_t>(type), 0, 0, 0});
      chunk(bytes, "IHDR", header);
      if (type == 3) chunk(bytes, "PLTE", std::vector<uint8_t>(768));
      chunk(bytes, "IDAT", packed);
      chunk(bytes, "IEND", {});
      {
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
      }
      HalFile file;
      Output out;
      ASSERT_TRUE(file.open(path.c_str(), "rb"));
      EXPECT_EQ(PngToBmpConverter::pngFileToCoverBmp(file, out, 32, 32), valid)
          << "type " << type << " depth " << depth;
      EXPECT_EQ(PngToBmpConverter::lastFailureWasBadImage(), !valid);
    }
  }
  std::filesystem::remove(path);
}

// An 8-bit PNG of any color type, unfiltered.
std::vector<uint8_t> plainPng(const int width, const int height, const uint8_t type, const std::vector<uint8_t>& pixels,
                              const std::vector<uint8_t>& palette = {}, const std::vector<uint8_t>& alpha = {}) {
  const size_t rowBytes = pixels.size() / height;
  std::vector<uint8_t> raw;
  for (int y = 0; y < height; ++y) {
    raw.push_back(None);
    raw.insert(raw.end(), pixels.begin() + y * rowBytes, pixels.begin() + (y + 1) * rowBytes);
  }
  uLongf size = compressBound(raw.size());
  std::vector<uint8_t> packed(size);
  EXPECT_EQ(compress2(packed.data(), &size, raw.data(), raw.size(), 1), Z_OK);
  packed.resize(size);
  std::vector<uint8_t> out = {137, 80, 78, 71, 13, 10, 26, 10};
  std::vector<uint8_t> header;
  be32(header, width);
  be32(header, height);
  header.insert(header.end(), {8, type, 0, 0, 0});
  chunk(out, "IHDR", header);
  if (!palette.empty()) chunk(out, "PLTE", palette);
  if (!alpha.empty()) chunk(out, "tRNS", alpha);
  chunk(out, "IDAT", packed);
  chunk(out, "IEND", {});
  return out;
}

struct Picture {
  bool ok = false;
  int width = 0, height = 0;
  std::vector<uint8_t> bytes;
  int level(const int x, const int y) const {
    const size_t rowBytes = (width * 2 + 31) / 32 * 4;
    return bytes[70 + y * rowBytes + x / 4] >> (6 - x % 4 * 2) & 3;
  }
};

Picture picture(const std::vector<uint8_t>& bytes, const int width, const int height, const bool crop) {
  // One file per case: CTest runs the cases at the same time, each in its own process.
  const auto path =
      std::filesystem::temp_directory_path() /
      (std::string("orbitink-png-bmp-picture-") + ::testing::UnitTest::GetInstance()->current_test_info()->name());
  std::ofstream(path, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  HalFile file;
  Output out;
  EXPECT_TRUE(file.open(path.c_str(), "rb"));
  Picture result;
  result.ok = PngToBmpConverter::pngFileToPictureBmp(file, out, width, height, crop, ImageToneProfile::Legacy);
  std::filesystem::remove(path);
  result.bytes = out.bytes;
  if (result.ok) {
    result.width = out.bytes[18] | out.bytes[19] << 8;
    result.height = -static_cast<int32_t>(out.bytes[22] | out.bytes[23] << 8 | out.bytes[24] << 16 |
                                          static_cast<uint32_t>(out.bytes[25]) << 24);
    EXPECT_EQ(out.bytes.size(), 70u + (result.width * 2 + 31) / 32 * 4 * result.height);
  }
  return result;
}

// The share of white in columns [from, to) of a cover thumbnail of the picture's own size.
double coverWhite(const std::vector<uint8_t>& bytes, const int from, const int to) {
  const auto path =
      std::filesystem::temp_directory_path() /
      (std::string("orbitink-png-cover-") + ::testing::UnitTest::GetInstance()->current_test_info()->name());
  std::ofstream(path, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  HalFile file;
  Output out;
  EXPECT_TRUE(file.open(path.c_str(), "rb"));
  constexpr int size = 40;
  const bool ok = PngToBmpConverter::pngFileToCoverBmp(file, out, size, size);
  std::filesystem::remove(path);
  EXPECT_TRUE(ok);
  if (!ok) return -1;
  const int bits = out.bytes[28];
  const size_t start = out.bytes[10] | out.bytes[11] << 8;
  const size_t rowBytes = (size * bits + 31) / 32 * 4;
  int total = 0;
  for (int y = 0; y < size; ++y) {
    for (int x = from; x < to; ++x) {
      const int at = x * bits;
      total += out.bytes[start + y * rowBytes + at / 8] >> (8 - bits - at % 8) & ((1 << bits) - 1);
    }
  }
  return total / static_cast<double>((to - from) * size * ((1 << bits) - 1));
}

TEST(PngSleepPicture, TransparentPartsAreWhite) {
  // Left half transparent, right half opaque, all black.
  constexpr int size = 40;
  std::vector<uint8_t> grayAlpha, rgba, indexed, gray, rgb;
  for (int i = 0; i < size * size; ++i) {
    const bool opaque = i % size >= size / 2;
    grayAlpha.insert(grayAlpha.end(), {0, static_cast<uint8_t>(opaque ? 255 : 0)});
    rgba.insert(rgba.end(), {0, 0, 0, static_cast<uint8_t>(opaque ? 255 : 0)});
    indexed.push_back(opaque);
    gray.push_back(opaque ? 0 : 9);
    rgb.insert(rgb.end(), {0, 0, static_cast<uint8_t>(opaque ? 0 : 9)});
  }
  for (const auto& png :
       {plainPng(size, size, 4, grayAlpha), plainPng(size, size, 6, rgba),
        plainPng(size, size, 3, indexed, {0, 0, 0, 0, 0, 0}, {0}), plainPng(size, size, 0, gray, {}, {0, 9}),
        plainPng(size, size, 2, rgb, {}, {0, 0, 0, 0, 0, 9})}) {
    for (const int target : {20, size, 90}) {
      const auto shown = picture(png, target, target, true);
      ASSERT_TRUE(shown.ok);
      EXPECT_EQ(shown.level(target / 8, target / 2), 3) << target;
      EXPECT_EQ(shown.level(target * 7 / 8, target / 2), 0) << target;
    }
    EXPECT_NEAR(coverWhite(png, 0, size / 2), 1, 0.01);
    EXPECT_NEAR(coverWhite(png, size / 2, size), 0, 0.01);
  }
}

// The expected grays are those of ITU-R BT.601 (0.299 R + 0.587 G + 0.114 B), which JPEG uses:
// the same cover must not be lighter as a PNG than as a JPEG.
TEST(PngToBmp, ColorsWeighAsInJpeg) {
  constexpr int size = 40;
  const struct {
    std::vector<uint8_t> color;
    uint8_t gray;
  } cases[] = {{{255, 0, 0}, 76}, {{0, 255, 0}, 150}, {{0, 0, 255}, 29}, {{255, 255, 0}, 226}, {{0, 255, 255}, 179}};
  for (const auto& [color, gray] : cases) {
    std::vector<uint8_t> rgb, rgba;
    for (int i = 0; i < size * size; ++i) {
      rgb.insert(rgb.end(), color.begin(), color.end());
      rgba.insert(rgba.end(), color.begin(), color.end());
      rgba.push_back(255);
    }
    const double expected = coverWhite(plainPng(size, size, 0, std::vector<uint8_t>(size * size, gray)), 0, size);
    for (const auto& png : {plainPng(size, size, 2, rgb), plainPng(size, size, 6, rgba),
                            plainPng(size, size, 3, std::vector<uint8_t>(size * size), color)}) {
      EXPECT_NEAR(coverWhite(png, 0, size), expected, 0.03) << static_cast<int>(gray);
    }
  }
}

TEST(PngSleepPicture, FitKeepsTheShapeAndReachesTheEdge) {
  for (const auto [width, height] : {std::pair{1080, 1503}, {300, 200}, {200, 300}, {552, 768}, {1, 400}, {400, 1}}) {
    const auto shown = picture(plainPng(width, height, 0, std::vector<uint8_t>(width * height)), 552, 768, false);
    ASSERT_TRUE(shown.ok) << width << "x" << height;
    EXPECT_TRUE(shown.width == 552 || shown.height == 768) << shown.width << "x" << shown.height;
    EXPECT_LE(shown.width, 552);
    EXPECT_LE(shown.height, 768);
    EXPECT_EQ(shown.level(0, 0), 0);
    EXPECT_EQ(shown.level(shown.width - 1, shown.height - 1), 0);
  }
}

TEST(PngSleepPicture, EnlargesAGradientWithoutSteps) {
  // 16 columns from black to white, enlarged 32 times: the dither changes within a source column.
  std::vector<uint8_t> ramp;
  for (int i = 0; i < 16 * 16; ++i) ramp.push_back(static_cast<uint8_t>(i % 16 * 17));
  const auto shown = picture(plainPng(16, 16, 0, ramp), 512, 512, true);
  ASSERT_TRUE(shown.ok);
  const auto mean = [&](const int from) {
    int total = 0;
    for (int y = 128; y < 384; ++y)
      for (int x = from; x < from + 8; ++x) total += shown.level(x, y);
    return total / (256.0 * 8);
  };
  for (int x = 64; x + 8 < 448; x += 8) EXPECT_GE(mean(x + 8) + 0.12, mean(x)) << x;
  EXPECT_GT(mean(280), mean(256) + 0.05) << "a source column is a flat step";
}

TEST(PngSleepPicture, AcceptsA4KWallpaperThatACoverMayNotBe) {
  const auto tall = plainPng(2160, 3840, 0, std::vector<uint8_t>(2160 * 3840, 255));
  const auto shown = picture(tall, 552, 768, true);
  ASSERT_TRUE(shown.ok);
  EXPECT_EQ(shown.width, 552);
  EXPECT_EQ(shown.height, 768);
  EXPECT_EQ(shown.level(551, 767), 3);
  EXPECT_FALSE(picture(plainPng(4097, 2, 0, std::vector<uint8_t>(4097 * 2)), 552, 768, true).ok);
  auto cut = tall;
  cut.resize(cut.size() / 2);
  EXPECT_FALSE(picture(cut, 552, 768, true).ok);
}

// A full card used to pass for a success, and a card error for a bad picture.
TEST(PngToBmp, ACardErrorIsNeitherASuccessNorABadPicture) {
  const auto path = std::filesystem::temp_directory_path() / "orbitink-png-bmp-card";
  const auto bytes = png(Up);
  {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  }
  for (const int size : {32, HEIGHT}) {
    HalFile file;
    Output full;
    full.room = 100;
    ASSERT_TRUE(file.open(path.c_str(), "rb"));
    EXPECT_FALSE(PngToBmpConverter::pngFileToCoverBmp(file, full, size == 32 ? 32 : WIDTH, size));
    EXPECT_FALSE(PngToBmpConverter::lastFailureWasBadImage());
  }
  for (int call = 0; call < 9; ++call) {
    HalFile file;
    Output out;
    ASSERT_TRUE(file.open(path.c_str(), "rb"));
    HalFileTest::readsBeforeError = call;
    if (!PngToBmpConverter::pngFileToCoverBmp(file, out, 32, 32)) {
      EXPECT_FALSE(PngToBmpConverter::lastFailureWasBadImage()) << "read " << call;
    }
    HalFileTest::readsBeforeError = -1;
  }
  std::filesystem::remove(path);
}
}  // namespace
