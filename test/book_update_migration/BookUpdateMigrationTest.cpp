// A book replaced by another copy: its notes, named by content, must follow or stay reachable.
#include <HalStorage.h>
#include <KOReaderDocumentId.h>
#include <gtest/gtest.h>

#include "BookmarkStore.h"
#include "ClippingStore.h"
#include "util/BookContentId.h"
#include "util/BookUpdateMigration.h"

std::string BookContentId::contentHash(const std::string& path) { return KOReaderDocumentId::calculate(path); }
void BookContentId::forget(const std::string&) {}
std::string BookContentId::stateDirNameForHash(const std::string& hash) { return "/.orbitink/book_" + hash; }
std::string BookContentId::bookStateDirName(const std::string& path) { return stateDirNameForHash(contentHash(path)); }
bool clearBookCache(const std::string&) { return true; }

namespace {
constexpr char BOOK[] = "/book.epub";
constexpr char OLD[] = "/book.epub.old";

bool notesUnder(const char* hash) {
  return Storage.exists(BookmarkStore::storePathForHash(hash).c_str()) &&
         Storage.exists(ClippingStore::storePathForHash(hash).c_str()) &&
         Storage.exists((BookContentId::stateDirNameForHash(hash) + "/progress.bin").c_str());
}
}  // namespace

class BookUpdateMigrationTest : public testing::Test {
 protected:
  void SetUp() override {
    fake::reset();
    KOReaderDocumentId::failures = 0;
    fake::add(BOOK, "new");
    fake::add(OLD, "old");
    fake::add(BookmarkStore::storePathForHash("old"));
    fake::add(ClippingStore::storePathForHash("old"));
    fake::add(BookContentId::stateDirNameForHash("old") + "/progress.bin");
  }
};

TEST_F(BookUpdateMigrationTest, TheNotesFollowTheNewCopy) {
  BookUpdateMigration::begin(BOOK, true);
  EXPECT_TRUE(notesUnder("new"));
  EXPECT_FALSE(BookUpdateMigration::pending(BOOK));
}

TEST_F(BookUpdateMigrationTest, AnOldCopyTheCardCannotReadStaysForTheNextOpen) {
  KOReaderDocumentId::failures = 100;
  BookUpdateMigration::begin(BOOK, true);
  ASSERT_TRUE(BookUpdateMigration::pending(BOOK));

  KOReaderDocumentId::failures = 0;
  BookUpdateMigration::begin(BOOK, false);
  EXPECT_TRUE(notesUnder("new"));
  EXPECT_FALSE(BookUpdateMigration::pending(BOOK));
}

TEST_F(BookUpdateMigrationTest, OneFailedReadIsTriedAgain) {
  KOReaderDocumentId::failures = 1;
  BookUpdateMigration::begin(BOOK, true);
  EXPECT_TRUE(notesUnder("new"));
}

TEST_F(BookUpdateMigrationTest, AFailedMoveIsDoneAtTheNextOpen) {
  for (const std::string& target : {BookmarkStore::storePathForHash("new"), ClippingStore::storePathForHash("new"),
                                    BookContentId::stateDirNameForHash("new")}) {
    SetUp();
    fake::failRenameToPath = target;
    BookUpdateMigration::begin(BOOK, true);
    EXPECT_TRUE(BookUpdateMigration::pending(BOOK)) << target;
    BookUpdateMigration::begin(BOOK, false);
    EXPECT_TRUE(notesUnder("new")) << target;
    EXPECT_TRUE(Storage.exists((BookContentId::stateDirNameForHash("new") + "/replaced_chapters.bin").c_str()));
    EXPECT_FALSE(BookUpdateMigration::pending(BOOK)) << target;
  }
}
