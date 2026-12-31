// SDK patch 0013: the Metalio E-Ink 4 Plus runs its SD card at 20 MHz, the other boards at 40 MHz.
#include <SdmmcBlockDevice.h>
#include <gtest/gtest.h>
#include <sdmmc_cmd.h>

namespace {
using freeink::SdmmcBlockDevice;
constexpr bool PLUS = FREEINK_DEVICE_METALIO_EINK4_PLUS != 0;
constexpr int SPEED_KHZ = PLUS ? 20000 : 40000;

bool mount(SdmmcBlockDevice& device, int cardMaxKhz) {
  fakeCard::maxKhz = cardMaxKhz;
  fakeCard::attempts.clear();
  return device.begin(BoardConfig::SdmmcPins{});
}

TEST(MetalioSdSpeed, MountsOnceAtTheBoardSpeed) {
  SdmmcBlockDevice device;
  EXPECT_TRUE(mount(device, 40000));
  EXPECT_EQ(fakeCard::attempts, (std::vector<int>{SPEED_KHZ}));
  EXPECT_EQ(fakeCard::width, 4);
  device.end();
}

TEST(MetalioSdSpeed, CardLimitedTo20MHzMountsOnThe4Plus) {
  SdmmcBlockDevice device;
  EXPECT_EQ(mount(device, 20000), PLUS);
  device.end();
}

TEST(MetalioSdSpeed, NoCardKeepsTheFourAttemptsAndTheSpeed) {
  SdmmcBlockDevice device;
  EXPECT_FALSE(mount(device, 0));
  EXPECT_EQ(fakeCard::attempts, (std::vector<int>(4, SPEED_KHZ)));
  EXPECT_EQ(device.beginError(), SdmmcBlockDevice::BeginError::CardNotDetected);
}
}  // namespace
