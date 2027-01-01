// Reading progress on a card that fails on purpose. A save that cannot complete must leave the
// last saved position readable; a load must never return a position nobody saved.
#include <HalStorage.h>
#include <gtest/gtest.h>

#include <string>

#include "EpubReaderUtils.h"

void ProgressBookPath::remember(const std::string&, const std::string&) {}

namespace {
const std::string SLOT = "/epub/progress.bin";
const std::string OTHER = SLOT + ".bak";

class ProgressFaults : public ::testing::Test {
 protected:
  Epub epub;
  void SetUp() override { Storage.reset(); }
  bool save(const int page) { return EpubReaderUtils::saveProgress(epub, 2, page, 100); }
  int loaded() {
    EpubReaderUtils::Progress progress;
    if (!EpubReaderUtils::loadProgress(epub, progress)) return -1;
    EXPECT_EQ(progress.spineIndex, 2);
    return progress.pageNumber;
  }
  // Both slots written: pages 10 (older) then 11.
  void twoSaves() {
    ASSERT_TRUE(save(10));
    ASSERT_TRUE(save(11));
  }
};
}  // namespace

TEST_F(ProgressFaults, FullCardKeepsTheLastPosition) {
  ASSERT_TRUE(save(10));
  Storage.faults().cardFreeBytes = 0;  // the second slot cannot be created
  EXPECT_FALSE(save(11));
  EXPECT_EQ(loaded(), 10);
}

TEST_F(ProgressFaults, PartialWriteIsNeverRead) {
  ASSERT_TRUE(save(10));
  Storage.faults().cardFreeBytes = 7;  // the new slot gets 7 of its 20 bytes
  EXPECT_FALSE(save(11));
  EXPECT_EQ(loaded(), 10);
  Storage.faults().cardFreeBytes = -1;
  EXPECT_TRUE(save(11));
  EXPECT_EQ(loaded(), 11);
}

TEST_F(ProgressFaults, RefusedOpenKeepsTheLastPositionAndRetries) {
  twoSaves();
  Storage.faults().failOpenWrite = {SLOT, OTHER};
  EXPECT_FALSE(save(12));
  EXPECT_EQ(loaded(), 11);
  Storage.faults().failOpenWrite.clear();
  EXPECT_TRUE(save(12));
  EXPECT_EQ(loaded(), 12);
}

TEST_F(ProgressFaults, FailedSyncOrCloseIsReportedAndRetried) {
  twoSaves();
  Storage.faults().failSync = {SLOT, OTHER};
  EXPECT_FALSE(save(12)) << "a save whose sync failed was reported as done";
  Storage.faults().failSync.clear();
  Storage.faults().failClose = {SLOT, OTHER};
  EXPECT_FALSE(save(13)) << "a save whose close failed was reported as done";
  Storage.faults().failClose.clear();
  const int page = loaded();
  EXPECT_TRUE(page == 11 || page == 12 || page == 13) << page;
}

TEST_F(ProgressFaults, UnreadableNewestSlotFallsBackOneSaveNotToTheStart) {
  twoSaves();
  // Page 11 went to the second slot (progress.bin.bak); it cannot be read for now.
  Storage.faults().readErrorAt[OTHER] = 0;
  Storage.faults().readErrorAt[SLOT] = 0;
  EXPECT_EQ(loaded(), -1) << "nothing readable must not look like a position";
  Storage.faults().readErrorAt.erase(SLOT);
  EXPECT_EQ(loaded(), 10);
  Storage.faults().readErrorAt.clear();
  EXPECT_EQ(loaded(), 11);
}

TEST_F(ProgressFaults, AnUnreadablePositionIsToldFromABookNeverOpened) {
  EpubReaderUtils::Progress progress;
  bool unreadable = false;
  EXPECT_FALSE(EpubReaderUtils::loadProgress(epub, progress, "ERS", &unreadable));
  EXPECT_FALSE(unreadable);
  twoSaves();
  Storage.faults().readErrorAt[OTHER] = 0;
  Storage.faults().readErrorAt[SLOT] = 0;
  EXPECT_FALSE(EpubReaderUtils::loadProgress(epub, progress, "ERS", &unreadable));
  EXPECT_TRUE(unreadable);
}

TEST_F(ProgressFaults, TruncatedSlotIsIgnoredThenRewritten) {
  twoSaves();
  auto bytes = *Storage.bytes(OTHER);
  bytes.resize(7);
  Storage.put(OTHER, bytes);
  EXPECT_EQ(loaded(), 10);
  EXPECT_TRUE(save(12));
  EXPECT_EQ(loaded(), 12);
}

TEST_F(ProgressFaults, OversizedSlotThatCannotBeRemovedKeepsTheOtherOne) {
  ASSERT_TRUE(save(10));
  Storage.put(OTHER, std::vector<uint8_t>(64, 0xAB));  // not a record, and longer than one
  Storage.faults().failRemove.insert(OTHER);
  EXPECT_FALSE(save(11));
  EXPECT_EQ(loaded(), 10);
}

TEST_F(ProgressFaults, PowerCutAtAnyStepNeverLosesBothSlots) {
  for (long cut = 0; cut < 12; ++cut) {
    SetUp();
    twoSaves();
    Storage.faults().powerCutAfter = cut;
    save(12);
    save(13);
    Storage.faults().powerCutAfter = -1;  // the reader starts again
    const int page = loaded();
    EXPECT_TRUE(page >= 11 && page <= 13) << "cut at step " << cut << " left page " << page;
  }
}

TEST_F(ProgressFaults, SavesNeverRenameOrRemove) {
  twoSaves();
  save(12);
  save(13);
  EXPECT_EQ(Storage.faults().renames, 0u);
  EXPECT_EQ(Storage.faults().removes, 0u);
}
