// T-BOOT: the token a silent restart leaves in RTC memory, as setup() reads it back.
#include <gtest/gtest.h>

#include "SilentRestart.h"

namespace {

// Every test starts from a token read and cleared by a previous boot.
class SilentRestartTokenTest : public ::testing::Test {
 protected:
  void SetUp() override {
    clearSilentRebootToken();
    clearSilentRestartReaderPageBuild();
  }
};

TEST_F(SilentRestartTokenTest, RestartCarriesTargetPayloadAndLight) {
  armSilentRebootToken(SilentRebootKind::Restart, static_cast<uint32_t>(NetworkBootTarget::OPDS), 0x1234u, true);
  EXPECT_TRUE(silentRebootTokenArmed());

  const SilentRebootToken token = takeSilentRebootToken();
  EXPECT_TRUE(token.isSilentReboot);
  EXPECT_FALSE(token.isSleepSyncWake);
  EXPECT_TRUE(token.hasRestartFrontlight);
  EXPECT_TRUE(token.restartFrontlightOn);
  EXPECT_TRUE(token.isValidTarget);
  EXPECT_EQ(token.target, static_cast<uint32_t>(NetworkBootTarget::OPDS));
  EXPECT_EQ(token.payload, 0x1234u);
}

TEST_F(SilentRestartTokenTest, ReadingClearsTheToken) {
  armSilentRebootToken(SilentRebootKind::Restart, SILENT_REBOOT_TARGET_READER, 1, true);
  (void)takeSilentRebootToken();
  EXPECT_FALSE(silentRebootTokenArmed());

  const SilentRebootToken again = takeSilentRebootToken();
  EXPECT_FALSE(again.isSilentReboot);
  EXPECT_FALSE(again.isSleepSyncWake);
  EXPECT_FALSE(again.hasRestartFrontlight);
  EXPECT_EQ(again.target, 0u);
  EXPECT_EQ(again.payload, 0u);
}

TEST_F(SilentRestartTokenTest, LightOffIsStillAKnownLightState) {
  armSilentRebootToken(SilentRebootKind::Restart, SILENT_REBOOT_TARGET_HOME, 0, false);
  const SilentRebootToken token = takeSilentRebootToken();
  EXPECT_TRUE(token.hasRestartFrontlight);
  EXPECT_FALSE(token.restartFrontlightOn);
  EXPECT_EQ(token.target, SILENT_REBOOT_TARGET_HOME);
}

TEST_F(SilentRestartTokenTest, ClearedTokenIsAnOrdinaryBoot) {
  armSilentRebootToken(SilentRebootKind::Restart, SILENT_REBOOT_TARGET_READER, 1, true);
  clearSilentRebootToken();
  const SilentRebootToken token = takeSilentRebootToken();
  EXPECT_FALSE(token.isSilentReboot);
  EXPECT_FALSE(token.hasRestartFrontlight);
  EXPECT_EQ(token.target, 0u);
  EXPECT_EQ(token.payload, 0u);
}

TEST_F(SilentRestartTokenTest, SleepSyncWakeIsNotASilentRestart) {
  armSilentRebootToken(SilentRebootKind::SleepSyncWake, 0, 0, true);
  EXPECT_FALSE(silentRebootTokenArmed());

  const SilentRebootToken token = takeSilentRebootToken();
  EXPECT_FALSE(token.isSilentReboot);
  EXPECT_TRUE(token.isSleepSyncWake);
  // The light state rides with the wake too, as before the extraction.
  EXPECT_TRUE(token.hasRestartFrontlight);
  EXPECT_TRUE(token.restartFrontlightOn);
  EXPECT_EQ(token.target, 0u);
  EXPECT_EQ(token.payload, 0u);
}

TEST_F(SilentRestartTokenTest, UnknownTargetLandsHomeWithoutPayload) {
  for (const uint32_t target : {4u, 5u, 9u, 10u, 31u, 38u, 0x3FFFFFFFu}) {
    armSilentRebootToken(SilentRebootKind::Restart, target, 5, false);
    const SilentRebootToken token = takeSilentRebootToken();
    EXPECT_TRUE(token.isSilentReboot) << target;
    EXPECT_FALSE(token.isValidTarget) << target;
    EXPECT_EQ(token.target, 0u) << target;
    EXPECT_EQ(token.payload, 0u) << target;
  }
}

TEST_F(SilentRestartTokenTest, EveryKnownTargetSurvives) {
  for (uint32_t target = 0; target < 64; ++target) {
    if (target > SILENT_REBOOT_TARGET_READER && !isNetworkBootTargetValue(target)) continue;
    armSilentRebootToken(SilentRebootKind::Restart, target, 0xABCDu, true);
    const SilentRebootToken token = takeSilentRebootToken();
    EXPECT_TRUE(token.isValidTarget) << target;
    EXPECT_EQ(token.target, target);
    EXPECT_EQ(token.payload, 0xABCDu);
  }
}

TEST_F(SilentRestartTokenTest, RestartCountRunsFromTheLastColdBoot) {
  EXPECT_EQ(startSilentRestartCount(true), 0u);
  countSilentRestart();
  countSilentRestart();
  countSilentRestart();
  EXPECT_EQ(startSilentRestartCount(false), 3u);  // A software restart keeps the count.
  EXPECT_EQ(startSilentRestartCount(true), 0u);   // Power-on starts again.
}

TEST_F(SilentRestartTokenTest, PageBuildResumesOnlyTheSameBook) {
  armSilentRestartReaderPageBuild("/books/A.epub", 3, 17, true);
  uint16_t spine = 99;
  uint16_t page = 99;
  bool autoTurn = true;
  EXPECT_FALSE(consumeSilentRestartReaderPageBuild("/books/B.epub", spine, page, autoTurn));
  EXPECT_FALSE(autoTurn);
  EXPECT_EQ(spine, 99);  // Untouched when the book differs.
  // The mismatch consumed it.
  EXPECT_FALSE(consumeSilentRestartReaderPageBuild("/books/A.epub", spine, page, autoTurn));

  armSilentRestartReaderPageBuild("/books/A.epub", 3, 17, true);
  ASSERT_TRUE(consumeSilentRestartReaderPageBuild("/books/A.epub", spine, page, autoTurn));
  EXPECT_EQ(spine, 3);
  EXPECT_EQ(page, 17);
  EXPECT_TRUE(autoTurn);
  EXPECT_FALSE(consumeSilentRestartReaderPageBuild("/books/A.epub", spine, page, autoTurn));
}

TEST_F(SilentRestartTokenTest, PageBuildKeepsFullSixteenBitPositions) {
  armSilentRestartReaderPageBuild("/books/A.epub", 0xFFFF, 0xFFFE, false);
  uint16_t spine = 0;
  uint16_t page = 0;
  bool autoTurn = true;
  ASSERT_TRUE(consumeSilentRestartReaderPageBuild("/books/A.epub", spine, page, autoTurn));
  EXPECT_EQ(spine, 0xFFFF);
  EXPECT_EQ(page, 0xFFFE);
  EXPECT_FALSE(autoTurn);
}

TEST_F(SilentRestartTokenTest, ClearedPageBuildIsNotResumed) {
  armSilentRestartReaderPageBuild("/books/A.epub", 1, 2, false);
  clearSilentRestartReaderPageBuild();
  uint16_t spine = 0;
  uint16_t page = 0;
  bool autoTurn = false;
  EXPECT_FALSE(consumeSilentRestartReaderPageBuild("/books/A.epub", spine, page, autoTurn));
}

}  // namespace
