// The positions BookOrbit sync keeps for highlights and bookmarks, on a card that fails on
// purpose. Losing one of these records re-dates its highlight or bookmark, and the server then
// holds it twice; so a save that cannot complete must leave the previous file readable, and a
// file that cannot be read must never be replaced by a smaller one.
#include <HalStorage.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "BookOrbitAnnotationStore.h"
#include "BookOrbitBookmarkStore.h"

namespace {
const std::string BOOK = "/.orbitink/books/abc";
const std::string HIGHLIGHTS = BOOK + "/bookorbit_annotations.bin";
const std::string BOOKMARKS = BOOK + "/bookorbit_bookmarks.bin";

BookOrbitAnnotationRecord highlight(const uint32_t n) {
  BookOrbitAnnotationRecord record;
  record.timestamp = n;
  record.identityEpoch = 1700000000 + n;
  record.spineIndex = static_cast<uint16_t>(n);
  record.paragraphIndex = 3;
  record.pos0 = "/body/DocFragment[" + std::to_string(n) + "]/body/p[3]/text().0";
  record.pos1 = "/body/DocFragment[" + std::to_string(n) + "]/body/p[3]/text().40";
  return record;
}
BookOrbitBookmarkRecord bookmark(const uint32_t n) {
  BookOrbitBookmarkRecord record;
  record.timestamp = n;
  record.identityEpoch = 1700000000 + n;
  record.spineIndex = static_cast<uint16_t>(n);
  record.pos = "/body/DocFragment[" + std::to_string(n) + "]/body/p[1]/text().0";
  return record;
}

// What a reboot would read back: the timestamps, or {0} when the store does not read.
std::vector<uint32_t> highlightsOnCard() {
  std::vector<BookOrbitAnnotationRecord> records;
  if (!BookOrbitAnnotationStore::readAll(BOOK, records)) return {0};
  std::vector<uint32_t> out;
  for (const auto& record : records) out.push_back(record.timestamp);
  return out;
}
std::vector<uint32_t> bookmarksOnCard() {
  std::vector<BookOrbitBookmarkRecord> records;
  if (!BookOrbitBookmarkStore::readAll(BOOK, records)) return {0};
  std::vector<uint32_t> out;
  for (const auto& record : records) out.push_back(record.timestamp);
  return out;
}

void clearFaults() {
  auto& card = Storage.faults();
  card.cardFreeBytes = -1;
  card.powerCutAfter = -1;
  card.failOpenRead.clear();
  card.failOpenWrite.clear();
  card.failSync.clear();
  card.failClose.clear();
  card.failRename.clear();
  card.failRemove.clear();
  card.readErrorAt.clear();
}

// The six ways a save can fail, applied to a store at `path`.
void saveFault(const int fault, const std::string& path) {
  auto& card = Storage.faults();
  if (fault == 0) card.cardFreeBytes = 0;   // full card
  if (fault == 1) card.cardFreeBytes = 20;  // only the first bytes of the new file fit
  if (fault == 2) card.failOpenWrite = {path, path + ".tmp"};
  if (fault == 3) card.failSync = {path, path + ".tmp"};
  if (fault == 4) card.failClose = {path, path + ".tmp"};
  if (fault == 5) card.failRename = {path, path + ".tmp"};
}

class SyncStoreFaults : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    Storage.faults().folders.insert(BOOK);
  }
};
}  // namespace

// ---- Highlights ----

TEST_F(SyncStoreFaults, HighlightSaveFailureKeepsThePreviousRecords) {
  for (int fault = 0; fault < 6; ++fault) {
    SCOPED_TRACE(fault);
    SetUp();
    ASSERT_TRUE(BookOrbitAnnotationStore::putAll(BOOK, {highlight(1), highlight(2)}));
    saveFault(fault, HIGHLIGHTS);
    EXPECT_FALSE(BookOrbitAnnotationStore::put(BOOK, highlight(3)));
    clearFaults();
    EXPECT_EQ(highlightsOnCard(), (std::vector<uint32_t>{1, 2}));
  }
}

TEST_F(SyncStoreFaults, HighlightWatermarkFailureKeepsTheRecords) {
  for (int fault = 0; fault < 6; ++fault) {
    SCOPED_TRACE(fault);
    SetUp();
    ASSERT_TRUE(BookOrbitAnnotationStore::putAll(BOOK, {highlight(1), highlight(2)}));
    saveFault(fault, HIGHLIGHTS);
    EXPECT_FALSE(BookOrbitAnnotationStore::advanceWatermark(BOOK, 1800000000));
    clearFaults();
    EXPECT_EQ(highlightsOnCard(), (std::vector<uint32_t>{1, 2}));
    EXPECT_EQ(BookOrbitAnnotationStore::readWatermark(BOOK), 0u);
  }
}

