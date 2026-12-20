// Bookmarks on a card that fails on purpose. A save that cannot complete must leave the last
// saved bookmarks readable, and a store that cannot be read must never be overwritten.
#include <HalStorage.h>
#include <gtest/gtest.h>
#include <uzlib.h>

#include <string>
#include <vector>

#include "BookmarkStore.h"

namespace {
const std::string BOOK = "/books/book.epub";

std::string storePath() {
  return "/.orbitink/bookmarks/epub_" + std::to_string(uzlib_crc32(BOOK.data(), BOOK.size(), 0)) + ".bin";
}

class BookmarkFaults : public ::testing::Test {
 protected:
  const std::string store = storePath();
  void SetUp() override {
    Storage.reset();
    BOOKMARKS.unload();
  }
  void TearDown() override { BOOKMARKS.unload(); }
  bool load() { return BOOKMARKS.loadForBook(BOOK, "Title", "Author", "epub"); }
  BookmarkStore::AddResult add(const uint16_t spine) {
    return BOOKMARKS.addBookmark(spine, 0.5f, 10, "Chapter", UINT16_MAX, nullptr, 1000 + spine);
  }
  // What a reboot would show: the store read again from the card.
  std::vector<uint16_t> afterReboot() {
    BOOKMARKS.unload();
    std::vector<uint16_t> spines;
    if (!load()) return {9999};
    for (const auto& bookmark : BOOKMARKS.getBookmarks()) spines.push_back(bookmark.spineIndex);
    return spines;
  }
  // One bookmark (spine 1) saved, nothing faulty yet.
  void oneSaved() {
    ASSERT_TRUE(load());
    ASSERT_EQ(add(1), BookmarkStore::AddResult::Added);
    ASSERT_NE(Storage.bytes(store), nullptr);
  }
};
}  // namespace

TEST_F(BookmarkFaults, EverySaveFailureKeepsThePreviousBookmarksAndRetries) {
  for (int fault = 0; fault < 6; ++fault) {
    SCOPED_TRACE(fault);
    Storage.reset();
    oneSaved();
    auto& card = Storage.faults();
    if (fault == 0) card.cardFreeBytes = 0;   // full card
    if (fault == 1) card.cardFreeBytes = 40;  // the new file gets only its first bytes
    if (fault == 2) card.failOpenWrite = {store + ".tmp"};
    if (fault == 3) card.failSync = {store + ".tmp"};
    if (fault == 4) card.failClose = {store + ".tmp"};
    if (fault == 5) card.failRename = {store + ".tmp"};
    add(2);
    BOOKMARKS.saveToFile();
    EXPECT_EQ(BOOKMARKS.getBookmarks().size(), 2u);  // still in memory, still to save
    card.cardFreeBytes = -1;
    card.failOpenWrite.clear();
    card.failSync.clear();
    card.failClose.clear();
    card.failRename.clear();
    BOOKMARKS.saveToFile();  // the retry once the fault is gone
    EXPECT_EQ(afterReboot(), (std::vector<uint16_t>{1, 2}));
  }
}

TEST_F(BookmarkFaults, AFailedSaveLeavesTheOldSetOnTheCard) {
  for (int fault = 0; fault < 6; ++fault) {
    SCOPED_TRACE(fault);
    Storage.reset();
    oneSaved();
    auto& card = Storage.faults();
    if (fault == 0) card.cardFreeBytes = 0;
    if (fault == 1) card.cardFreeBytes = 40;
    if (fault == 2) card.failOpenWrite = {store + ".tmp"};
    if (fault == 3) card.failSync = {store + ".tmp"};
    if (fault == 4) card.failClose = {store + ".tmp"};
    if (fault == 5) card.failRename = {store + ".tmp"};
    add(2);
    BOOKMARKS.unload();  // closing the book tries once more, still failing
    card.cardFreeBytes = -1;
    card.failOpenWrite.clear();
    card.failSync.clear();
    card.failClose.clear();
    card.failRename.clear();
    EXPECT_EQ(afterReboot(), (std::vector<uint16_t>{1}));
  }
}

