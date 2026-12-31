// A GIF of a book page, from the file on the card to its pixel cache.
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <gtest/gtest.h>

#include <limits>
#include <string>
#include <vector>

#include "GifToFramebufferConverter.h"

namespace {
// 64 x 64, 16 shades of gray, noise: long enough for several reads of the decoder. Each code
// is a literal (the table is cleared before it grows), so any picture size stays simple.
std::vector<uint8_t> noiseGif() {
  constexpr int SIDE = 64;
  std::vector<uint8_t> gif = {'G', 'I', 'F', '8', '7', 'a', SIDE, 0, SIDE, 0, 0x83, 0, 0};
  for (int i = 0; i < 16; ++i) gif.insert(gif.end(), 3, static_cast<uint8_t>(i * 17));
  const uint8_t image[] = {0x2c, 0, 0, 0, 0, SIDE, 0, SIDE, 0, 0, 4};
  gif.insert(gif.end(), std::begin(image), std::end(image));
  std::vector<uint8_t> codes;
  uint32_t bits = 0;
  int count = 0;
  const auto put = [&](const uint32_t code) {
    bits |= code << count;
    for (count += 5; count >= 8; count -= 8, bits >>= 8) codes.push_back(static_cast<uint8_t>(bits));
  };
  uint32_t seed = 1;
  for (int i = 0; i < SIDE * SIDE; ++i) {
    if (i % 12 == 0) put(16);
    seed = seed * 1103515245u + 12345u;
    put((seed >> 16) & 15);
  }
  put(17);
  if (count > 0) codes.push_back(static_cast<uint8_t>(bits));
  for (size_t at = 0; at < codes.size(); at += 255) {
    const size_t length = std::min<size_t>(255, codes.size() - at);
    gif.push_back(static_cast<uint8_t>(length));
    gif.insert(gif.end(), codes.begin() + at, codes.begin() + at + length);
  }
  gif.push_back(0);
  gif.push_back(0x3b);
  return gif;
}

bool decode(const char* cache) {
  GfxRenderer renderer;
  RenderConfig config{};
  config.maxWidth = config.maxHeight = 64;
  config.useExactDimensions = true;
  config.cachePath = cache;
  GifToFramebufferConverter converter;
  return converter.decodeToFramebuffer("page.gif", renderer, config);
}
}  // namespace

TEST(GifBookImageTest, CardErrorIsNotATruncatedFile) {
  fakeheap::reset();
  Storage.reset();
  Storage.put("page.gif", noiseGif());
  ASSERT_TRUE(decode("/whole.pxc"));
  auto& file = Storage.data("page.gif");
  for (const size_t failAt : {file.bytes.size() / 2, file.bytes.size() - 8}) {
    file.readFailAt = failAt;
    EXPECT_FALSE(decode("/img.pxc")) << failAt;
    EXPECT_FALSE(Storage.exists("/img.pxc")) << failAt;
  }
  file.readFailAt = std::numeric_limits<size_t>::max();
  ASSERT_TRUE(decode("/img.pxc"));
  EXPECT_EQ(Storage.bytes("/img.pxc"), Storage.bytes("/whole.pxc"));
}
