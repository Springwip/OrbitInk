#include <RedrawTouchQueue.h>
#include <gtest/gtest.h>

namespace fui = freeink::ui;

namespace {
fui::InputSnapshot press(int x, int y) {
  fui::InputSnapshot s;
  s.touchPressed = true;
  s.touchX = static_cast<int16_t>(x);
  s.touchY = static_cast<int16_t>(y);
  return s;
}
fui::InputSnapshot release(int x, int y, bool longPress = false) {
  fui::InputSnapshot s;
  s.touchReleased = true;
  s.longPress = longPress;
  s.touchX = static_cast<int16_t>(x);
  s.touchY = static_cast<int16_t>(y);
  return s;
}
fui::InputSnapshot held(int x, int y) {
  fui::InputSnapshot s;
  s.touchHeld = true;
  s.touchX = static_cast<int16_t>(x);
  s.touchY = static_cast<int16_t>(y);
  return s;
}
const fui::InputSnapshot idle{};

using Target = RedrawTouchQueue::Target;

// A screen of 100 px wide controls (action 1, value = column), shifted by
// `offset` px: shifting it is a redraw that moved the content under the finger.
struct FakeScreen {
  int offset = 0;
  bool blank = false;      // nothing tappable
  int hiddenFrom = 10000;  // controls at x >= hiddenFrom gone
  Target operator()(const int16_t x, const int16_t) const {
    if (blank || x < offset || x >= hiddenFrom) return Target{};
    return Target{1, static_cast<int16_t>((x - offset) / 100)};
  }
};
}  // namespace

TEST(RedrawTouchQueueTest, RoutesLiveTouchesWhenNothingIsQueued) {
  RedrawTouchQueue queue;
  const FakeScreen screen;
  fui::InputSnapshot out;
  EXPECT_FALSE(queue.next(true, idle, out, screen));
  ASSERT_TRUE(queue.next(true, press(10, 20), out, screen));
  EXPECT_TRUE(out.touchPressed);
  EXPECT_EQ(out.touchX, 10);
  ASSERT_TRUE(queue.next(true, held(11, 21), out, screen));  // sliders still follow the finger
  EXPECT_TRUE(out.touchHeld);
  ASSERT_TRUE(queue.next(true, release(12, 22), out, screen));
  EXPECT_TRUE(out.touchReleased);
}

TEST(RedrawTouchQueueTest, TapDuringRedrawIsReplayedInOrderAfterIt) {
  RedrawTouchQueue queue;
  const FakeScreen screen;
  fui::InputSnapshot out;
  EXPECT_FALSE(queue.next(true, idle, out, screen));  // first frame shown
  // A whole tap while the render task rebuilds the interaction table.
  EXPECT_FALSE(queue.next(false, press(40, 50), out, screen));
  EXPECT_FALSE(queue.next(false, idle, out, screen));
  EXPECT_FALSE(queue.next(false, release(41, 51), out, screen));
  EXPECT_EQ(queue.pending(), 2);
  // One event per loop pass, press before release, at the original points.
  ASSERT_TRUE(queue.next(true, idle, out, screen));
  EXPECT_TRUE(out.touchPressed);
  EXPECT_FALSE(out.touchReleased);
  EXPECT_EQ(out.touchX, 40);
  ASSERT_TRUE(queue.next(true, idle, out, screen));
  EXPECT_TRUE(out.touchReleased);
  EXPECT_EQ(out.touchY, 51);
  EXPECT_FALSE(queue.next(true, idle, out, screen));
  EXPECT_EQ(queue.pending(), 0);
}

TEST(RedrawTouchQueueTest, LiveTapWaitsBehindQueuedOnes) {
  RedrawTouchQueue queue;
  const FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  queue.next(false, press(1, 1), out, screen);
  // The redraw ends on the frame of the release: the press goes first.
  ASSERT_TRUE(queue.next(true, release(2, 2), out, screen));
  EXPECT_TRUE(out.touchPressed);
  ASSERT_TRUE(queue.next(true, idle, out, screen));
  EXPECT_TRUE(out.touchReleased);
  EXPECT_EQ(out.touchX, 2);
}

