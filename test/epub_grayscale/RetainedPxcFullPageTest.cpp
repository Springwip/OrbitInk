// A picture filling the page of the 4 Plus stays in memory between the passes of its greys.
#include <gtest/gtest.h>

#include "lib/Epub/Epub/blocks/ImageBlock.cpp"

bool ImageDecoderFactory::supportsMemorySource(const std::string&) { return false; }
ImageToFramebufferDecoder* ImageDecoderFactory::getDecoder(const std::string&) { return nullptr; }

TEST(RetainedPxcFullPage, IsReadOnceForAllPasses) {
  constexpr int width = 684;
  constexpr int height = 1216;
  fakeheap::reset(true);
  Storage.reset();
  std::vector<uint8_t> page(4 + static_cast<size_t>(width / 4) * height, 0x1B);
  page[0] = width & 255;
  page[1] = width >> 8;
  page[2] = height & 255;
  page[3] = height >> 8;
  Storage.put("page.pxc", page);
  GfxRenderer renderer(1216, 684);
  renderer.orientation = GfxRenderer::LandscapeCounterClockwise;
  ASSERT_TRUE(renderFromCache(renderer, "page.pxc", 0, 0, width, height));
  const size_t once = Storage.data("page.pxc").readBytes;
  ASSERT_TRUE(renderFromCache(renderer, "page.pxc", 0, 0, width, height));
  EXPECT_EQ(Storage.data("page.pxc").readBytes, once);
  ImageBlock::clearSessionRenderFailures();
  EXPECT_TRUE(fakeheap::live.empty());
}
