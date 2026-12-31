#include <BoardConfig.h>
#include <HalPowerManager.h>
#include <WiFi.h>
#include <gtest/gtest.h>

#include <optional>

class HalPowerManagerTest : public testing::Test {
 protected:
  static void SetUpTestSuite() { powerManager.begin(); }
  void SetUp() override {
    WiFi.value = WIFI_MODE_NULL;
    power_test::frequencyFails = false;
    powerManager.setPowerSaving(false);
    power_test::now = 1;
    power_test::gaugeReads = 0;
    power_test::percentage = 80;
    power_test::gaugeFails = false;
    BoardConfig::ACTIVE = {};
  }
};

TEST_F(HalPowerManagerTest, GaugeReadsAreDemandDrivenAndCachedForThirtySeconds) {
  HalPowerManager manager;
  EXPECT_EQ(manager.getBatteryPercentage(), 80);
  power_test::percentage = 79;
  power_test::now = 30000;
  EXPECT_EQ(manager.getBatteryPercentage(), 80);
  EXPECT_EQ(power_test::gaugeReads, 1u);
  power_test::now = 30001;
  EXPECT_EQ(manager.getBatteryPercentage(), 79);
  EXPECT_EQ(power_test::gaugeReads, 2u);
}

TEST_F(HalPowerManagerTest, FailedGaugeReadPreservesLastValueAndBacksOff) {
  HalPowerManager manager;
  EXPECT_EQ(manager.getBatteryPercentage(), 80);
  power_test::now += 30000;
  power_test::gaugeFails = true;
  EXPECT_EQ(manager.getBatteryPercentage(), 80);
  power_test::gaugeFails = false;
  power_test::percentage = 78;
  power_test::now += 29999;
  EXPECT_EQ(manager.getBatteryPercentage(), 80);
  EXPECT_EQ(power_test::gaugeReads, 2u);
  ++power_test::now;
  EXPECT_EQ(manager.getBatteryPercentage(), 78);
}

TEST_F(HalPowerManagerTest, AdcReadsStayStableAcrossStatusBarMeasurementAndDrawing) {
  HalPowerManager manager;
  BoardConfig::ACTIVE.batteryGauge.gaugeAddr = 0;
  EXPECT_EQ(manager.getBatteryPercentage(), 80);
  power_test::percentage = 70;
  for (int i = 0; i < 12; ++i) {
    power_test::now += 10;
    EXPECT_EQ(manager.getBatteryPercentage(), 80);
  }
  EXPECT_EQ(power_test::gaugeReads, 1u);
  power_test::now = 30001;
  EXPECT_EQ(manager.getBatteryPercentage(), 79);
  EXPECT_EQ(power_test::gaugeReads, 2u);
  power_test::percentage = 90;
  EXPECT_EQ(manager.getBatteryPercentage(), 79);
  EXPECT_EQ(power_test::gaugeReads, 2u);
}

TEST_F(HalPowerManagerTest, AdcZeroIsAValidCachedSample) {
  HalPowerManager manager;
  BoardConfig::ACTIVE.batteryGauge.gaugeAddr = 0;
  power_test::percentage = 0;
  EXPECT_EQ(manager.getBatteryPercentage(), 0);
  power_test::percentage = 100;
  EXPECT_EQ(manager.getBatteryPercentage(), 0);
  EXPECT_EQ(power_test::gaugeReads, 1u);
  power_test::now += 30000;
  EXPECT_EQ(manager.getBatteryPercentage(), 10);
}

TEST_F(HalPowerManagerTest, BatteryReadsAtBootTimeZeroAreCached) {
  for (const int gaugeAddr : {0, 1}) {
    HalPowerManager manager;
    BoardConfig::ACTIVE.batteryGauge.gaugeAddr = gaugeAddr;
    power_test::now = 0;
    power_test::percentage = 80;
    power_test::gaugeReads = 0;
    EXPECT_EQ(manager.getBatteryPercentage(), 80);
    power_test::now = 1;
    power_test::percentage = 70;
    EXPECT_EQ(manager.getBatteryPercentage(), 80);
    EXPECT_EQ(power_test::gaugeReads, 1u);
  }
}

TEST_F(HalPowerManagerTest, BatteryPollIntervalSurvivesClockWrap) {
  for (const int gaugeAddr : {0, 1}) {
    HalPowerManager manager;
    BoardConfig::ACTIVE.batteryGauge.gaugeAddr = gaugeAddr;
    power_test::now = ~0UL - 100;
    power_test::percentage = 80;
    power_test::gaugeReads = 0;
    EXPECT_EQ(manager.getBatteryPercentage(), 80);
    power_test::percentage = 70;
    power_test::now += 29999;
    EXPECT_EQ(manager.getBatteryPercentage(), 80);
    EXPECT_EQ(power_test::gaugeReads, 1u);
    ++power_test::now;
    EXPECT_EQ(manager.getBatteryPercentage(), gaugeAddr == 0 ? 79 : 70);
    EXPECT_EQ(power_test::gaugeReads, 2u);
  }
}

TEST_F(HalPowerManagerTest, OverlappingLocksCanEndOutOfOrder) {
  powerManager.setPowerSaving(true);
  EXPECT_EQ(power_test::frequency, HalPowerManager::LOW_POWER_FREQ);
  std::optional<HalPowerManager::Lock> first(std::in_place);
  std::optional<HalPowerManager::Lock> second(std::in_place);
  EXPECT_EQ(power_test::frequency, 160);
  first.reset();
  powerManager.setPowerSaving(true);
  EXPECT_EQ(power_test::frequency, 160);
  second.reset();
  powerManager.setPowerSaving(true);
  EXPECT_EQ(power_test::frequency, HalPowerManager::LOW_POWER_FREQ);
}

