#include <gtest/gtest.h>

#include "lib/Epub/Epub/blocks/ImageBlock.cpp"

bool ImageDecoderFactory::supportsMemorySource(const std::string& path) {
  return path.ends_with(".jpg") || path.ends_with(".png");
}

static ImageToFramebufferDecoder* testDecoder = nullptr;
ImageToFramebufferDecoder* ImageDecoderFactory::getDecoder(const std::string&) { return testDecoder; }

namespace {

std::vector<uint8_t> cache(const int width, const int height, const int seed = 0) {
  std::vector<uint8_t> result(4 + static_cast<size_t>((width + 3) / 4) * height);
  result[0] = width & 255;
  result[1] = width >> 8;
  result[2] = height & 255;
  result[3] = height >> 8;
  for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x)
      result[4 + static_cast<size_t>(y) * ((width + 3) / 4) + x / 4] |= ((x + y * 3 + seed) % 4) << (6 - (x % 4) * 2);
  return result;
}

struct SeedContext {
  int calls = 0;
  std::vector<uint8_t> bytes;
};

bool seedCache(void* context, const char*, const int, const int, const char* destination) {
  auto& seed = *static_cast<SeedContext*>(context);
  ++seed.calls;
  Storage.put(destination, seed.bytes);
  return true;
}

class RetainedPxcCacheTest : public testing::Test {
 protected:
  void SetUp() override {
    ImageBlock::clearSessionRenderFailures();
    ImageBlock::setExtractor(nullptr, nullptr, nullptr);
    testDecoder = nullptr;
    fakeheap::reset(true);
    Storage.reset();
  }

  void TearDown() override {
    ImageBlock::setExtractor(nullptr, nullptr, nullptr);
    ImageBlock::clearSessionRenderFailures();
    EXPECT_TRUE(fakeheap::live.empty());
  }

  static void render(GfxRenderer& renderer, const std::string& path, const int width, const int height) {
    renderer.clearScreen(255);
    ASSERT_TRUE(renderFromCache(renderer, path, 0, 0, width, height));
  }
};

TEST_F(RetainedPxcCacheTest, AlternatingImagesAvoidPayloadReadsAndKeepPixelsAcrossOrientation) {
  constexpr int width = 200;
  constexpr int height = 120;
  Storage.put("a.pxc", cache(width, height, 0));
  Storage.put("b.pxc", cache(width, height, 1));
  GfxRenderer renderer(800, 480);
  renderer.orientation = GfxRenderer::LandscapeCounterClockwise;

  render(renderer, "a.pxc", width, height);
  const auto firstA = renderer.bw;
  render(renderer, "b.pxc", width, height);
  const auto firstB = renderer.bw;
  const size_t aBytesBeforeHit = Storage.data("a.pxc").readBytes;
  const size_t bBytesBeforeHit = Storage.data("b.pxc").readBytes;

  render(renderer, "a.pxc", width, height);
  EXPECT_EQ(renderer.bw, firstA);
  EXPECT_EQ(Storage.data("a.pxc").readBytes - aBytesBeforeHit, 0u);
  renderer.orientation = GfxRenderer::Portrait;
  render(renderer, "b.pxc", width, height);
  EXPECT_EQ(Storage.data("b.pxc").readBytes - bBytesBeforeHit, 0u);
  EXPECT_EQ(retainedPxcCapacity, 2u * static_cast<size_t>((width + 3) / 4) * height);
}

TEST_F(RetainedPxcCacheTest, ThirdImageEvictsLruWithoutExceedingAggregateBudget) {
  constexpr int width = 800;
  constexpr int height = 320;
  constexpr size_t payloadBytes = static_cast<size_t>(width / 4) * height;
  Storage.put("a.pxc", cache(width, height, 0));
  Storage.put("b.pxc", cache(width, height, 1));
  Storage.put("c.pxc", cache(width, height, 2));
  GfxRenderer renderer(800, 480);
  renderer.orientation = GfxRenderer::LandscapeCounterClockwise;

  render(renderer, "a.pxc", width, height);
  render(renderer, "b.pxc", width, height);
  render(renderer, "a.pxc", width, height);  // b is the LRU entry.
  ASSERT_EQ(retainedPxcCapacity, 2u * payloadBytes);
  ASSERT_EQ(fakeheap::external.attempts, 2u);

  render(renderer, "c.pxc", width, height);
  EXPECT_EQ(retainedPxcCapacity, 2u * payloadBytes);
  EXPECT_LE(retainedPxcCapacity, MAX_RETAINED_PXC_BYTES);
  EXPECT_EQ(fakeheap::external.attempts, 2u);

  const size_t aBytesBeforeHit = Storage.data("a.pxc").readBytes;
  const size_t bBytesBeforeMiss = Storage.data("b.pxc").readBytes;
  render(renderer, "a.pxc", width, height);
  render(renderer, "b.pxc", width, height);
  EXPECT_EQ(Storage.data("a.pxc").readBytes - aBytesBeforeHit, 0u);
  EXPECT_EQ(Storage.data("b.pxc").readBytes - bBytesBeforeMiss, payloadBytes + 4u);
}

