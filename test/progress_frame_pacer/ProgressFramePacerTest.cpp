#include <ProgressFramePacer.h>
#include <gtest/gtest.h>

TEST(ProgressFramePacerTest, FirstFrameIsDrawnAtOnce) {
  ProgressFramePacer pacer;
  EXPECT_TRUE(pacer.due(64 * 1024, 1024 * 1024, 5000));
}

TEST(ProgressFramePacerTest, FramesInBetweenWaitForTheInterval) {
  ProgressFramePacer pacer;
  ASSERT_TRUE(pacer.due(0, 1000, 1000));
  for (uint32_t t = 1250; t < 3000; t += 250) EXPECT_FALSE(pacer.due(t / 10, 1000, t)) << t;
  EXPECT_TRUE(pacer.due(300, 1000, 3000));
  EXPECT_FALSE(pacer.due(310, 1000, 3100));
}

TEST(ProgressFramePacerTest, FinalFrameIsNeverHeldBack) {
  ProgressFramePacer pacer;
  ASSERT_TRUE(pacer.due(0, 1000, 1000));
  EXPECT_TRUE(pacer.due(1000, 1000, 1001));
}

TEST(ProgressFramePacerTest, UnknownSizeOnlyPaces) {
  ProgressFramePacer pacer;
  ASSERT_TRUE(pacer.due(10, 0, 1000));
  EXPECT_FALSE(pacer.due(20, 0, 1500));
  EXPECT_TRUE(pacer.due(30, 0, 3000));
}

TEST(ProgressFramePacerTest, ResetStartsANewDownload) {
  ProgressFramePacer pacer;
  ASSERT_TRUE(pacer.due(0, 1000, 1000));
  pacer.reset();
  EXPECT_TRUE(pacer.due(0, 500, 1100));
}

TEST(ProgressFramePacerTest, SurvivesTheMillisecondCounterWrapping) {
  ProgressFramePacer pacer;
  ASSERT_TRUE(pacer.due(0, 1000, 0xFFFFFF00u));
  EXPECT_FALSE(pacer.due(10, 1000, 0x00000100u));  // 512 ms later
  EXPECT_TRUE(pacer.due(20, 1000, 0x00000800u));   // 2304 ms later
}