TEST(RedrawTouchQueueTest, LongPressReleaseKeepsItsKind) {
  RedrawTouchQueue queue;
  const FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  queue.next(false, release(5, 6, true), out, screen);
  ASSERT_TRUE(queue.next(true, idle, out, screen));
  EXPECT_TRUE(out.touchReleased);
  EXPECT_TRUE(out.longPress);
}

TEST(RedrawTouchQueueTest, TouchesBeforeTheFirstFrameAimedAtAnotherScreen) {
  RedrawTouchQueue queue;
  const FakeScreen screen;
  fui::InputSnapshot out;
  EXPECT_FALSE(queue.next(false, press(3, 3), out, screen));
  EXPECT_FALSE(queue.next(false, release(3, 3), out, screen));
  EXPECT_EQ(queue.pending(), 0);
  EXPECT_FALSE(queue.next(true, idle, out, screen));
  // Entering a new screen forgets the old one's frame.
  queue.next(false, press(4, 4), out, screen);
  queue.reset();
  EXPECT_FALSE(queue.next(false, press(4, 4), out, screen));
  EXPECT_EQ(queue.pending(), 0);
}

TEST(RedrawTouchQueueTest, DragFramesAreNotQueued) {
  RedrawTouchQueue queue;
  const FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  EXPECT_FALSE(queue.next(false, held(7, 7), out, screen));
  EXPECT_EQ(queue.pending(), 0);
  queue.next(false, press(8, 8), out, screen);
  // While a queued tap waits, a live drag frame is dropped rather than reordered.
  ASSERT_TRUE(queue.next(true, held(9, 9), out, screen));
  EXPECT_TRUE(out.touchPressed);
  EXPECT_EQ(queue.pending(), 0);
}

TEST(RedrawTouchQueueTest, OverflowDropsEverythingRatherThanHalfAGesture) {
  RedrawTouchQueue queue;
  const FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  for (int i = 0; i < RedrawTouchQueue::CAPACITY; ++i)
    queue.next(false, i % 2 ? release(i, i) : press(i, i), out, screen);
  EXPECT_EQ(queue.pending(), RedrawTouchQueue::CAPACITY);
  queue.next(false, press(99, 99), out, screen);
  EXPECT_EQ(queue.pending(), 0);
  EXPECT_FALSE(queue.next(true, idle, out, screen));
}

// REPLAY-1: a replay presses only what the user saw.
TEST(RedrawTouchQueueTest, TapOnContentThatMovedDuringTheRedrawIsDropped) {
  RedrawTouchQueue queue;
  FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  queue.next(false, press(150, 10), out, screen);  // column 1 on the old screen
  queue.next(false, release(150, 10), out, screen);
  EXPECT_EQ(queue.pending(), 2);
  screen.offset = 100;  // the rebuilt screen put column 0 under the finger
  EXPECT_FALSE(queue.next(true, idle, out, screen));
  EXPECT_EQ(queue.pending(), 0);
  EXPECT_FALSE(queue.next(true, idle, out, screen));
}

TEST(RedrawTouchQueueTest, TapWhereTheNewScreenAddedAControlIsDropped) {
  RedrawTouchQueue queue;
  FakeScreen screen;
  screen.blank = true;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  queue.next(false, press(50, 10), out, screen);
  queue.next(false, release(50, 10), out, screen);
  screen.blank = false;
  EXPECT_FALSE(queue.next(true, idle, out, screen));
  EXPECT_EQ(queue.pending(), 0);
}

TEST(RedrawTouchQueueTest, DroppedPressAlsoDropsItsLaterRelease) {
  RedrawTouchQueue queue;
  FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  queue.next(false, press(150, 10), out, screen);
  screen.offset = 100;
  EXPECT_FALSE(queue.next(true, idle, out, screen));  // press dropped, finger still down
  EXPECT_FALSE(queue.next(true, release(150, 10), out, screen));
  // The next contact is routed normally.
  ASSERT_TRUE(queue.next(true, press(250, 10), out, screen));
  EXPECT_TRUE(out.touchPressed);
}

TEST(RedrawTouchQueueTest, ReleaseOfALivePressOnMovedContentEndsTheContactOffScreen) {
  RedrawTouchQueue queue;
  FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  ASSERT_TRUE(queue.next(true, press(150, 10), out, screen));  // routed live
  queue.next(false, release(150, 10), out, screen);
  screen.offset = 100;
  ASSERT_TRUE(queue.next(true, idle, out, screen));
  EXPECT_TRUE(out.touchReleased);
  EXPECT_FALSE(out.longPress);
  EXPECT_EQ(out.touchX, -1);  // closes the router's contact, activates nothing
  EXPECT_EQ(out.touchY, -1);
}

