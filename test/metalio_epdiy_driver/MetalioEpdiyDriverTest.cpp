// What the 4 Plus display driver leaves on the glass, and what it does when a frame fails.
#include <BoardConfig.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

#include "EpdiyDriver.h"
#include "Glass.h"

using freeink::epdiyDriver;
using freeink::epdiyRedrawFailed;
using freeink::epdiySettleGrays;
using freeink::epdiyStatus;
using freeink::RefreshMode;

// The worker's switch, in the FreeRTOS stub shared with the driver.
#include <freertos/task.h>

namespace {
constexpr int W = BoardConfig::ACTIVE.displayWidth, H = BoardConfig::ACTIVE.displayHeight;
constexpr int PIXELS = W * H;
// Two pixels per byte, ink 0 (white) to 15 (black), the left one in the high half.
using Image = std::array<uint8_t, PIXELS / 2>;

Image filled(const int ink) {
  Image image;
  image.fill(static_cast<uint8_t>(ink * 17));
  return image;
}
// The first `count` pixels take `ink`.
void paint(Image& image, const int count, const int ink) {
  std::fill_n(image.begin(), count / 2, static_cast<uint8_t>(ink * 17));
}

struct MetalioEpdiyDriver : testing::Test {
  freeink::EpdBus bus;
  void SetUp() override { epdiyDriver().begin(bus); }
  bool show(const Image& image, const bool fast) {
    return epdiyDriver().displayGray16Image(bus, image.data(), false, fast);
  }
  static std::vector<int> ink() { return {glass.ink, glass.ink + PIXELS}; }
};

// A strip of every ink over a white page: small enough for the short pass.
Image stripOfInks() {
  Image image = filled(0);
  for (int i = 0; i < 16; ++i) image[i] = static_cast<uint8_t>(i * 17);
  return image;
}
}  // namespace

TEST_F(MetalioEpdiyDriver, FastChangeSettlesOnTheGreysOfAFullOne) {
  ASSERT_TRUE(show(filled(0), false));
  ASSERT_TRUE(show(stripOfInks(), true));
  EXPECT_EQ(glass.ink[2 * 8], glass.ink[2 * 15]) << "a middle grey waits as black";
  EXPECT_GE(glass.ink[2 * 15], 12) << "the quick black is close to the full one";
  EXPECT_EQ(glass.ink[2 * 1], 0) << "a pale one as white";
  ASSERT_TRUE(epdiySettleGrays(false));
  const std::vector<int> settled = ink();
  EXPECT_FALSE(epdiySettleGrays(false)) << "nothing is left to draw";
  // Each ink is darker than the one before it.
  for (int i = 1; i < 16; ++i) EXPECT_GE(settled[2 * i], settled[2 * (i - 1)]) << "ink " << i;
  EXPECT_LT(settled[2 * 8], Glass::BLACK);
  EXPECT_GT(settled[2 * 8], 0);
}

TEST_F(MetalioEpdiyDriver, TwentyQuickChangesKeepBlackAndWhite) {
  ASSERT_TRUE(show(filled(0), false));
  Image page = filled(0);
  paint(page, 64, 15);
  ASSERT_TRUE(show(page, false));
  // A focus that comes and goes elsewhere on the screen.
  for (int i = 0; i < 20; ++i) {
    std::fill_n(page.end() - 16, 16, static_cast<uint8_t>(i % 2 ? 0x00 : 0xFF));
    ASSERT_TRUE(show(page, true));
  }
  for (int i = 0; i < 64; ++i) ASSERT_EQ(glass.ink[i], Glass::BLACK) << i;
  for (int i = 64; i < PIXELS - 32; ++i) ASSERT_EQ(glass.ink[i], 0) << i;
}