TEST_F(RetainedPxcCacheTest, LargerImageWithinRemainingBudgetEvictsOnlyLru) {
  Storage.put("a.pxc", cache(800, 160, 0));  // 32,000 bytes
  Storage.put("b.pxc", cache(800, 160, 1));
  Storage.put("c.pxc", cache(800, 200, 2));  // 40,000 bytes
  GfxRenderer renderer(800, 480);
  renderer.orientation = GfxRenderer::LandscapeCounterClockwise;

  render(renderer, "a.pxc", 800, 160);
  render(renderer, "b.pxc", 800, 160);
  render(renderer, "a.pxc", 800, 160);  // b is the LRU entry.

  render(renderer, "c.pxc", 800, 200);
  EXPECT_EQ(retainedPxcCapacity, static_cast<size_t>(800 / 4) * (160 + 200));
  EXPECT_EQ(fakeheap::external.attempts, 3u);

  const size_t aBytesBeforeHit = Storage.data("a.pxc").readBytes;
  render(renderer, "a.pxc", 800, 160);
  EXPECT_EQ(Storage.data("a.pxc").readBytes - aBytesBeforeHit, 0u);
}

TEST_F(RetainedPxcCacheTest, LargerImageEvictsBothEntriesBeforeItsAllocation) {
  Storage.put("small.pxc", cache(800, 160, 0));   // 32,000 bytes
  Storage.put("medium.pxc", cache(800, 320, 1));  // 64,000 bytes
  Storage.put("large.pxc", cache(800, 480, 2));   // 96,000 bytes
  GfxRenderer renderer(800, 480);
  renderer.orientation = GfxRenderer::LandscapeCounterClockwise;

  render(renderer, "small.pxc", 800, 160);
  render(renderer, "medium.pxc", 800, 320);
  ASSERT_EQ(retainedPxcCapacity, static_cast<size_t>(800 / 4) * (160 + 320));

  render(renderer, "large.pxc", 800, 480);
  EXPECT_EQ(retainedPxcCapacity, static_cast<size_t>(800 / 4) * 480);
  EXPECT_LE(retainedPxcCapacity, MAX_RETAINED_PXC_BYTES);
  EXPECT_EQ(fakeheap::external.attempts, 3u);
}

TEST_F(RetainedPxcCacheTest, AllocationFailureStreamsWithoutDiscardingTheOtherRetainedImage) {
  constexpr int width = 200;
  constexpr int height = 120;
  constexpr size_t payloadBytes = static_cast<size_t>((width + 3) / 4) * height;
  Storage.put("a.pxc", cache(width, height, 0));
  Storage.put("b.pxc", cache(width, height, 1));
  GfxRenderer renderer(800, 480);
  renderer.orientation = GfxRenderer::LandscapeCounterClockwise;

  render(renderer, "a.pxc", width, height);
  const auto expected = renderer.bw;
  fakeheap::external.fail = 1;
  render(renderer, "b.pxc", width, height);
  EXPECT_EQ(retainedPxcCapacity, payloadBytes);

  const size_t aBytesBeforeHit = Storage.data("a.pxc").readBytes;
  render(renderer, "a.pxc", width, height);
  EXPECT_EQ(renderer.bw, expected);
  EXPECT_EQ(Storage.data("a.pxc").readBytes - aBytesBeforeHit, 0u);
}

