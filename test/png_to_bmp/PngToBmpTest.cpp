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
