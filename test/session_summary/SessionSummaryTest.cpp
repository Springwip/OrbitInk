#include <gtest/gtest.h>

#include "SessionSummary.h"

namespace {

SessionSummary::Data session(const uint32_t seconds) {
  SessionSummary::Data data;
  data.seconds = seconds;
  data.pages = 12;
  data.startPercentX10 = 320;
  data.endPercentX10 = 410;
  return data;
}

TEST(SessionSummaryTest, KeepsOnlySessionsOfAMinuteOrMore) {
  SessionSummary::clear();
  SessionSummary::offer(session(59));
  EXPECT_FALSE(SessionSummary::pending());
  SessionSummary::offer(session(60));
  EXPECT_TRUE(SessionSummary::pending());
}

TEST(SessionSummaryTest, AShortSessionDropsTheOneWaiting) {
  SessionSummary::offer(session(600));
  SessionSummary::offer(session(5));
  EXPECT_FALSE(SessionSummary::pending());
}

TEST(SessionSummaryTest, TakeHandsItOverOnce) {
  SessionSummary::offer(session(120));
  SessionSummary::Data out;
  ASSERT_TRUE(SessionSummary::take(out));
  EXPECT_EQ(out.seconds, 120u);
  EXPECT_EQ(out.pages, 12u);
  EXPECT_FALSE(SessionSummary::take(out));
}

TEST(SessionSummaryTest, ClearDropsIt) {
  SessionSummary::offer(session(120));
  SessionSummary::clear();
  EXPECT_FALSE(SessionSummary::pending());
}

TEST(SessionSummaryTest, PercentInTenthsIsClamped) {
  EXPECT_EQ(SessionSummary::percentX10(-3.0f), 0);
  EXPECT_EQ(SessionSummary::percentX10(0.04f), 0);
  EXPECT_EQ(SessionSummary::percentX10(4.46f), 45);
  EXPECT_EQ(SessionSummary::percentX10(41.0f), 410);
  EXPECT_EQ(SessionSummary::percentX10(120.0f), 1000);
}

TEST(SessionSummaryTest, FormatsWholePercentsAndTenthsUnderTen) {
  char text[12];
  SessionSummary::formatPercent(410, text, sizeof(text));
  EXPECT_STREQ(text, "41\xC2\xA0%");
  SessionSummary::formatPercent(45, text, sizeof(text));
  EXPECT_STREQ(text, "4.5\xC2\xA0%");
  SessionSummary::formatPercent(40, text, sizeof(text));
  EXPECT_STREQ(text, "4\xC2\xA0%");
  SessionSummary::formatPercent(1000, text, sizeof(text));
  EXPECT_STREQ(text, "100\xC2\xA0%");
  SessionSummary::formatPercent(-1, text, sizeof(text));
  EXPECT_STREQ(text, "-");
}

}  // namespace
