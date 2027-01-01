#include <gtest/gtest.h>

#include "ReaderProgressKeeper.h"

namespace {
using Decision = ReaderProgressKeeper::Decision;

// Turns forward from page 1 of spine 2 until the debouncer asks for a save.
int turnsUntilDue(ReaderProgressKeeper& keeper, const bool deferToIdleAllowed, Decision& decision) {
  int page = 0;
  do {
    ++page;
    decision = keeper.queue(2, page, 30, false, deferToIdleAllowed);
  } while (decision == Decision::Skip && page < 100);
  return page;
}
}  // namespace

TEST(ReaderProgressKeeper, NothingSavedDiffersFromEveryPosition) {
  ReaderProgressKeeper keeper;
  EXPECT_TRUE(keeper.differsFromSaved(0, 0, 0));
  EXPECT_EQ(keeper.savedSpineIndex(), -1);
  EXPECT_EQ(keeper.savedPage(), -1);
  EXPECT_EQ(keeper.savedPageCount(), -1);
}

TEST(ReaderProgressKeeper, SavedPositionAndTotalAreRemembered) {
  ReaderProgressKeeper keeper;
  keeper.queue(2, 5, 30, false, false);
  keeper.markSaved(2, 5, 30, 30);
  EXPECT_FALSE(keeper.differsFromSaved(2, 5, 30));
  EXPECT_TRUE(keeper.differsFromSaved(2, 6, 30));
  EXPECT_TRUE(keeper.differsFromSaved(3, 5, 30));
  EXPECT_TRUE(keeper.differsFromSaved(2, 5, 31));
  EXPECT_FALSE(keeper.saveDebouncer().hasPending());
}

TEST(ReaderProgressKeeper, PaddedLastChapterTotalClearsTheObservedSave) {
  // The last chapter's estimated total is written one page past the current page; the
  // debouncer observed the chapter's own count and must see that one as saved.
  ReaderProgressKeeper keeper;
  keeper.queue(9, 9, 10, true, false);
  keeper.markSaved(9, 9, 11, 10);
  EXPECT_FALSE(keeper.saveDebouncer().hasPending());
  EXPECT_FALSE(keeper.differsFromSaved(9, 9, 11));
  EXPECT_TRUE(keeper.differsFromSaved(9, 9, 10));
}

TEST(ReaderProgressKeeper, TurnsAreDebouncedThenSavedInRenderWithoutPsram) {
  ReaderProgressKeeper keeper;
  fakeNowMs = 0;
  EXPECT_EQ(keeper.queue(2, 0, 30, false, false), Decision::Skip);
  Decision decision = Decision::Skip;
  EXPECT_EQ(turnsUntilDue(keeper, false, decision), 9);
  EXPECT_EQ(decision, Decision::SaveNow);
  EXPECT_FALSE(keeper.idleSavePending());
}

TEST(ReaderProgressKeeper, ForcedSaveIsNeverDebouncedNorDeferred) {
  ReaderProgressKeeper keeper;
  keeper.queue(2, 0, 30, false, true);
  keeper.markSaved(2, 0, 30, 30);
  EXPECT_EQ(keeper.queue(2, 0, 34, true, true), Decision::SaveNow);
  EXPECT_FALSE(keeper.idleSavePending());
}

TEST(ReaderProgressKeeper, PsramDefersThreeRendersThenSavesInRender) {
  ReaderProgressKeeper keeper;
  fakeNowMs = 0;
  keeper.queue(2, 0, 30, false, true);
  Decision decision = Decision::Skip;
  const int page = turnsUntilDue(keeper, true, decision);
  EXPECT_EQ(decision, Decision::DeferToIdle);
  EXPECT_TRUE(keeper.idleSavePending());
  EXPECT_EQ(keeper.queue(2, page + 1, 30, false, true), Decision::DeferToIdle);
  EXPECT_EQ(keeper.queue(2, page + 2, 30, false, true), Decision::DeferToIdle);
  EXPECT_EQ(keeper.deferredRenderCount(), ReaderProgressKeeper::MAX_DEFERRED_SAVE_RENDERS);
  EXPECT_EQ(keeper.queue(2, page + 3, 30, false, true), Decision::SaveNow);
  keeper.markSaved(2, page + 3, 30, 30);
  EXPECT_FALSE(keeper.idleSavePending());
  EXPECT_EQ(keeper.deferredRenderCount(), 0);
}

TEST(ReaderProgressKeeper, IdleSaveWaitsForTheQuietWindow) {
  ReaderProgressKeeper keeper;
  keeper.queue(2, 0, 30, false, true);
  Decision decision = Decision::Skip;
  turnsUntilDue(keeper, true, decision);
  ASSERT_TRUE(keeper.idleSavePending());
  EXPECT_FALSE(keeper.takeIdleSave(10000, 10000 + ReaderProgressKeeper::IDLE_SAVE_QUIET_MS - 1));
  EXPECT_TRUE(keeper.idleSavePending());
  EXPECT_TRUE(keeper.takeIdleSave(10000, 10000 + ReaderProgressKeeper::IDLE_SAVE_QUIET_MS));
  EXPECT_FALSE(keeper.idleSavePending());
  EXPECT_EQ(keeper.deferredRenderCount(), 0);
  // The debouncer keeps the position pending until it is written.
  EXPECT_TRUE(keeper.saveDebouncer().hasPending());
}

TEST(ReaderProgressKeeper, IdleSaveBeforeAnyRenderIsNotDelayed) {
  ReaderProgressKeeper keeper;
  EXPECT_TRUE(keeper.takeIdleSave(0, 5));
}

TEST(ReaderProgressKeeper, StaleSaveKeepsThePendingPosition) {
  ReaderProgressKeeper keeper;
  fakeNowMs = 0;
  keeper.queue(2, 0, 30, false, true);
  Decision decision = Decision::Skip;
  const int page = turnsUntilDue(keeper, true, decision);
  keeper.queue(2, page + 1, 30, false, true);
  // A write of the older position (the idle loop raced a turn) leaves the newer one pending.
  keeper.markSaved(2, page, 30, 30);
  EXPECT_EQ(keeper.savedPage(), page);
  EXPECT_TRUE(keeper.saveDebouncer().hasPending());
  EXPECT_TRUE(keeper.idleSavePending());
}

TEST(ReaderProgressKeeper, FiveMinutesWithoutSaveMakeTheNextTurnDue) {
  ReaderProgressKeeper keeper;
  fakeNowMs = 1000;
  keeper.queue(2, 0, 30, false, false);
  keeper.markSaved(2, 0, 30, 30);
  EXPECT_EQ(keeper.queue(2, 1, 30, false, false), Decision::Skip);
  fakeNowMs += 5UL * 60UL * 1000UL;
  EXPECT_EQ(keeper.queue(2, 2, 30, false, false), Decision::SaveNow);
}

// The start of a book opened there for want of its saved position used to replace it on exit.
TEST(ReaderProgressKeeper, AnUnreadPositionIsKeptUntilAPageIsTurned) {
  ReaderProgressKeeper keeper;
  EXPECT_FALSE(keeper.keepsUnreadPosition(0, 0));
  keeper.protectUnreadPosition();
  keeper.queue(1, 0, 20, false, false);
  EXPECT_TRUE(keeper.keepsUnreadPosition(1, 0));
  keeper.queue(1, 1, 20, false, false);
  EXPECT_FALSE(keeper.keepsUnreadPosition(1, 1));
  EXPECT_FALSE(keeper.keepsUnreadPosition(1, 0));
}