TEST(RedrawTouchQueueTest, UnchangedReleaseOfALivePressKeepsItsPoint) {
  RedrawTouchQueue queue;
  const FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  queue.next(true, press(150, 10), out, screen);
  queue.next(false, release(150, 10), out, screen);
  ASSERT_TRUE(queue.next(true, idle, out, screen));
  EXPECT_EQ(out.touchX, 150);
}

TEST(RedrawTouchQueueTest, TwoTapsOnOneControlDuringOneRedrawActivateItOnce) {
  RedrawTouchQueue queue;
  const FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  for (int tap = 0; tap < 2; ++tap) {
    queue.next(false, press(150 + tap, 10), out, screen);
    queue.next(false, release(150 + tap, 10), out, screen);
  }
  EXPECT_EQ(queue.pending(), 4);
  ASSERT_TRUE(queue.next(true, idle, out, screen));
  EXPECT_TRUE(out.touchPressed);
  ASSERT_TRUE(queue.next(true, idle, out, screen));
  EXPECT_TRUE(out.touchReleased);
  EXPECT_FALSE(queue.next(true, idle, out, screen));  // the second tap is dropped whole
  EXPECT_EQ(queue.pending(), 0);
}

TEST(RedrawTouchQueueTest, TapsOnTwoControlsDuringOneRedrawBothReplay) {
  RedrawTouchQueue queue;
  const FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  queue.next(false, press(50, 10), out, screen);
  queue.next(false, release(50, 10), out, screen);
  queue.next(false, press(250, 10), out, screen);
  queue.next(false, release(250, 10), out, screen);
  int routed = 0;
  while (queue.next(true, idle, out, screen)) ++routed;
  EXPECT_EQ(routed, 4);
}

TEST(RedrawTouchQueueTest, ReplayedActivationAlsoCoversTheRedrawItStarts) {
  RedrawTouchQueue queue;
  const FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  const auto tapDuringRedraw = [&] {
    queue.next(false, press(150, 10), out, screen);
    queue.next(false, release(150, 10), out, screen);
    int routed = 0;
    while (queue.next(true, idle, out, screen)) ++routed;
    return routed;
  };
  EXPECT_EQ(tapDuringRedraw(), 2);  // replayed: the toggle flips and redraws
  EXPECT_EQ(tapDuringRedraw(), 0);  // during that redraw: the same change of mind
  EXPECT_EQ(tapDuringRedraw(), 2);  // a later redraw: a new decision
}

TEST(RedrawTouchQueueTest, LiveTapThenTapDuringItsRedrawActivatesOnce) {
  // L2 REPLAY-1 (b): a tap routed live flips the toggle and starts the redraw;
  // tapping it again while that redraw draws must not flip it back.
  RedrawTouchQueue queue;
  const FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  ASSERT_TRUE(queue.next(true, press(150, 10), out, screen));
  ASSERT_TRUE(queue.next(true, release(150, 10), out, screen));  // live activation
  queue.next(false, press(152, 10), out, screen);
  queue.next(false, release(152, 10), out, screen);
  EXPECT_EQ(queue.pending(), 2);
  EXPECT_FALSE(queue.next(true, idle, out, screen));
  EXPECT_EQ(queue.pending(), 0);
}

TEST(RedrawTouchQueueTest, LiveTapThenTapOnAnotherControlDuringItsRedrawReplays) {
  RedrawTouchQueue queue;
  const FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  queue.next(true, press(150, 10), out, screen);
  queue.next(true, release(150, 10), out, screen);
  queue.next(false, press(250, 10), out, screen);
  queue.next(false, release(250, 10), out, screen);
  ASSERT_TRUE(queue.next(true, idle, out, screen));
  EXPECT_EQ(out.touchX, 250);
}

