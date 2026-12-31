#include <gtest/gtest.h>

#include "TouchLineWatch.h"

namespace {
void feed(TouchLineWatch& watch, const char* line, const char* finger) {
  for (; *line; ++line, ++finger) watch.sample(*line == '1', *finger == '1');
}

std::string text(const TouchLineWatch& watch) {
  char out[112];
  watch.describe(out, sizeof(out));
  return out;
}
}  // namespace

TEST(TouchLineWatch, FollowsTheFingerEvenAPassEarlyOrLate) {
  TouchLineWatch watch;
  feed(watch, "0011110001110",  //
       "0001111000110");
  EXPECT_EQ(text(watch), "touches=2 high=2 dropped=0 released=2 stray=0 now=low");
}

TEST(TouchLineWatch, LineNotWired) {
  TouchLineWatch watch;
  feed(watch, "00000000", "01100110");
  EXPECT_EQ(text(watch), "touches=2 high=0 dropped=0 released=0 stray=0 now=low");
}

TEST(TouchLineWatch, LineStuckHighIsNeverReleased) {
  TouchLineWatch watch;
  feed(watch, "11111111", "00110110");
  EXPECT_EQ(text(watch), "touches=2 high=2 dropped=0 released=0 stray=0 now=high");
}

TEST(TouchLineWatch, CountsStrayLevelsWithoutAFinger) {
  TouchLineWatch watch;
  feed(watch, "0101100", "0000000");
  EXPECT_EQ(text(watch), "touches=0 high=0 dropped=0 released=0 stray=2 now=low");
}

TEST(TouchLineWatch, ALineThatPulsesUnderTheFingerCountsOncePerTouch) {
  TouchLineWatch watch;
  feed(watch, "010101100", "011111100");
  EXPECT_EQ(text(watch), "touches=1 high=1 dropped=1 released=1 stray=0 now=low");
}