TEST_F(BookmarkFaults, PowerCutAtAnyStepKeepsTheOldOrTheNewSet) {
  for (long cut = 0; cut < 20; ++cut) {
    SCOPED_TRACE(cut);
    Storage.reset();
    oneSaved();
    Storage.faults().powerCutAfter = cut;
    add(2);
    Storage.faults().powerCutAfter = -1;
    const auto spines = afterReboot();
    EXPECT_TRUE(spines == (std::vector<uint16_t>{1}) || spines == (std::vector<uint16_t>{1, 2}));
    if (cut == 19) EXPECT_EQ(spines, (std::vector<uint16_t>{1, 2}));  // the whole save fits in 19 steps
  }
}

TEST_F(BookmarkFaults, UnopenableStoreIsNeitherShownEmptyNorOverwritten) {
  oneSaved();
  const auto saved = *Storage.bytes(store);
  BOOKMARKS.unload();
  Storage.faults().failOpenRead = {store};
  EXPECT_FALSE(load());
  EXPECT_EQ(add(2), BookmarkStore::AddResult::Unavailable);
  BOOKMARKS.saveToFile();
  BOOKMARKS.clearAll();
  EXPECT_EQ(*Storage.bytes(store), saved);
  Storage.faults().failOpenRead.clear();
  EXPECT_EQ(afterReboot(), (std::vector<uint16_t>{1}));
}

TEST_F(BookmarkFaults, ReadErrorInsideTheStoreIsNotOverwritten) {
  oneSaved();
  ASSERT_EQ(add(2), BookmarkStore::AddResult::Added);
  const auto saved = *Storage.bytes(store);
  BOOKMARKS.unload();
  Storage.faults().readErrorAt[store] = saved.size() - 10;  // the second record cannot be read
  EXPECT_FALSE(load());
  EXPECT_EQ(add(3), BookmarkStore::AddResult::Unavailable);
  EXPECT_EQ(*Storage.bytes(store), saved);
  Storage.faults().readErrorAt.clear();
  EXPECT_EQ(afterReboot(), (std::vector<uint16_t>{1, 2}));
}

TEST_F(BookmarkFaults, TruncatedStoreIsNotOverwritten) {
  oneSaved();
  ASSERT_EQ(add(2), BookmarkStore::AddResult::Added);
  BOOKMARKS.unload();
  auto truncated = *Storage.bytes(store);
  truncated.resize(truncated.size() - 30);
  Storage.put(store, truncated);
  EXPECT_FALSE(load());
  EXPECT_EQ(add(3), BookmarkStore::AddResult::Unavailable);
  EXPECT_EQ(*Storage.bytes(store), truncated);
}

TEST_F(BookmarkFaults, RebootWithOnlyTheBackupRestoresIt) {
  oneSaved();
  BOOKMARKS.unload();
  Storage.faults().files[store + ".bak"] = Storage.faults().files[store];
  Storage.faults().files.erase(store);
  EXPECT_EQ(afterReboot(), (std::vector<uint16_t>{1}));
  EXPECT_NE(Storage.bytes(store), nullptr);
}

TEST_F(BookmarkFaults, RebootWithLeftoverTemporaryAndBackupKeepsTheStore) {
  oneSaved();
  ASSERT_EQ(add(2), BookmarkStore::AddResult::Added);
  BOOKMARKS.unload();
  Storage.put(store + ".tmp", {1, 2, 3});              // a save cut while writing
  Storage.put(store + ".bak", *Storage.bytes(store));  // and an older backup
  EXPECT_EQ(afterReboot(), (std::vector<uint16_t>{1, 2}));
  ASSERT_EQ(add(3), BookmarkStore::AddResult::Added);
  EXPECT_EQ(afterReboot(), (std::vector<uint16_t>{1, 2, 3}));
}