TEST_F(SyncStoreFaults, HighlightPowerCutAtAnyStepKeepsTheOldOrTheNewRecords) {
  for (long cut = 0; cut < 60; ++cut) {
    SCOPED_TRACE(cut);
    SetUp();
    ASSERT_TRUE(BookOrbitAnnotationStore::putAll(BOOK, {highlight(1), highlight(2)}));
    Storage.faults().powerCutAfter = cut;
    BookOrbitAnnotationStore::put(BOOK, highlight(3));
    clearFaults();
    const auto onCard = highlightsOnCard();
    EXPECT_TRUE(onCard == (std::vector<uint32_t>{1, 2}) || onCard == (std::vector<uint32_t>{1, 2, 3}));
    if (cut == 59) EXPECT_EQ(onCard, (std::vector<uint32_t>{1, 2, 3}));
  }
}

TEST_F(SyncStoreFaults, UnopenableHighlightStoreIsNotReplaced) {
  ASSERT_TRUE(BookOrbitAnnotationStore::putAll(BOOK, {highlight(1), highlight(2)}));
  const auto saved = *Storage.bytes(HIGHLIGHTS);
  Storage.faults().failOpenRead = {HIGHLIGHTS};
  EXPECT_FALSE(BookOrbitAnnotationStore::put(BOOK, highlight(3)));
  EXPECT_FALSE(BookOrbitAnnotationStore::markExchanged(BOOK));
  EXPECT_FALSE(BookOrbitAnnotationStore::rewindWatermark(BOOK));
  EXPECT_EQ(*Storage.bytes(HIGHLIGHTS), saved);
  clearFaults();
  EXPECT_EQ(highlightsOnCard(), (std::vector<uint32_t>{1, 2}));
}

TEST_F(SyncStoreFaults, ReadErrorInsideTheHighlightStoreIsNotTakenForItsEnd) {
  ASSERT_TRUE(BookOrbitAnnotationStore::putAll(BOOK, {highlight(1), highlight(2), highlight(3)}));
  const auto saved = *Storage.bytes(HIGHLIGHTS);
  Storage.faults().readErrorAt[HIGHLIGHTS] = saved.size() - 30;  // inside the third record
  // A partial set must not read as the store: a sync would describe two highlights out of three.
  std::vector<BookOrbitAnnotationRecord> records;
  EXPECT_FALSE(BookOrbitAnnotationStore::readAll(BOOK, records));
  EXPECT_TRUE(records.empty());
  EXPECT_FALSE(BookOrbitAnnotationStore::put(BOOK, highlight(4)));
  EXPECT_FALSE(BookOrbitAnnotationStore::advanceWatermark(BOOK, 1800000000));
  EXPECT_EQ(*Storage.bytes(HIGHLIGHTS), saved);
  clearFaults();
  EXPECT_EQ(highlightsOnCard(), (std::vector<uint32_t>{1, 2, 3}));
}

TEST_F(SyncStoreFaults, TruncatedHighlightStoreKeepsItsWholeRecords) {
  ASSERT_TRUE(BookOrbitAnnotationStore::putAll(BOOK, {highlight(1), highlight(2), highlight(3)}));
  auto bytes = *Storage.bytes(HIGHLIGHTS);
  bytes.resize(bytes.size() - 30);  // the card really ends inside the third record
  Storage.put(HIGHLIGHTS, bytes);
  EXPECT_EQ(highlightsOnCard(), (std::vector<uint32_t>{1, 2}));
  EXPECT_TRUE(BookOrbitAnnotationStore::put(BOOK, highlight(4)));
  EXPECT_EQ(highlightsOnCard(), (std::vector<uint32_t>{1, 2, 4}));
}

TEST_F(SyncStoreFaults, HighlightRebootWithLeftoversKeepsTheStore) {
  ASSERT_TRUE(BookOrbitAnnotationStore::putAll(BOOK, {highlight(1), highlight(2)}));
  // Only the backup survived a save cut between its two renames.
  Storage.faults().files[HIGHLIGHTS + ".bak"] = Storage.faults().files[HIGHLIGHTS];
  Storage.faults().files.erase(HIGHLIGHTS);
  EXPECT_EQ(highlightsOnCard(), (std::vector<uint32_t>{1, 2}));
  // A temporary file left by a save cut while writing is never read and does not block the next.
  Storage.put(HIGHLIGHTS + ".tmp", {'B', 'O', 'A', '1', 0, 0});
  EXPECT_EQ(highlightsOnCard(), (std::vector<uint32_t>{1, 2}));
  EXPECT_TRUE(BookOrbitAnnotationStore::put(BOOK, highlight(3)));
  EXPECT_EQ(highlightsOnCard(), (std::vector<uint32_t>{1, 2, 3}));
}