TEST_F(HalPowerManagerTest, NestedLockDoesNotReleaseOuterLock) {
  {
    HalPowerManager::Lock outer;
    {
      HalPowerManager::Lock inner;
    }
    powerManager.setPowerSaving(true);
    EXPECT_EQ(power_test::frequency, 160);
  }
  powerManager.setPowerSaving(true);
  EXPECT_EQ(power_test::frequency, HalPowerManager::LOW_POWER_FREQ);
}

TEST_F(HalPowerManagerTest, WifiStillPreventsCpuThrottling) {
  WiFi.value = WIFI_MODE_STA;
  powerManager.setPowerSaving(true);
  EXPECT_EQ(power_test::frequency, 160);
  WiFi.value = WIFI_MODE_NULL;
  powerManager.setPowerSaving(true);
  EXPECT_EQ(power_test::frequency, HalPowerManager::LOW_POWER_FREQ);
}

TEST_F(HalPowerManagerTest, FailedFrequencyChangeCanBeRetried) {
  power_test::frequencyFails = true;
  powerManager.setPowerSaving(true);
  EXPECT_EQ(power_test::frequency, 160);
  power_test::frequencyFails = false;
  powerManager.setPowerSaving(true);
  EXPECT_EQ(power_test::frequency, HalPowerManager::LOW_POWER_FREQ);
}

// The 4 Plus's panel is fed by the CPU: a clock said to be restored that is not cuts every frame.
TEST_F(HalPowerManagerTest, NormalClockIsReadBackAndAskedAgain) {
  powerManager.setPowerSaving(true);
  ASSERT_EQ(power_test::frequency, HalPowerManager::LOW_POWER_FREQ);
  EXPECT_FALSE(powerManager.fullSpeed());
  power_test::frequencyIgnored = 2;
  {
    HalPowerManager::Lock refresh;
    EXPECT_EQ(power_test::frequency, 160);
    EXPECT_TRUE(powerManager.fullSpeed());
  }
  powerManager.setPowerSaving(true);
  power_test::frequencyIgnored = 3;
  {
    HalPowerManager::Lock refresh;
    EXPECT_FALSE(powerManager.fullSpeed());
    HalPowerManager::Lock next;
    EXPECT_TRUE(powerManager.fullSpeed()) << "a failed restore must be tried again by the next lock";
  }
  power_test::frequencyIgnored = 0;
}

TEST_F(HalPowerManagerTest, TheCardRestsOnlyWhereSleepCutsItsPower) {
  BoardConfig::ACTIVE.sd.powerEnable = -1;
  EXPECT_FALSE(HalPowerManager::sleepCutsCardPower());
  BoardConfig::ACTIVE.sd.powerEnable = 12;
  EXPECT_TRUE(HalPowerManager::sleepCutsCardPower());
}

// SDK-1-b: a gauge that never answers (an EEGO A4 with a silent CW2015 and no ADC fallback)
// leaves the level unknown, not 0 %, until a read succeeds; a later failure keeps it known.
TEST_F(HalPowerManagerTest, ASilentGaugeLeavesTheLevelUnknown) {
  BoardConfig::ACTIVE.batteryGauge.gaugeAddr = 0x62;
  HalPowerManager manager;
  power_test::gaugeFails = true;
  EXPECT_FALSE(manager.batteryPercentageKnown());
  EXPECT_EQ(manager.getBatteryPercentage(), 0);
  power_test::now += 30001;
  EXPECT_FALSE(manager.batteryPercentageKnown());
  power_test::gaugeFails = false;
  power_test::now += 30001;
  EXPECT_TRUE(manager.batteryPercentageKnown());
  EXPECT_EQ(manager.getBatteryPercentage(), 80);
  power_test::gaugeFails = true;
  power_test::now += 30001;
  EXPECT_TRUE(manager.batteryPercentageKnown());
  EXPECT_EQ(manager.getBatteryPercentage(), 80);
}

TEST_F(HalPowerManagerTest, AnAdcReadingIsAlwaysKnown) {
  BoardConfig::ACTIVE.batteryGauge.gaugeAddr = 0;
  HalPowerManager manager;
  power_test::percentage = 0;
  EXPECT_TRUE(manager.batteryPercentageKnown());
  EXPECT_EQ(manager.getBatteryPercentage(), 0);
}

TEST_F(HalPowerManagerTest, FullSpeedRequestsSkipRadioQueriesAndActivationRestoresClock) {
  WiFi.modeReads = 0;
  for (int i = 0; i < 100; ++i) powerManager.setPowerSaving(false);
  {
    HalPowerManager::Lock lock;
    powerManager.setPowerSaving(true);
  }
  EXPECT_EQ(WiFi.modeReads, 0u);
  powerManager.setPowerSaving(true);
  EXPECT_EQ(power_test::frequency, HalPowerManager::LOW_POWER_FREQ);
  WiFi.value = WIFI_MODE_AP;
  powerManager.setPowerSaving(true);
  EXPECT_EQ(power_test::frequency, 160);
  EXPECT_EQ(WiFi.modeReads, 2u);
}
