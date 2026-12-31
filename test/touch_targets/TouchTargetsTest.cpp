// Which touch targets answer while one screen replaces another.
#include <gtest/gtest.h>

#include "components/TouchRegistry.h"

namespace {
struct TouchTargets : testing::Test {
  TouchRegistry registry;
  int id = -1;
  void SetUp() override { registry.setEnabled(true); }
  bool hit(const int x) { return registry.hitTest(x, 5, TouchRegistry::Item, id); }
  void add(const int x, const int itemId) { registry.add(Rect(x, 0, 10, 10), itemId, TouchRegistry::Item); }
};
}  // namespace

TEST_F(TouchTargets, AnswerAsSoonAsTheFrameLeavesForThePanel) {
  registry.beginFrame();
  add(0, 7);
  EXPECT_FALSE(hit(5)) << "nobody sees it yet";
  registry.publish();
  EXPECT_TRUE(hit(5)) << "the panel is still drawing";
  EXPECT_EQ(id, 7);
}

TEST_F(TouchTargets, TheOldFrameAnswersWhileTheNextOneIsComposed) {
  registry.beginFrame();
  add(0, 1);
  registry.endFrame();
  registry.beginFrame();
  add(20, 2);
  EXPECT_TRUE(hit(5));
  EXPECT_FALSE(hit(25));
  registry.publish();
  EXPECT_FALSE(hit(5));
  EXPECT_TRUE(hit(25));
}

TEST_F(TouchTargets, AFrameShownInTwoStepsKeepsBoth) {
  registry.beginFrame();
  add(0, 1);
  registry.publish();
  add(20, 2);
  registry.publish();
  registry.endFrame();
  EXPECT_TRUE(hit(5));
  EXPECT_TRUE(hit(25));
}

TEST_F(TouchTargets, AScreenThatGoesAwayTakesItsTargets) {
  registry.beginFrame();
  add(0, 1);
  registry.clear();  // the main task opens another screen while this one is drawn
  EXPECT_FALSE(registry.isPublished());
  registry.publish();
  registry.endFrame();
  EXPECT_FALSE(hit(5));
  EXPECT_FALSE(registry.isPublished()) << "the new screen has not been shown";
  registry.beginFrame();
  add(20, 2);
  registry.publish();
  EXPECT_TRUE(registry.isPublished());
  EXPECT_TRUE(hit(25));
}

TEST_F(TouchTargets, AMessageBetweenTwoFramesChangesNothing) {
  registry.beginFrame();
  add(0, 1);
  registry.endFrame();
  registry.publish();
  EXPECT_TRUE(hit(5));
}

TEST_F(TouchTargets, TheLastOneAddedWinsAndTooManyAreRefused) {
  registry.beginFrame();
  for (int i = 0; i < 70; ++i) add(0, i);
  registry.endFrame();
  EXPECT_TRUE(hit(5));
  EXPECT_EQ(id, 63);
}
