// Deleting a book with its notes: the real stores and Library index over an in-memory card.
#include <HalStorage.h>
#include <LibraryBuilder.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "BookmarkStore.h"
#include "ClippingStore.h"
#include "reading/ReadingStatsUtils.h"
#include "util/BookContentId.h"
#include "util/BookDeletion.h"

bool ReadingStatsDate::isValid() const { return false; }
uint32_t readingStatsDayIndex(const ReadingStatsDate&) { return 0; }

bool library::clearReplacedBookCache(const std::string&) { return true; }

// The bytes are the identity, as with the partial MD5.
std::string BookContentId::contentHash(const std::string& path) {
  const auto found = fake::files.find(path);
  if (found == fake::files.end()) return {};
  const std::string bytes(found->second->bytes.begin(), found->second->bytes.end());
  char hash[33];
  std::snprintf(hash, sizeof(hash), "%032zx", std::hash<std::string>{}(bytes));
  return hash;
}
std::string BookContentId::bookStateDirName(const std::string&) { return ""; }
std::string BookContentId::bookStateDir(const std::string&) { return ""; }

namespace {
constexpr char BOOK[] = "/a/book.epub";
constexpr char COPY[] = "/b/book.epub";

void addNotes(const std::string& path) {
  BookmarkStore& bookmarks = BookmarkStore::getInstance();
  ASSERT_TRUE(bookmarks.loadForBook(path, "Title", "Author", "epub"));
  ASSERT_EQ(bookmarks.addBookmark(1, 0.5f, 10, "Chapter", UINT16_MAX, "text", 1000), BookmarkStore::AddResult::Added);
  bookmarks.unload();
  ClippingStore& clippings = ClippingStore::getInstance();
  ASSERT_TRUE(clippings.loadForBook(path, "Title", "Author", "epub"));
  ASSERT_EQ(clippings.addClipping(0, 0, 0, 1, 0, 2, 3, "Chapter", 0, "passage", UINT16_MAX, 123),
            ClippingStore::AddResult::Added);
  clippings.unload();
}

// The books Saved items lists, with one bookmark and one highlight each.
std::vector<std::string> annotatedBooks() {
  std::vector<BookmarkedBookEntry> bookmarked;
  std::vector<ClippedBookEntry> clipped;
  EXPECT_TRUE(BookmarkStore::getAllBookmarkedBooks(bookmarked));
  EXPECT_TRUE(ClippingStore::getAllClippedBooks(clipped));
  std::vector<std::string> paths;
  for (const auto& book : bookmarked) paths.push_back(book.bookPath);
  EXPECT_EQ(bookmarked.size(), clipped.size());
  for (size_t i = 0; i < clipped.size() && i < paths.size(); ++i) EXPECT_EQ(clipped[i].bookPath, paths[i]);
  return paths;
}
}  // namespace

class BookDeletionTest : public testing::Test {
 protected:
  void SetUp() override {
    fake::reset();
    fake::add("/.orbitink", "");
    fake::files["/.orbitink"]->directory = true;
    fake::add(BOOK, "the same bytes");
  }
  static void scanLibrary() {
    library::BuildStats stats;
    ASSERT_TRUE(library::buildLibraryIndex("/", stats, false));
  }
};

TEST_F(BookDeletionTest, TheNotesGoWithTheLastCopy) {
  addNotes(BOOK);
  fake::add("/b/other.epub", "other bytes...");  // the same size
  scanLibrary();
  ASSERT_TRUE(BookDeletion::remove(BOOK));
  EXPECT_FALSE(Storage.exists(BOOK));
  fake::add(BOOK, "the same bytes");
  EXPECT_TRUE(annotatedBooks().empty());
}

TEST_F(BookDeletionTest, AnotherCopyKeepsTheNotes) {
  addNotes(BOOK);
  fake::add(COPY, "the same bytes");
  scanLibrary();
  ASSERT_TRUE(BookDeletion::remove(BOOK));
  EXPECT_EQ(annotatedBooks(), std::vector<std::string>{COPY});
  ASSERT_TRUE(BookDeletion::remove(COPY));
  fake::add(COPY, "the same bytes");
  EXPECT_TRUE(annotatedBooks().empty());
}

// The notes name the copy they were last opened from, which needs no scan of the Library.
TEST_F(BookDeletionTest, TheCopyTheNotesNameKeepsThem) {
  addNotes(BOOK);
  fake::add(COPY, "the same bytes");
  ASSERT_TRUE(BookDeletion::remove(COPY));
  EXPECT_EQ(annotatedBooks(), std::vector<std::string>{BOOK});
}

TEST_F(BookDeletionTest, ABookTheCardKeepsKeepsItsNotes) {
  addNotes(BOOK);
  fake::failRemovePath = BOOK;
  EXPECT_FALSE(BookDeletion::remove(BOOK));
  EXPECT_TRUE(Storage.exists(BOOK));
  EXPECT_EQ(annotatedBooks(), std::vector<std::string>{BOOK});
}

TEST_F(BookDeletionTest, AFolderWithBothCopiesTakesTheNotes) {
  addNotes(BOOK);
  fake::add("/a/copy.epub", "the same bytes");
  scanLibrary();
  const auto first = BookDeletion::describe(BOOK);
  const auto second = BookDeletion::describe("/a/copy.epub");
  ASSERT_TRUE(Storage.removeDir("/a"));
  BookDeletion::forget(first);
  BookDeletion::forget(second);
  fake::add(BOOK, "the same bytes");
  EXPECT_TRUE(annotatedBooks().empty());
}
