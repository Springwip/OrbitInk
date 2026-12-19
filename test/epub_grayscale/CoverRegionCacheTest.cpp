#include <GfxRenderer.h>
#include <esp_heap_caps.h>
#include <gtest/gtest.h>

#include "CrossPointSettings.h"
#include "src/components/CoverRegionCache.h"

// Other suites in this binary leave the simulated PSRAM empty; the cache needs it.
class CoverRegionCacheTest : public testing::Test {
 protected:
  void SetUp() override { fakeheap::reset(true); }
};

TEST_F(CoverRegionCacheTest, PreservesAdjacentPixelsAndRestoresAllEdgeAlignments) {
  HalDisplay panel(128, 96);
  GfxRenderer renderer(panel);
  renderer.begin();
  CoverRegionCache cache(renderer);
  for (auto rotation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise, GfxRenderer::PortraitInverted,
                        GfxRenderer::LandscapeCounterClockwise}) {
    renderer.setOrientation(rotation);
    for (int start = 0; start < 8; ++start) {
      for (int size = 1; size <= 17; ++size) {
        const int pos = 16 + start;
        cache.beginPaint();
        std::fill(panel.bw.begin(), panel.bw.end(), 0x5A);
        const auto original = panel.bw;
        cache.store(42, pos, pos, size, size);
        ASSERT_EQ(panel.bw, original);
        std::fill(panel.bw.begin(), panel.bw.end(), 0xA5);
        renderer.invertRect(pos, pos, size, size);
        const auto expected = panel.bw;
        std::fill(panel.bw.begin(), panel.bw.end(), 0xA5);
        ASSERT_TRUE(cache.restore(42));
        ASSERT_EQ(panel.bw, expected);
      }
    }
  }
}

TEST_F(CoverRegionCacheTest, CompactionAndViewChanges) {
  HalDisplay panel(800, 480);
  GfxRenderer renderer(panel);
  renderer.begin();
  renderer.setFullPanel(true);
  CoverRegionCache cache(renderer);
  const int w = renderer.getScreenWidth(), h = renderer.getScreenHeight();
  for (int key = 1; key <= 4; ++key) {
    cache.beginPaint();
    std::fill(panel.bw.begin(), panel.bw.end(), key);
    cache.store(key, 0, 0, w, h);
  }
  EXPECT_FALSE(cache.restore(1));
  for (int key = 2; key <= 4; ++key) {
    ASSERT_TRUE(cache.restore(key));
    EXPECT_EQ(panel.bw, std::vector<uint8_t>(panel.bw.size(), key));
  }
  SETTINGS.screenInverted = true;
  EXPECT_FALSE(cache.restore(4));
  SETTINGS.screenInverted = false;
}

TEST_F(CoverRegionCacheTest, SinglePoolReleasedAndClippedDrawsNeverCached) {
  HalDisplay panel(800, 480);
  GfxRenderer renderer(panel);
  renderer.begin();
  renderer.setFullPanel(true);
  const auto available = fakeheap::external.free;
  const auto attempts = fakeheap::external.attempts;
  {
    CoverRegionCache cache(renderer);
    renderer.beginTextClip(0, 0, 5, 5);
    cache.store(1, 0, 0, 20, 20);
    renderer.endTextClip();
    EXPECT_FALSE(cache.restore(1));
    cache.store(2, 1, 1, 20, 20);
    EXPECT_EQ(fakeheap::external.attempts - attempts, 1u);
    EXPECT_EQ(available - fakeheap::external.free, 169600u);
    ASSERT_TRUE(cache.restore(2));
    renderer.setFullPanel(false);
    ScreenInsets insets{};
    insets.edges = {{11, 12, 13, 14}};
    renderer.setViewableInsets(insets);
    EXPECT_FALSE(cache.restore(2));
  }
  EXPECT_EQ(fakeheap::external.free, available);
}
