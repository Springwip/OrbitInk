#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "HalStorage.h"
#include "util/FileBatchOps.h"

namespace {

// Stands in for BookMoveUtils::renameFilePreservingBookState: records every file it
// is asked to move, carries an EPUB's ".key" like bookkey::moveFile, and can be made
// to stop after a number of moves (a power cut in the middle of a batch).
struct Mover {
  std::vector<std::pair<std::string, std::string>> calls;
  int failFrom = -1;  // index of the first move that fails, -1 = never

  static bool move(const std::string& from, const std::string& to, void* ctx) {
    auto* self = static_cast<Mover*>(ctx);
    if (self->failFrom >= 0 && static_cast<int>(self->calls.size()) >= self->failFrom) return false;
    self->calls.emplace_back(from, to);
    if (!Storage.rename(from.c_str(), to.c_str())) return false;
    const std::string key = from + ".key";
    if (Storage.exists(key.c_str())) Storage.rename(key.c_str(), (to + ".key").c_str());
    return true;
  }
};

struct Deleter {
  std::vector<std::string> calls;
  bool refuse = false;

  static bool remove(const std::string& path, const bool directory, void* ctx) {
    auto* self = static_cast<Deleter*>(ctx);
    self->calls.push_back(path);
    if (self->refuse) return true;  // claims success, but the item is still there
    return directory ? Storage.removeDir(path.c_str()) : Storage.remove(path.c_str());
  }
};

class FileBatchOpsTest : public ::testing::Test {
 protected:
  void SetUp() override {
    fake::reset();
    Storage.mkdir("/");
    Storage.mkdir("/out");
  }
  void TearDown() override { fake::reset(); }
};

bool calledFor(const Mover& mover, const std::string& from) {
  for (const auto& call : mover.calls) {
    if (call.first == from) return true;
  }
  return false;
}

}  // namespace

TEST_F(FileBatchOpsTest, SelectedBooksEachMoveWithTheirOwnState) {
  fake::add("/in/a.epub");
  fake::add("/in/b.txt");
  Mover mover;

  const auto outcome = filebatch::moveItems({"/in/a.epub", "/in/b.txt"}, "/out", Mover::move, &mover);

  EXPECT_EQ(outcome.done, 2);
  EXPECT_TRUE(outcome.allDone(2));
  ASSERT_EQ(mover.calls.size(), 2u);
  EXPECT_EQ(mover.calls[0].second, "/out/a.epub");
  EXPECT_EQ(mover.calls[1].second, "/out/b.txt");
  EXPECT_FALSE(Storage.exists("/in/a.epub"));
  EXPECT_TRUE(Storage.exists("/out/b.txt"));
}

TEST_F(FileBatchOpsTest, AFolderMovesBookByBookThenDisappears) {
  fake::add("/in/Series/v1.epub");
  fake::add("/in/Series/v1.epub.key", "wrapped");
  fake::add("/in/Series/extra/v2.epub");
  Mover mover;

  const auto outcome = filebatch::moveItems({"/in/Series"}, "/out", Mover::move, &mover);

  EXPECT_EQ(outcome.done, 1);
  // Each book went through the state-preserving move; nothing renamed the folder whole.
  EXPECT_TRUE(calledFor(mover, "/in/Series/v1.epub"));
  EXPECT_TRUE(calledFor(mover, "/in/Series/extra/v2.epub"));
  // The key travelled with its book, not as a file of its own.
  EXPECT_FALSE(calledFor(mover, "/in/Series/v1.epub.key"));
  EXPECT_EQ(mover.calls.size(), 2u);
  EXPECT_TRUE(Storage.exists("/out/Series/v1.epub.key"));
  EXPECT_TRUE(Storage.exists("/out/Series/extra/v2.epub"));
  EXPECT_FALSE(Storage.exists("/in/Series"));
  EXPECT_TRUE(Storage.exists("/in"));
}