TEST_F(RetainedPxcCacheTest, RetentionLeavesPsramForTheNextJpegDecoder) {
  constexpr int width = 200;
  constexpr int height = 120;
  constexpr size_t payloadBytes = static_cast<size_t>((width + 3) / 4) * height;
  GfxRenderer renderer(800, 480);
  renderer.orientation = GfxRenderer::LandscapeCounterClockwise;
  fakeheap::internal.free = MemoryBudget::IMAGE_DECODER_HEADROOM;
  fakeheap::internal.largest = 0;

  const size_t withoutJpeg = payloadBytes + MemoryBudget::EPUB_PSRAM_RESERVE;
  fakeheap::external = {withoutJpeg, withoutJpeg, withoutJpeg};
  Storage.put("image.pxc", cache(width, height));
  render(renderer, "image.pxc", width, height);
  EXPECT_EQ(retainedPxcCapacity, 0u);
  EXPECT_EQ(fakeheap::external.attempts, 0u);

  Storage.reset();
  fakeheap::reset(true);
  fakeheap::internal.free = MemoryBudget::IMAGE_DECODER_HEADROOM;
  fakeheap::internal.largest = 0;
  const size_t withJpeg = withoutJpeg + MemoryBudget::JPEG_DECODER_APPROX_BYTES;
  fakeheap::external = {withJpeg, withJpeg, withJpeg};
  Storage.put("image.pxc", cache(width, height));
  render(renderer, "image.pxc", width, height);
  EXPECT_EQ(retainedPxcCapacity, payloadBytes);
  EXPECT_EQ(fakeheap::external.attempts, 1u);
  EXPECT_TRUE(MemoryBudget::hasHeapForJpegDecoder("TEST", MemoryBudget::JPEG_DECODER_APPROX_BYTES, "image.jpg"));
}

TEST_F(RetainedPxcCacheTest, RegeneratingTheSamePathInvalidatesRetainedPixels) {
  constexpr int width = 200;
  constexpr int height = 120;
  Storage.put(grayCachePath("image", GRAY_PXC_REVISION, ""), cache(width, height, 0));
  GfxRenderer renderer(800, 480);
  renderer.orientation = GfxRenderer::LandscapeCounterClockwise;
  render(renderer, grayCachePath("image", GRAY_PXC_REVISION, ""), width, height);
  const auto stalePixels = renderer.bw;

  Storage.remove(grayCachePath("image", GRAY_PXC_REVISION, "").c_str());
  SeedContext seed{.bytes = cache(width, height, 1)};
  ImageBlock::setExtractor(&seed, nullptr, seedCache);
  ImageBlock image("image.jpg", "source.jpg", width, height);
  image.prepareCache(true);
  ASSERT_EQ(seed.calls, 1);

  const size_t bytesBeforeReload = Storage.data(grayCachePath("image", GRAY_PXC_REVISION, "")).readBytes;
  render(renderer, grayCachePath("image", GRAY_PXC_REVISION, ""), width, height);
  EXPECT_NE(renderer.bw, stalePixels);
  EXPECT_EQ(Storage.data(grayCachePath("image", GRAY_PXC_REVISION, "")).readBytes - bytesBeforeReload,
            4u + static_cast<size_t>((width + 3) / 4) * height);
}

TEST_F(RetainedPxcCacheTest, MonochromePreflightNeverSeedsGrayOptimizerPixels) {
  SeedContext seed{.bytes = cache(20, 20, 1)};
  ImageBlock::setExtractor(&seed, nullptr, seedCache);
  ImageBlock image("image.png", "source.png", 20, 20);
  image.prepareCache(false);
  EXPECT_EQ(seed.calls, 0);
  EXPECT_TRUE(image.needsDecode(false));
  EXPECT_FALSE(Storage.exists(monoCachePath("image", MONO_PXC_REVISION).c_str()));
  image.prepareCache(true);
  EXPECT_EQ(seed.calls, 1);
  EXPECT_FALSE(image.needsDecode(true));
  EXPECT_TRUE(image.needsDecode(false));
}

TEST_F(RetainedPxcCacheTest, PanelGrayLevelsSkipEvenOptimizerPixels) {
  // beta.3 n° 12: optimizer sidecars were quantized for even levels; a panel with
  // measured levels (EEGO A4) decodes the source image instead.
  SeedContext seed{.bytes = cache(20, 20, 1)};
  ImageBlock::setExtractor(&seed, nullptr, seedCache);
  const uint8_t a4[4] = {0, 87, 168, 255};
  const uint8_t even[4] = {0, 85, 170, 255};
  setPanelGrayLevels(a4);
  ImageBlock image("image.png", "source.png", 20, 20);
  image.prepareCache(true);
  EXPECT_EQ(seed.calls, 0);
  EXPECT_TRUE(image.needsDecode(true));
  setPanelGrayLevels(even);
  image.prepareCache(true);
  EXPECT_EQ(seed.calls, 1);
  EXPECT_FALSE(image.needsDecode(true));
}

