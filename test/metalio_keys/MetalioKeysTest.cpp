// The keys of the Metalio E-Ink 4 Plus through the real HalGPIO, InputWake and SDK decoder:
// volume and power on the I2C expander, Previous and Next reported by the touch panel.
#include <HalGPIO.h>
#include <InputWake.h>
#include <Wire.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <gtest/gtest.h>

namespace {
constexpr uint8_t VOLUME_UP = 1u << 0, VOLUME_DOWN = 1u << 1, POWER_KEY = 1u << 7;  // port 1, low when pressed
constexpr int PREVIOUS_X = 200, NEXT_X = 300, KEYS_Y = 1600;

uint32_t nextSampleAt = 0;

struct Seen {
  int presses = 0, releases = 0;
};

class MetalioKeys : public testing::Test {
 protected:
  static void SetUpTestSuite() {
    std::fill(std::begin(gpioLevels), std::end(gpioLevels), HIGH);
    gpio.begin();
    gpio.startButtonCapture();
    nextSampleAt = millis();
  }

  void SetUp() override {
    run(500, [](uint32_t) {});
  }

  // One millisecond at a time: the capture task on its own schedule, the main loop every 10 ms.
  template <typename At>
  void run(const uint32_t length, At&& at) {
    for (uint32_t elapsed = 0; elapsed < length; ++elapsed) {
      ++fakeNow;
      at(elapsed);
      if (static_cast<int32_t>(static_cast<uint32_t>(fakeNow) - nextSampleAt) >= 0) capture();
      if (fakeNow % 10) continue;
      gpio.update();
      for (uint8_t button = 0; button < ButtonInputBuffer::BUTTON_COUNT; ++button) {
        seen[button].presses += gpio.wasPressed(button);
        seen[button].releases += gpio.wasReleased(button);
      }
      anyPresses += gpio.wasAnyPressed();
      anyReleases += gpio.wasAnyReleased();
      if (gpio.wasAnyReleased()) heldMs = gpio.getHeldTime();
    }
  }

  static void capture() {
    taskRunning = true;
    try {
      fakeTask->function(fakeTask->arg);
    } catch (const FakeTaskYield& yielded) {
      nextSampleAt = millis() + yielded.ticks;
    }
    taskRunning = false;
  }

  static void expanderKeys(const uint8_t down) { Wire.expander[1] = static_cast<uint8_t>(~down); }
  static void touchAt(const int x, const int y) {
    Wire.touch = {1, static_cast<uint8_t>(0x80 | (x >> 8)), static_cast<uint8_t>(x), static_cast<uint8_t>(y >> 8),
                  static_cast<uint8_t>(y)};
    gpioLevels[5] = LOW;
    if (touchIsr) touchIsr();
  }
  static void lift() {
    Wire.touch = {};
    gpioLevels[5] = HIGH;
  }

  Seen seen[ButtonInputBuffer::BUTTON_COUNT];
  int anyPresses = 0, anyReleases = 0;
  unsigned long heldMs = 0;
};

// A press shorter than the former 250 ms period, at every position against the sampler.
TEST_F(MetalioKeys, EveryShortVolumePressCounts) {
  constexpr int PRESSES = 50;
  for (int i = 0; i < PRESSES; ++i) run(307, [](const uint32_t t) { expanderKeys(t >= 20 && t < 70 ? VOLUME_UP : 0); });
  EXPECT_EQ(seen[HalGPIO::BTN_UP].presses, PRESSES);
  EXPECT_EQ(seen[HalGPIO::BTN_UP].releases, PRESSES);
  EXPECT_EQ(anyPresses, PRESSES);
}

TEST_F(MetalioKeys, VolumeAnswersWithinFiftyMilliseconds) {
  uint32_t seenAt = 0;
  run(400, [&](const uint32_t t) {
    expanderKeys(t >= 100 && t < 300 ? VOLUME_DOWN : 0);
    if (!seenAt && seen[HalGPIO::BTN_DOWN].presses) seenAt = t;
  });
  ASSERT_NE(seenAt, 0u);
  EXPECT_LE(seenAt - 100, 50u);
}

TEST_F(MetalioKeys, PreviousAndNextReachTheApplicationOnce) {
  run(300, [](const uint32_t t) {
    if (t == 20) touchAt(PREVIOUS_X, KEYS_Y);
    if (t == 90) lift();
  });
  EXPECT_EQ(seen[HalGPIO::BTN_LEFT].presses, 1);
  EXPECT_EQ(seen[HalGPIO::BTN_LEFT].releases, 1);
  run(300, [](const uint32_t t) {
    if (t == 20) touchAt(NEXT_X, KEYS_Y);
    if (t == 90) lift();
  });
  EXPECT_EQ(seen[HalGPIO::BTN_RIGHT].presses, 1);
  EXPECT_EQ(seen[HalGPIO::BTN_RIGHT].releases, 1);
  // Never as the volume keys, which have their own settings.
  EXPECT_EQ(seen[HalGPIO::BTN_UP].presses, 0);
  EXPECT_EQ(seen[HalGPIO::BTN_DOWN].presses, 0);
  EXPECT_EQ(anyPresses, 2);
  EXPECT_EQ(anyReleases, 2);
}

TEST_F(MetalioKeys, AHeldPageKeyReportsItsOwnTime) {
  run(1200, [](const uint32_t t) {
    if (t == 20) touchAt(NEXT_X, KEYS_Y);
    if (t == 920) lift();
  });
  EXPECT_NEAR(static_cast<double>(heldMs), 900, 40);
  run(400, [](const uint32_t t) { expanderKeys(t >= 20 && t < 120 ? POWER_KEY : 0); });
  EXPECT_EQ(seen[HalGPIO::BTN_POWER].presses, 1);
  EXPECT_NEAR(static_cast<double>(heldMs), 100, 40);
}
}  // namespace