TEST_F(FileBatchOpsTest, AnInterruptedFolderMoveFinishesWhenRunAgain) {
  fake::add("/in/Series/v1.epub");
  fake::add("/in/Series/v2.epub");
  fake::add("/in/Series/v3.epub");
  Mover cut;
  cut.failFrom = 1;  // only the first book makes it before the cut

  const auto first = filebatch::moveItems({"/in/Series"}, "/out", Mover::move, &cut);
  EXPECT_EQ(first.partial, 1);
  EXPECT_EQ(first.done, 0);
  // Nothing is lost: every book is in exactly one of the two folders.
  int found = 0;
  for (const char* name : {"v1.epub", "v2.epub", "v3.epub"}) {
    const bool atOld = Storage.exists((std::string("/in/Series/") + name).c_str());
    const bool atNew = Storage.exists((std::string("/out/Series/") + name).c_str());
    EXPECT_NE(atOld, atNew) << name;
    found += atOld || atNew;
  }
  EXPECT_EQ(found, 3);

  Mover again;
  const auto second = filebatch::moveItems({"/in/Series"}, "/out", Mover::move, &again);
  EXPECT_EQ(second.done, 1);
  EXPECT_EQ(again.calls.size(), 2u);  // the book already there is not moved twice
  EXPECT_FALSE(Storage.exists("/in/Series"));
  EXPECT_TRUE(Storage.exists("/out/Series/v3.epub"));
}

TEST_F(FileBatchOpsTest, ATakenNameIsLeftAlone) {
  fake::add("/in/a.epub", "mine");
  fake::add("/out/a.epub", "theirs");
  Mover mover;

  const auto outcome = filebatch::moveItems({"/in/a.epub"}, "/out", Mover::move, &mover);

  EXPECT_EQ(outcome.skipped, 1);
  EXPECT_TRUE(mover.calls.empty());
  EXPECT_TRUE(Storage.exists("/in/a.epub"));
}

TEST_F(FileBatchOpsTest, AFolderNeverMovesIntoItself) {
  fake::add("/in/Series/sub/v1.epub");
  Mover mover;

  EXPECT_EQ(filebatch::checkDestination({"/in/Series"}, "/in", "/in/Series/sub"),
            filebatch::Destination::InsideSelection);
  EXPECT_EQ(filebatch::checkDestination({"/in/Series"}, "/in", "/in/Series"), filebatch::Destination::InsideSelection);
  EXPECT_EQ(filebatch::checkDestination({"/in/Series"}, "/in", "/in"), filebatch::Destination::SameFolder);
  EXPECT_EQ(filebatch::checkDestination({"/in/Series"}, "/in", "/in/Seriesx"), filebatch::Destination::Ok);

  const auto outcome = filebatch::moveItems({"/in/Series"}, "/in/Series/sub", Mover::move, &mover);
  EXPECT_EQ(outcome.skipped, 1);
  EXPECT_TRUE(mover.calls.empty());
  EXPECT_TRUE(Storage.exists("/in/Series/sub/v1.epub"));
}

TEST_F(FileBatchOpsTest, HiddenAndSystemEntriesAreNeverTouched) {
  EXPECT_TRUE(filebatch::isUntouchable("/.crosspoint"));
  EXPECT_TRUE(filebatch::isUntouchable("/.crosspoint/library.bin"));
  EXPECT_TRUE(filebatch::isUntouchable("/books/.hidden/a.epub"));
  EXPECT_TRUE(filebatch::isUntouchable("/System Volume Information"));
  EXPECT_TRUE(filebatch::isUntouchable("/xtcache"));
  EXPECT_TRUE(filebatch::isUntouchable("/"));
  EXPECT_FALSE(filebatch::isUntouchable("/books/XTCacheArchive"));
  EXPECT_FALSE(filebatch::isUntouchable("/books/a.epub"));

  fake::add("/.secret/a.epub");
  fake::add("/in/b.epub");
  Storage.mkdir("/.secret/target");
  Mover mover;
  Deleter deleter;
  EXPECT_EQ(filebatch::moveItems({"/.secret/a.epub"}, "/out", Mover::move, &mover).skipped, 1);
  EXPECT_EQ(filebatch::moveItems({"/in/b.epub"}, "/.secret/target", Mover::move, &mover).skipped, 1);
  EXPECT_EQ(filebatch::checkDestination({"/in/b.epub"}, "/in", "/.secret/target"), filebatch::Destination::Untouchable);
  EXPECT_EQ(filebatch::deleteItems({"/.secret/a.epub", "/.secret"}, Deleter::remove, &deleter).skipped, 2);
  EXPECT_TRUE(mover.calls.empty());
  EXPECT_TRUE(deleter.calls.empty());
  EXPECT_TRUE(Storage.exists("/.secret/a.epub"));
}

TEST_F(FileBatchOpsTest, NoBookIsMovedOutOfTheLibrarysReach) {
  Storage.mkdir("/out/1/2/3/4");
  fake::add("/in/Series/sub/v1.epub");
  fake::add("/in/a.epub");
  Mover mover;

  // /out/1/2/3/4/Series/sub is six folders deep: the Library would never list v1.epub.
  EXPECT_EQ(filebatch::moveItems({"/in/Series"}, "/out/1/2/3/4", Mover::move, &mover).skipped, 1);
  EXPECT_TRUE(mover.calls.empty());
  EXPECT_FALSE(Storage.exists("/out/1/2/3/4/Series"));
  // Five folders deep is still listed.
  EXPECT_EQ(filebatch::moveItems({"/in/a.epub"}, "/out/1/2/3/4", Mover::move, &mover).done, 1);
}

