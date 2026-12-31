#include <gtest/gtest.h>

#include <vector>

#include "util/HomeKeyTaps.h"

namespace {
using Tap = HomeKeyTaps::Tap;
struct Seen {
  Tap tap;
  uint32_t at;
  bool operator==(const Seen&) const = default;
};
struct Touch {
  uint32_t from, to;
};

// The main loop, every 10 ms, over the key touched at these times.
std::vector<Seen> play(const std::vector<Touch>& touches, const uint32_t end) {
  HomeKeyTaps taps;
  std::vector<Seen> seen;
  for (uint32_t now = 0; now <= end; now += 10) {
    bool pressed = false, tapped = false;
    for (const Touch& touch : touches) {
      pressed = pressed || touch.from == now;
      tapped = tapped || touch.to == now;
    }
    const Tap tap = taps.update(pressed, tapped, now);
    if (tap != Tap::None) seen.push_back({tap, now});
  }
  return seen;
}
}  // namespace

TEST(HomeKeyTaps, OneTapAnswersOnceASecondCanNoLongerBegin) {
  EXPECT_EQ(play({{100, 200}}, 2000), (std::vector<Seen>{{Tap::Single, 410}}));
}

TEST(HomeKeyTaps, TwoTapsAreOneDoubleTap) {
  EXPECT_EQ(play({{100, 180}, {300, 380}}, 2000), (std::vector<Seen>{{Tap::Double, 380}}));
  // A slow second tap: it began in time, 320 ms from one release to the other.
  EXPECT_EQ(play({{100, 200}, {380, 520}}, 2000), (std::vector<Seen>{{Tap::Double, 520}}));
}

TEST(HomeKeyTaps, TapsFurtherApartAreAllCounted) {
  std::vector<Touch> touches;
  for (uint32_t i = 0; i < 50; ++i) touches.push_back({i * 500, i * 500 + 100});
  const auto seen = play(touches, 50 * 500 + 1000);
  ASSERT_EQ(seen.size(), 50u);
  for (const Seen& one : seen) EXPECT_EQ(one.tap, Tap::Single);
}

TEST(HomeKeyTaps, ASecondTouchThatSlidesAwayGivesTheFirstTapBack) {
  EXPECT_EQ(play({{100, 200}, {300, 999999}}, 3000), (std::vector<Seen>{{Tap::Single, 1210}}));
}

TEST(HomeKeyTaps, ALoopThatWasBusyStillSeesTwoTaps) {
  HomeKeyTaps taps;
  EXPECT_EQ(taps.update(true, true, 1000), Tap::None);
  EXPECT_EQ(taps.update(true, true, 1001), Tap::Double);
  // Without the touch of the second one, and long after: a new first tap.
  EXPECT_EQ(taps.update(false, true, 2000), Tap::None);
  EXPECT_EQ(taps.update(false, true, 4000), Tap::Single);
  EXPECT_TRUE(taps.pending());
  EXPECT_TRUE(taps.cancel());
  EXPECT_EQ(taps.update(false, false, 9000), Tap::None);
}
