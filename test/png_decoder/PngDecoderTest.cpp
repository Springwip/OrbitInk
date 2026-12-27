#include <PNGdec.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

// Input checks added to the pinned PNGdec by scripts/patch_pngdec.py.
namespace {
using Bytes = std::vector<uint8_t>;

constexpr int WIDTH = 16;
constexpr int HEIGHT = 16;

void append32(Bytes& out, const uint32_t value) {
  for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<uint8_t>(value >> shift));
}

uint32_t crcOf(const uint8_t* data, const size_t size) {
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < size; ++i) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320u : 0);
  }
  return ~crc;
}

void appendChunk(Bytes& out, const char* type, const Bytes& data) {
  append32(out, static_cast<uint32_t>(data.size()));
  const size_t start = out.size();
  out.insert(out.end(), type, type + 4);
  out.insert(out.end(), data.begin(), data.end());
  append32(out, crcOf(out.data() + start, out.size() - start));
}

// Unfiltered palette rows in one stored deflate block.
Bytes imageData(const int rows) {
  Bytes raw;
  for (int y = 0; y < rows; ++y) {
    raw.push_back(0);
    for (int x = 0; x < WIDTH; ++x) raw.push_back(static_cast<uint8_t>(x));
  }
  const auto size = static_cast<uint16_t>(raw.size());
  Bytes out{0x78,
            0x01,
            0x01,
            static_cast<uint8_t>(size),
            static_cast<uint8_t>(size >> 8),
            static_cast<uint8_t>(~size),
            static_cast<uint8_t>(~size >> 8)};
  uint32_t a = 1;
  uint32_t b = 0;
  for (const uint8_t byte : raw) {
    a = (a + byte) % 65521;
    b = (b + a) % 65521;
  }
  out.insert(out.end(), raw.begin(), raw.end());
  append32(out, (b << 16) | a);
  return out;
}

Bytes withHeader(const uint32_t width, const uint32_t height, const uint8_t depth, const uint8_t type) {
  Bytes png{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
  Bytes header;
  append32(header, width);
  append32(header, height);
  header.insert(header.end(), {depth, type, 0, 0, 0});
  appendChunk(png, "IHDR", header);
  return png;
}

Bytes palettePng(const size_t paletteBytes, const size_t transparencyBytes, const int rows = HEIGHT) {
  Bytes png = withHeader(WIDTH, HEIGHT, 8, PNG_PIXEL_INDEXED);
  appendChunk(png, "PLTE", Bytes(paletteBytes, 0x40));
  if (transparencyBytes) appendChunk(png, "tRNS", Bytes(transparencyBytes, 0x80));
  appendChunk(png, "IDAT", imageData(rows));
  appendChunk(png, "IEND", {});
  return png;
}

struct Rows {
  int count{0};
  int last{-1};
  bool hasAlpha{false};
  uint8_t alpha{0};
};

int countRow(PNGDRAW* draw) {
  auto& rows = *static_cast<Rows*>(draw->pUser);
  ++rows.count;
  rows.last = draw->y;
  rows.hasAlpha = draw->iHasAlpha != 0;
  rows.alpha = draw->pPalette[768];
  return 1;
}

int decode(Bytes png, Rows& rows) {
  const auto decoder = std::make_unique<PNG>();
  EXPECT_EQ(decoder->openRAM(png.data(), static_cast<int>(png.size()), countRow), PNG_SUCCESS);
  const int result = decoder->decode(&rows, 0);
  decoder->close();
  return result;
}

TEST(PngDecoderTest, DecodesTheLargestPaletteAndTransparency) {
  Rows rows;
  EXPECT_EQ(decode(palettePng(768, 256), rows), PNG_SUCCESS);
  EXPECT_EQ(rows.count, HEIGHT);
  EXPECT_TRUE(rows.hasAlpha);
  EXPECT_EQ(rows.alpha, 0x80);
}

TEST(PngDecoderTest, SkipsAPaletteLongerThanItsTable) {
  Rows rows;
  EXPECT_EQ(decode(palettePng(1500, 0), rows), PNG_SUCCESS);
  EXPECT_EQ(rows.count, HEIGHT);
  EXPECT_EQ(rows.alpha, 0xFF);
}

TEST(PngDecoderTest, SkipsATransparencyLongerThanItsTable) {
  Rows rows;
  EXPECT_EQ(decode(palettePng(768, 700), rows), PNG_SUCCESS);
  EXPECT_EQ(rows.count, HEIGHT);
  EXPECT_FALSE(rows.hasAlpha);
}

// The sleep overlay opens images of any size: only the decoder checks that two rows fit.
TEST(PngDecoderTest, OpensOnlyTheRowsItCanHold) {
  const auto open = [](const uint32_t width, const uint32_t height, const uint8_t depth, const uint8_t type) {
    Bytes png = withHeader(width, height, depth, type);
    return std::make_unique<PNG>()->openRAM(png.data(), static_cast<int>(png.size()), countRow);
  };
  EXPECT_EQ(open(2048, 1, 8, PNG_PIXEL_TRUECOLOR_ALPHA), PNG_SUCCESS);
  EXPECT_EQ(open(4000, 1, 8, PNG_PIXEL_GRAYSCALE), PNG_SUCCESS);
  EXPECT_EQ(open(3000, 1, 8, PNG_PIXEL_TRUECOLOR_ALPHA), PNG_TOO_BIG);
  EXPECT_EQ(open(4000, 1, 8, PNG_PIXEL_TRUECOLOR), PNG_TOO_BIG);
  EXPECT_EQ(open(0x20000001, 1, 8, PNG_PIXEL_TRUECOLOR_ALPHA), PNG_TOO_BIG);
  EXPECT_EQ(open(0, 1, 8, PNG_PIXEL_GRAYSCALE), PNG_TOO_BIG);
  EXPECT_EQ(open(16, 1, 8, 5), PNG_INVALID_FILE);
  EXPECT_EQ(open(16, 1, 3, PNG_PIXEL_GRAYSCALE), PNG_INVALID_FILE);
}

TEST(PngDecoderTest, RefusesAChunkLongerThanTheFile) {
  Bytes png = withHeader(WIDTH, HEIGHT, 8, PNG_PIXEL_GRAYSCALE);
  const size_t length = png.size();
  appendChunk(png, "tIME", Bytes(64, 0));
  png[length] = 0x7F;
  png[length + 1] = png[length + 2] = png[length + 3] = 0xFF;
  Rows rows;
  EXPECT_NE(decode(png, rows), PNG_SUCCESS);
  EXPECT_EQ(rows.count, 0);
}

TEST(PngDecoderTest, StopsAtTheEndOfATruncatedFile) {
  Bytes png = palettePng(768, 0);
  png.resize(png.size() - 60);  // Inside IDAT: its length still passes the check against the file size.
  Rows rows;
  EXPECT_NE(decode(png, rows), PNG_SUCCESS);
  EXPECT_LT(rows.count, HEIGHT);
}

TEST(PngDecoderTest, IgnoresRowsPastTheImageHeight) {
  Rows rows;
  EXPECT_EQ(decode(palettePng(768, 0, HEIGHT * 4), rows), PNG_SUCCESS);
  EXPECT_EQ(rows.count, HEIGHT);
  EXPECT_EQ(rows.last, HEIGHT - 1);
}
}  // namespace
