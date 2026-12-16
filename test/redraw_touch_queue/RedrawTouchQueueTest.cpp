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
}  // namespace

TEST(RedrawTouchQueueTest, RoutesLiveTouchesWhenNothingIsQueued) {
  RedrawTouchQueue queue;
  fui::InputSnapshot out;
  EXPECT_FALSE(queue.next(true, idle, out));
  ASSERT_TRUE(queue.next(true, press(10, 20), out));
  EXPECT_TRUE(out.touchPressed);
  EXPECT_EQ(out.touchX, 10);
  ASSERT_TRUE(queue.next(true, held(11, 21), out));  // sliders still follow the finger
  EXPECT_TRUE(out.touchHeld);
  ASSERT_TRUE(queue.next(true, release(12, 22), out));
  EXPECT_TRUE(out.touchReleased);
}

TEST(RedrawTouchQueueTest, TapDuringRedrawIsReplayedInOrderAfterIt) {
  RedrawTouchQueue queue;
  fui::InputSnapshot out;
  EXPECT_FALSE(queue.next(true, idle, out));  // first frame shown
  // A whole tap while the render task rebuilds the interaction table.
  EXPECT_FALSE(queue.next(false, press(40, 50), out));
  EXPECT_FALSE(queue.next(false, idle, out));
  EXPECT_FALSE(queue.next(false, release(41, 51), out));
  EXPECT_EQ(queue.pending(), 2);
  // One event per loop pass, press before release, at the original points.
  ASSERT_TRUE(queue.next(true, idle, out));
  EXPECT_TRUE(out.touchPressed);
  EXPECT_FALSE(out.touchReleased);
  EXPECT_EQ(out.touchX, 40);
  ASSERT_TRUE(queue.next(true, idle, out));
  EXPECT_TRUE(out.touchReleased);
  EXPECT_EQ(out.touchY, 51);
  EXPECT_FALSE(queue.next(true, idle, out));
  EXPECT_EQ(queue.pending(), 0);
}

TEST(RedrawTouchQueueTest, LiveTapWaitsBehindQueuedOnes) {
  RedrawTouchQueue queue;
  fui::InputSnapshot out;
  queue.next(true, idle, out);
  queue.next(false, press(1, 1), out);
  // The redraw ends on the frame of the release: the press goes first.
  ASSERT_TRUE(queue.next(true, release(2, 2), out));
  EXPECT_TRUE(out.touchPressed);
  ASSERT_TRUE(queue.next(true, idle, out));
  EXPECT_TRUE(out.touchReleased);
  EXPECT_EQ(out.touchX, 2);
}

TEST(RedrawTouchQueueTest, LongPressReleaseKeepsItsKind) {
  RedrawTouchQueue queue;
  fui::InputSnapshot out;
  queue.next(true, idle, out);
  queue.next(false, release(5, 6, true), out);
  ASSERT_TRUE(queue.next(true, idle, out));
  EXPECT_TRUE(out.touchReleased);
  EXPECT_TRUE(out.longPress);
}

TEST(RedrawTouchQueueTest, TouchesBeforeTheFirstFrameAimedAtAnotherScreen) {
  RedrawTouchQueue queue;
  fui::InputSnapshot out;
  EXPECT_FALSE(queue.next(false, press(3, 3), out));
  EXPECT_FALSE(queue.next(false, release(3, 3), out));
  EXPECT_EQ(queue.pending(), 0);
  EXPECT_FALSE(queue.next(true, idle, out));
  // Entering a new screen forgets the old one's frame.
  queue.next(false, press(4, 4), out);
  queue.reset();
  EXPECT_FALSE(queue.next(false, press(4, 4), out));
  EXPECT_EQ(queue.pending(), 0);
}

TEST(RedrawTouchQueueTest, DragFramesAreNotQueued) {
  RedrawTouchQueue queue;
  fui::InputSnapshot out;
  queue.next(true, idle, out);
  EXPECT_FALSE(queue.next(false, held(7, 7), out));
  EXPECT_EQ(queue.pending(), 0);
  queue.next(false, press(8, 8), out);
  // While a queued tap waits, a live drag frame is dropped rather than reordered.
  ASSERT_TRUE(queue.next(true, held(9, 9), out));
  EXPECT_TRUE(out.touchPressed);
  EXPECT_EQ(queue.pending(), 0);
}

TEST(RedrawTouchQueueTest, OverflowDropsEverythingRatherThanHalfAGesture) {
  RedrawTouchQueue queue;
  fui::InputSnapshot out;
  queue.next(true, idle, out);
  for (int i = 0; i < RedrawTouchQueue::CAPACITY; ++i) queue.next(false, i % 2 ? release(i, i) : press(i, i), out);
  EXPECT_EQ(queue.pending(), RedrawTouchQueue::CAPACITY);
  queue.next(false, press(99, 99), out);
  EXPECT_EQ(queue.pending(), 0);
  EXPECT_FALSE(queue.next(true, idle, out));
}