TEST_F(FileBatchOpsTest, AnOversizedFolderStaysWhereItIs) {
  for (size_t i = 0; i <= filebatch::MAX_TREE_ENTRIES; ++i) {
    fake::add("/in/Big/f" + std::to_string(i) + ".txt");
  }
  Mover mover;

  const auto outcome = filebatch::moveItems({"/in/Big"}, "/out", Mover::move, &mover);

  EXPECT_EQ(outcome.skipped, 1);
  EXPECT_TRUE(mover.calls.empty());
  EXPECT_FALSE(Storage.exists("/out/Big"));
}

TEST_F(FileBatchOpsTest, AKeyStaysBesideABookThatCouldNotMove) {
  fake::add("/in/Series/v1.epub");
  fake::add("/in/Series/v1.epub.key", "wrapped");
  Mover mover;
  mover.failFrom = 0;

  const auto outcome = filebatch::moveItems({"/in/Series"}, "/out", Mover::move, &mover);

  EXPECT_EQ(outcome.skipped, 1);
  EXPECT_TRUE(Storage.exists("/in/Series/v1.epub.key"));
  EXPECT_FALSE(Storage.exists("/out/Series"));
}

TEST_F(FileBatchOpsTest, DeletionCountsWhatIsReallyGone) {
  fake::add("/in/a.epub");
  fake::add("/in/Series/v1.epub");
  Deleter deleter;

  const auto outcome =
      filebatch::deleteItems({"/in/a.epub", "/in/Series", "/in/missing.epub"}, Deleter::remove, &deleter);
  EXPECT_EQ(outcome.done, 3);
  EXPECT_EQ(deleter.calls.size(), 2u);
  EXPECT_FALSE(Storage.exists("/in/Series/v1.epub"));

  fake::add("/in/b.epub");
  Deleter liar;
  liar.refuse = true;
  const auto refused = filebatch::deleteItems({"/in/b.epub"}, Deleter::remove, &liar);
  EXPECT_EQ(refused.failed, 1);
  EXPECT_TRUE(Storage.exists("/in/b.epub"));
}

TEST_F(FileBatchOpsTest, AFolderMergesIntoOneOfTheSameNameAlreadyThere) {
  // The card refuses mkdir on an existing folder (SdFat O_EXCL); the move must use it.
  fake::add("/out/Series/v0.epub");
  fake::add("/in/Series/v1.epub");
  ASSERT_FALSE(Storage.mkdir("/out/Series"));
  Mover mover;

  const auto outcome = filebatch::moveItems({"/in/Series"}, "/out", Mover::move, &mover);

  EXPECT_EQ(outcome.done, 1);
  EXPECT_TRUE(Storage.exists("/out/Series/v0.epub"));
  EXPECT_TRUE(Storage.exists("/out/Series/v1.epub"));
  EXPECT_FALSE(Storage.exists("/in/Series"));
}

TEST_F(FileBatchOpsTest, NothingMovedLeavesAnExistingFolderAlone) {
  fake::add("/out/Series/v1.epub", "theirs");
  fake::add("/in/Series/v1.epub", "mine");
  Mover mover;

  const auto outcome = filebatch::moveItems({"/in/Series"}, "/out", Mover::move, &mover);

  EXPECT_EQ(outcome.skipped, 1);
  EXPECT_TRUE(Storage.exists("/out/Series/v1.epub"));
  EXPECT_TRUE(Storage.exists("/in/Series/v1.epub"));
}

TEST_F(FileBatchOpsTest, TheDeleteConfirmationCountsBooksInsideFolders) {
  fake::add("/in/a.epub");
  fake::add("/in/notes.png");
  fake::add("/in/Series/v1.epub");
  fake::add("/in/Series/sub/v2.txt");
  fake::add("/in/Series/cover.jpg");
  const auto isBook = [](const std::string& name) { return name.ends_with(".epub") || name.ends_with(".txt"); };
  bool capped = true;

  EXPECT_EQ(filebatch::countBooks({"/in/a.epub", "/in/notes.png", "/in/Series", "/.hidden"}, isBook, capped), 3u);
  EXPECT_FALSE(capped);
}