TEST(RedrawTouchQueueTest, OverflowWithTheFingerDownDropsItsRelease) {
  // PTR-1: the release of the press lost to an overflow is not replayed alone.
  RedrawTouchQueue queue;
  const FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  for (int i = 0; i < RedrawTouchQueue::CAPACITY; ++i)
    queue.next(false, i % 2 ? release(i * 100, 0) : press(i * 100, 0), out, screen);
  queue.next(false, press(450, 0), out, screen);  // overflow, finger still down
  EXPECT_EQ(queue.pending(), 0);
  EXPECT_FALSE(queue.next(false, release(450, 0), out, screen));
  EXPECT_EQ(queue.pending(), 0);
  EXPECT_FALSE(queue.next(true, idle, out, screen));
  // A live release of that contact is not routed either.
  queue.next(false, press(450, 0), out, screen);
  queue.next(false, press(460, 0), out, screen);
  queue.next(false, press(470, 0), out, screen);
  queue.next(false, press(480, 0), out, screen);
  queue.next(false, press(490, 0), out, screen);  // overflow again
  EXPECT_FALSE(queue.next(true, release(490, 0), out, screen));
}

TEST(RedrawTouchQueueTest, GestureWhoseReleaseLandsOnChangedContentIsDropped) {
  // L1 REL-t: the press still finds its control, the release does not.
  RedrawTouchQueue queue;
  FakeScreen screen;
  fui::InputSnapshot out;
  queue.next(true, idle, out, screen);
  queue.next(false, press(50, 10), out, screen);
  queue.next(false, release(250, 10), out, screen);  // finger slid to column 2
  screen.hiddenFrom = 200;                           // column 2 gone after the redraw
  EXPECT_FALSE(queue.next(true, idle, out, screen));
  EXPECT_EQ(queue.pending(), 0);
}

namespace {
// An app whose published table holds a row (action 1) under a button (action 3), a control at
// the probe bound (action PROBE_ACTIONS) and one just past it, as FreeInkApp reports them.
struct FakeApp {
  bool hitPublished(const int16_t x, const int16_t y, const fui::ActionId action, fui::Interaction& out) const {
    if (y < 0 || y >= 100) return false;
    if (action == 3 && x >= 40 && x < 60) return set(out, 3, 7);
    if (action == 1 && x >= 0 && x < 100) return set(out, 1, 2);
    if (action == RedrawTouchQueue::PROBE_ACTIONS + 1 && x >= 100 && x < 200) return set(out, action, 0);
    if (action == RedrawTouchQueue::PROBE_ACTIONS && x >= 200 && x < 300) return set(out, action, 5);
    return false;
  }
  static bool set(fui::Interaction& out, const fui::ActionId action, const int16_t value) {
    out = fui::Interaction{};
    out.action = action;
    out.value = value;
    return true;
  }
};
}  // namespace

TEST(RedrawTouchQueueTest, AnyTargetNamesTheLowestActionUnderThePoint) {
  const FakeApp app;
  const auto lookup = RedrawTouchQueue::anyTarget(app);
  EXPECT_EQ(lookup(10, 10), (Target{1, 2}));
  EXPECT_EQ(lookup(50, 10), (Target{1, 2})) << "same probe order at queue and replay time";
  EXPECT_EQ(lookup(150, 10), Target{}) << "actions above PROBE_ACTIONS are not probed";
  EXPECT_EQ(lookup(250, 10), (Target{RedrawTouchQueue::PROBE_ACTIONS, 5})) << "the bound itself is probed";
  EXPECT_EQ(lookup(10, 200), Target{});
}

TEST(RedrawTouchQueueTest, AnyTargetReplaysATapOnAnUnchangedScreen) {
  const FakeApp app;
  RedrawTouchQueue queue;
  fui::InputSnapshot out;
  queue.next(true, idle, out, RedrawTouchQueue::anyTarget(app));  // first frame drawn
  EXPECT_FALSE(queue.next(false, press(10, 10), out, RedrawTouchQueue::anyTarget(app)));
  EXPECT_FALSE(queue.next(false, release(10, 10), out, RedrawTouchQueue::anyTarget(app)));
  EXPECT_EQ(queue.pending(), 2);
  EXPECT_TRUE(queue.next(true, idle, out, RedrawTouchQueue::anyTarget(app)));
  EXPECT_TRUE(out.touchPressed);
  EXPECT_TRUE(queue.next(true, idle, out, RedrawTouchQueue::anyTarget(app)));
  EXPECT_TRUE(out.touchReleased);
}