TEST_F(RetainedPxcCacheTest, ChangedDimensionsBypassThePreviousPathEntry) {
  Storage.put("image.pxc", cache(200, 120, 0));
  GfxRenderer renderer(800, 480);
  renderer.orientation = GfxRenderer::LandscapeCounterClockwise;
  render(renderer, "image.pxc", 200, 120);

  Storage.put("image.pxc", cache(200, 122, 1));
  const size_t bytesBeforeReload = Storage.data("image.pxc").readBytes;
  render(renderer, "image.pxc", 200, 122);
  EXPECT_EQ(Storage.data("image.pxc").readBytes - bytesBeforeReload, 4u + static_cast<size_t>(200 / 4) * 122);
}

}  // namespace

namespace {
struct SourceDecoder : ImageToFramebufferDecoder {
  bool memory = false;
  int calls = 0;
  bool decodeToFramebuffer(const std::string&, GfxRenderer&, const RenderConfig& config) override {
    ++calls;
    memory = config.sourceData != nullptr;
    if (memory) {
      EXPECT_EQ(config.sourceSize, 8u);
      EXPECT_EQ(config.sourceData[0], 42);
    }
    return true;
  }
  bool getDimensions(const std::string&, ImageDimensions&) const override { return false; }
  const char* getFormatName() const override { return "test"; }
};
struct SourceContext {
  int loaded = 0, extracted = 0;
  bool fail = false;
};
bool extractSource(void* context, const char*, const char* path) {
  ++static_cast<SourceContext*>(context)->extracted;
  Storage.put(path, std::vector<uint8_t>(8, 42));
  return true;
}
HeapByteBuffer loadSource(void* context, const char*, size_t& size) {
  auto& state = *static_cast<SourceContext*>(context);
  ++state.loaded;
  if (state.fail) return {};
  auto source = makePsramByteBufferNoThrow(8);
  if (source) {
    memset(source.get(), 42, 8);
    size = 8;
  }
  return source;
}
}  // namespace
TEST_F(RetainedPxcCacheTest, MemoryImageSourceAvoidsTemporarySdFile) {
  SourceContext context;
  SourceDecoder decoder;
  testDecoder = &decoder;
  ImageBlock::setExtractor(&context, extractSource, nullptr, loadSource);
  ImageBlock block("source.jpg", "chapter/image.jpg", 20, 20);
  block.prepareCache(true);
  EXPECT_EQ(context.extracted, 0);
  GfxRenderer renderer;
  block.render(renderer, 0, 0, true);
  EXPECT_EQ(context.loaded, 1);
  EXPECT_EQ(context.extracted, 0);
  EXPECT_TRUE(decoder.memory);
  EXPECT_FALSE(Storage.exists("source.jpg"));
  EXPECT_TRUE(fakeheap::live.empty());
}
TEST_F(RetainedPxcCacheTest, MemoryImageFailureFallsBackToSdExtraction) {
  SourceContext context;
  context.fail = true;
  SourceDecoder decoder;
  testDecoder = &decoder;
  ImageBlock::setExtractor(&context, extractSource, nullptr, loadSource);
  ImageBlock block("source.png", "chapter/image.png", 20, 20);
  block.prepareCache(true);
  GfxRenderer renderer;
  block.render(renderer, 0, 0, true);
  EXPECT_EQ(context.loaded, 1);
  EXPECT_EQ(context.extracted, 1);
  EXPECT_FALSE(decoder.memory);
  EXPECT_EQ(decoder.calls, 1);
}

// A copy of a picture cut by a power loss used to stay on the card, and the placeholder with it.
TEST_F(RetainedPxcCacheTest, ADamagedCopyIsUnzippedAgainInTheNextSession) {
  struct WholeOnly : SourceDecoder {
    bool decodeToFramebuffer(const std::string& path, GfxRenderer& renderer, const RenderConfig& config) override {
      return Storage.bytes(path).size() == 8 && SourceDecoder::decodeToFramebuffer(path, renderer, config);
    }
  } decoder;
  testDecoder = &decoder;
  GfxRenderer renderer;
  for (const std::vector<uint8_t>& damaged : {std::vector<uint8_t>{}, std::vector<uint8_t>(3, 42)}) {
    SourceContext context;
    ImageBlock::clearSessionRenderFailures();
    ImageBlock::setExtractor(&context, extractSource, nullptr);
    ImageBlock block("source.png", "chapter/image.png", 20, 20);
    Storage.put("source.png", damaged);
    block.render(renderer, 0, 0, true);
    EXPECT_FALSE(Storage.exists("source.png"));
    block.render(renderer, 0, 0, true);  // Same session: the placeholder, without another try.
    EXPECT_EQ(context.extracted, 0);
    ImageBlock::clearSessionRenderFailures();
    block.render(renderer, 0, 0, true);
    EXPECT_EQ(context.extracted, 1);
    EXPECT_EQ(Storage.bytes("source.png").size(), 8U);
  }
  // Nothing to unzip it from: the copy is all there is, and it stays.
  ImageBlock only("source.png", "", 20, 20);
  Storage.put("source.png", {1});
  ImageBlock::clearSessionRenderFailures();
  only.render(renderer, 0, 0, true);
  EXPECT_TRUE(Storage.exists("source.png"));
}