TEST_F(SyncStoreFaults, HighlightSavesNeverWriteTheStoreInPlace) {
  ASSERT_TRUE(BookOrbitAnnotationStore::putAll(BOOK, {highlight(1)}));
  ASSERT_TRUE(BookOrbitAnnotationStore::put(BOOK, highlight(2)));
  ASSERT_TRUE(BookOrbitAnnotationStore::advanceWatermark(BOOK, 1800000000));
  for (const auto& path : Storage.faults().writeOpens) EXPECT_NE(path, HIGHLIGHTS);
}

// ---- Bookmark positions ----

TEST_F(SyncStoreFaults, BookmarkSaveFailureKeepsThePreviousRecords) {
  for (int fault = 0; fault < 6; ++fault) {
    SCOPED_TRACE(fault);
    SetUp();
    ASSERT_TRUE(BookOrbitBookmarkStore::put(BOOK, bookmark(1)));
    ASSERT_TRUE(BookOrbitBookmarkStore::put(BOOK, bookmark(2)));
    saveFault(fault, BOOKMARKS);
    EXPECT_FALSE(BookOrbitBookmarkStore::put(BOOK, bookmark(3)));
    clearFaults();
    EXPECT_EQ(bookmarksOnCard(), (std::vector<uint32_t>{1, 2}));
  }
}

TEST_F(SyncStoreFaults, BookmarkPowerCutAtAnyStepKeepsTheOldOrTheNewRecords) {
  for (long cut = 0; cut < 60; ++cut) {
    SCOPED_TRACE(cut);
    SetUp();
    ASSERT_TRUE(BookOrbitBookmarkStore::put(BOOK, bookmark(1)));
    Storage.faults().powerCutAfter = cut;
    BookOrbitBookmarkStore::put(BOOK, bookmark(2));
    clearFaults();
    const auto onCard = bookmarksOnCard();
    EXPECT_TRUE(onCard == (std::vector<uint32_t>{1}) || onCard == (std::vector<uint32_t>{1, 2}));
    if (cut == 59) EXPECT_EQ(onCard, (std::vector<uint32_t>{1, 2}));
  }
}

TEST_F(SyncStoreFaults, UnreadableBookmarkStoreIsNotReplaced) {
  ASSERT_TRUE(BookOrbitBookmarkStore::put(BOOK, bookmark(1)));
  ASSERT_TRUE(BookOrbitBookmarkStore::put(BOOK, bookmark(2)));
  const auto saved = *Storage.bytes(BOOKMARKS);
  for (int fault = 0; fault < 2; ++fault) {
    SCOPED_TRACE(fault);
    if (fault == 0) Storage.faults().failOpenRead = {BOOKMARKS};
    if (fault == 1) Storage.faults().readErrorAt[BOOKMARKS] = saved.size() - 10;
    std::vector<BookOrbitBookmarkRecord> records;
    EXPECT_FALSE(BookOrbitBookmarkStore::readAll(BOOK, records));
    EXPECT_FALSE(BookOrbitBookmarkStore::put(BOOK, bookmark(3)));
    EXPECT_FALSE(BookOrbitBookmarkStore::advanceWatermark(BOOK, 1800000000));
    EXPECT_FALSE(BookOrbitBookmarkStore::retain(BOOK, {1}));
    EXPECT_EQ(*Storage.bytes(BOOKMARKS), saved);
    clearFaults();
  }
  EXPECT_EQ(bookmarksOnCard(), (std::vector<uint32_t>{1, 2}));
}

TEST_F(SyncStoreFaults, BookmarkRebootWithOnlyTheBackupRestoresIt) {
  ASSERT_TRUE(BookOrbitBookmarkStore::put(BOOK, bookmark(1)));
  Storage.faults().files[BOOKMARKS + ".bak"] = Storage.faults().files[BOOKMARKS];
  Storage.faults().files.erase(BOOKMARKS);
  EXPECT_EQ(bookmarksOnCard(), (std::vector<uint32_t>{1}));
}
