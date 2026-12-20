#include <gtest/gtest.h>

#include "ProgressRecord.h"
#include "ReaderProgressSaveDebouncer.h"

TEST(ReaderProgressSaveDebouncer, MetadataChangeQueuesSamePosition) {
  ReaderProgressSaveDebouncer debouncer;
  constexpr uint32_t position = (3U << 16) | 50U;

  EXPECT_FALSE(debouncer.observe(position, 100));
  debouncer.markPersisted(position, 100);
  EXPECT_FALSE(debouncer.hasPending());

  EXPECT_FALSE(debouncer.observe(position, 120));
  EXPECT_TRUE(debouncer.hasPending());
  EXPECT_EQ(debouncer.lastObservedPosition(), position);
  EXPECT_EQ(debouncer.lastObservedMetadata(), 120U);
}

TEST(ReaderProgressSaveDebouncer, StaleMetadataSaveDoesNotClearPendingState) {
  ReaderProgressSaveDebouncer debouncer;
  constexpr uint32_t position = (3U << 16) | 50U;

  debouncer.observe(position, 100);
  debouncer.markPersisted(position, 100);
  debouncer.observe(position, 120);

  debouncer.markPersisted(position, 100);
  EXPECT_TRUE(debouncer.hasPending());

  debouncer.markPersisted(position, 120);
  EXPECT_FALSE(debouncer.hasPending());
}

TEST(ReaderProgressSaveDebouncer, MetadataChangeDoesNotCountAsPageTurn) {
  ReaderProgressSaveDebouncer debouncer;
  constexpr uint32_t initialPosition = (3U << 16) | 50U;

  debouncer.observe(initialPosition, 100);
  debouncer.markPersisted(initialPosition, 100);
  EXPECT_FALSE(debouncer.observe(initialPosition, 120));

  for (uint32_t page = 51; page < 60; ++page) {
    EXPECT_FALSE(debouncer.observe((3U << 16) | page, 120));
  }
  EXPECT_TRUE(debouncer.observe((3U << 16) | 60U, 120));
}

TEST(ReaderProgressSaveDebouncer, PositionOnlyCallersKeepExistingBehavior) {
  ReaderProgressSaveDebouncer debouncer;

  EXPECT_FALSE(debouncer.observe(7));
  debouncer.markPersisted(7);
  EXPECT_FALSE(debouncer.hasPending());
  EXPECT_FALSE(debouncer.observe(8));
  EXPECT_TRUE(debouncer.hasPending());
  EXPECT_EQ(debouncer.lastObservedMetadata(), 0U);
}

// The reader's save path in the last chapters (EpubReaderActivity::saveProgress): while the
// chapter is still laid out, its estimated total can end on the current page, and the file
// receives a padded total (progress_record::pageCountToSave). The debouncer observed the raw
// total, so the save must be marked with that one; marking it with the padded total left it
// pending, and every later page turn rewrote progress.bin (architecture thread, O-PROG-1).
namespace {
struct LastChapterRun {
  int writes = 0;
  int lastSavedPage = -1;
  int lastSavedTotal = 0;
};

LastChapterRun readLastChapter(const bool markWithSavedTotal) {
  ReaderProgressSaveDebouncer debouncer;
  LastChapterRun run;
  constexpr uint32_t spine = 9;
  for (int page = 20; page < 40; ++page) {
    const int estimatedTotal = page + 1;  // the estimate ends on the current page
    const uint32_t position = (spine << 16) | static_cast<uint32_t>(page);
    if (!debouncer.observe(position, static_cast<uint32_t>(estimatedTotal))) continue;
    const int savedTotal = progress_record::pageCountToSave(page, estimatedTotal, /*nearBookEnd=*/true,
                                                            /*totalExact=*/false);
    ++run.writes;
    run.lastSavedPage = page;
    run.lastSavedTotal = savedTotal;
    debouncer.markPersisted(position, static_cast<uint32_t>(markWithSavedTotal ? savedTotal : estimatedTotal));
  }
  return run;
}
}  // namespace

TEST(ReaderProgressSaveDebouncer, LastChapterEstimateIsNotRewrittenOnEveryPage) {
  const LastChapterRun fixed = readLastChapter(/*markWithSavedTotal=*/false);
  EXPECT_EQ(fixed.writes, 2);  // pages 29 and 39: one write per 10 page turns, as elsewhere
  EXPECT_EQ(fixed.lastSavedPage, 39);
  EXPECT_EQ(fixed.lastSavedTotal, 41);  // the file still gets the padded total

  const LastChapterRun before = readLastChapter(/*markWithSavedTotal=*/true);
  EXPECT_EQ(before.writes, 11);  // the defect: pages 29 to 39, every turn
}