TEST_F(MetalioEpdiyDriver, FrameCutTwiceIsDrawnAgain) {
  ASSERT_TRUE(show(filled(0), false));
  Image page = filled(0);
  paint(page, 64, 15);
  glass.cutFrames = 2;
  EXPECT_FALSE(show(page, true));
  EXPECT_EQ(epdiyStatus().failedFrames, 1u);
  EXPECT_EQ(epdiyStatus().lastError, 0x400);
  EXPECT_TRUE(epdiyRedrawFailed());
  EXPECT_EQ(epdiyStatus().failedFrames, 0u);
  EXPECT_EQ(epdiyStatus().totalFailed, 1u);
  EXPECT_FALSE(epdiyRedrawFailed()) << "nothing is left to draw";
  for (int i = 0; i < PIXELS; ++i) ASSERT_EQ(glass.ink[i], i < 64 ? Glass::BLACK : 0) << i;
}

TEST_F(MetalioEpdiyDriver, FrameWithoutSupplyIsDrawnOnceItIsBack) {
  ASSERT_TRUE(show(filled(0), false));
  while (glass.fireTimer()) {
  }
  glass.supplyFails = true;
  EXPECT_FALSE(show(filled(15), true));
  EXPECT_FALSE(epdiyRedrawFailed());
  EXPECT_EQ(epdiyStatus().failedFrames, 2u);
  EXPECT_EQ(epdiyStatus().lastError, freeink::kEpdiyPowerFailed);
  glass.supplyFails = false;
  EXPECT_TRUE(epdiyRedrawFailed());
  EXPECT_EQ(glass.ink[0], Glass::BLACK);
}

TEST_F(MetalioEpdiyDriver, SleepImageThatFailedIsDrawnBeforeTheNight) {
  ASSERT_TRUE(show(filled(0), false));
  glass.cutFrames = 2;
  EXPECT_FALSE(show(filled(15), false));
  epdiyDriver().deepSleep(bus);
  EXPECT_EQ(glass.ink[PIXELS - 1], Glass::BLACK);
  EXPECT_FALSE(glass.powered);
}

TEST_F(MetalioEpdiyDriver, LostPowerDownIsTriedAgain) {
  ASSERT_TRUE(show(filled(0), false));
  glass.powerOffFailures = 2;
  EXPECT_TRUE(glass.fireTimer());
  EXPECT_TRUE(glass.powered) << "the supply did not get the first one";
  EXPECT_TRUE(glass.fireTimer());
  EXPECT_TRUE(glass.fireTimer());
  EXPECT_FALSE(glass.powered);
  EXPECT_FALSE(glass.fireTimer()) << "confirmed: nothing more to try";
}

TEST_F(MetalioEpdiyDriver, AFlashWriteThatNeverEndsDoesNotHoldTheScreen) {
  ASSERT_TRUE(show(filled(0), false));
  ASSERT_TRUE(freeink::epdiyBeginFlashWrite(0));
  EXPECT_TRUE(show(filled(15), true));
  EXPECT_EQ(glass.ink[0], Glass::BLACK);
  EXPECT_FALSE(freeink::epdiyBeginFlashWrite(0)) << "the writer still owns its lock";
  freeink::epdiyEndFlashWrite();
  EXPECT_TRUE(freeink::epdiyBeginFlashWrite(0));
}

TEST(MetalioEpdiyDriverStart, RefusedFramebuffersLeaveTheScreenOff) {
  freeink::EpdBus bus;
  glass.outOfMemory = true;
  epdiyDriver().begin(bus);
  EXPECT_FALSE(epdiyStatus().ready);
  const Image page = filled(15);
  EXPECT_FALSE(epdiyDriver().displayGray16Image(bus, page.data(), false, true));
  EXPECT_FALSE(epdiySettleGrays(true));
  epdiyDriver().deepSleep(bus);
  EXPECT_EQ(glass.frames, 0);
}

TEST(MetalioEpdiyDriverStart, AStuckPassRestartsTheReader) {
  freeink::EpdBus bus;
  workerTask = true;  // it takes the pass and never ends it
  epdiyDriver().begin(bus);
  const Image page = filled(15);
  bool consumed = false;
  ASSERT_TRUE(epdiyDriver().displayGray16ImageStart(bus, page.data(), false, true, &consumed));
  EXPECT_DEATH(epdiyDriver().displayFinish(bus, nullptr), "");
}