// beta.3 n° 12: once the panel reports measured gray levels (EEGO A4), in-book
// images dither to them and their gray cache carries the levels in its name.
namespace {
struct ConfigDecoder : ImageToFramebufferDecoder {
  const uint8_t (*levels)[4] = nullptr;
  std::string cachePath;
  int calls = 0;
  bool decodeToFramebuffer(const std::string&, GfxRenderer&, const RenderConfig& config) override {
    ++calls;
    levels = config.panelLevels;
    cachePath = config.cachePath;
    Storage.put(cachePath, cache(20, 20));  // a finished decode leaves its cache
    return true;
  }
  bool getDimensions(const std::string&, ImageDimensions&) const override { return false; }
  const char* getFormatName() const override { return "test"; }
};
}  // namespace
TEST_F(RetainedPxcCacheTest, BookImagesDitherToThePanelsMeasuredLevels) {
  SourceContext context;
  ConfigDecoder decoder;
  testDecoder = &decoder;
  ImageBlock::setExtractor(&context, extractSource, nullptr, loadSource);
  GfxRenderer renderer;
  const uint8_t a4[4] = {0, 87, 168, 255};
  const uint8_t even[4] = {0, 85, 170, 255};

  setPanelGrayLevels(a4);
  Storage.put("panel_gray_v4.pxc", cache(20, 20));  // written by beta.2 (IMG-C)
  const std::string previous = grayCachePath("panel", GRAY_PXC_REVISION - 1, "_lv0057a8ff");
  const std::string otherReader = grayCachePath("panel", GRAY_PXC_REVISION, "");
  Storage.put(previous, cache(20, 20));
  Storage.put(otherReader, cache(20, 20));  // even levels, another reader on the card
  ImageBlock gray("panel.jpg", "chapter/panel.jpg", 20, 20);
  gray.render(renderer, 0, 0, true);
  EXPECT_FALSE(Storage.exists("panel_gray_v4.pxc"));  // superseded copies removed
  EXPECT_FALSE(Storage.exists(previous.c_str()));
  EXPECT_TRUE(Storage.exists(otherReader.c_str()));
  ASSERT_EQ(decoder.calls, 1);
  ASSERT_NE(decoder.levels, nullptr);
  EXPECT_EQ((*decoder.levels)[1], 87);
  EXPECT_EQ((*decoder.levels)[2], 168);
  EXPECT_EQ(decoder.cachePath, grayCachePath("panel", GRAY_PXC_REVISION, "_lv0057a8ff"));

  ImageBlock mono("mono.jpg", "chapter/mono.jpg", 20, 20);
  Storage.put(monoCachePath("mono", MONO_PXC_REVISION - 1), cache(20, 20));
  mono.render(renderer, 0, 0, true, false);  // black and white: endpoints only
  EXPECT_FALSE(Storage.exists(monoCachePath("mono", MONO_PXC_REVISION - 1).c_str()));
  EXPECT_EQ(decoder.levels, nullptr);
  EXPECT_EQ(decoder.cachePath, monoCachePath("mono", MONO_PXC_REVISION));

  setPanelGrayLevels(even);  // evenly spaced (simulator, other panels): unchanged
  ImageBlock plain("plain.jpg", "chapter/plain.jpg", 20, 20);
  Storage.put("other_gray_v4.pxc", cache(20, 20));
  plain.render(renderer, 0, 0, true);
  EXPECT_TRUE(Storage.exists("other_gray_v4.pxc"));
  EXPECT_EQ(decoder.levels, nullptr);
  EXPECT_EQ(decoder.cachePath, grayCachePath("plain", GRAY_PXC_REVISION, ""));
  testDecoder = nullptr;
}
