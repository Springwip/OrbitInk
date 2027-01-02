#include <BookOrbitBookStates.h>
#include <BookOrbitDownloadIndex.h>
#include <HalStorage.h>
#include <gtest/gtest.h>

#include <cstdlib>
#include <string>
#include <vector>

#include "reading/BookReadingStats.h"

bool BookReadingStats::peekCompleted(const std::string&) { return false; }
bool FinishedBooks::contains(const std::string&) const { return false; }

// The index is only asked which book a path is: "/Books/<id>.epub".
bool BookOrbitDownloadIndex::bookIdForPath(const std::string& path, int64_t& outBookId) {
  outBookId = std::atoll(path.c_str() + path.find_last_of('/') + 1);
  return outBookId > 0;
}

namespace {

std::string bookPath(const int64_t id) { return "/Books/" + std::to_string(id) + ".epub"; }

class BookOrbitBookStatesStore : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    Storage.mkdir("/.orbitink");
  }

  static void saveRatedBooks(const size_t count) {
    std::vector<BookOrbitBookStates::Record> records(count);
    for (size_t i = 0; i < count; i++) {
      records[i].bookId = static_cast<int64_t>(i) + 1;
      records[i].rating = static_cast<uint8_t>(i % 5 + 1);
    }
    ASSERT_TRUE(BookOrbitBookStates::save(records));
  }
};

}  // namespace

// Rating one more book in a large library must not cost the first book its own rating.
TEST_F(BookOrbitBookStatesStore, ALargeLibraryKeepsEveryRating) {
  constexpr size_t kBooks = 600;
  saveRatedBooks(kBooks);
  ASSERT_TRUE(BookOrbitBookStates::setRating(bookPath(kBooks + 1), 4));

  std::vector<BookOrbitBookStates::Record> records;
  ASSERT_TRUE(BookOrbitBookStates::load(records));
  EXPECT_EQ(records.size(), kBooks + 1);
  for (const int64_t id : {int64_t{1}, int64_t{257}, int64_t{600}}) {
    EXPECT_EQ(BookOrbitBookStates::rating(bookPath(id)), (id - 1) % 5 + 1) << id;
  }
  EXPECT_EQ(BookOrbitBookStates::rating(bookPath(kBooks + 1)), 4);
}

TEST_F(BookOrbitBookStatesStore, PastTheLimitTheOldestRecordsGo) {
  saveRatedBooks(BookOrbitBookStates::MAX_BOOKS + 3);
  std::vector<BookOrbitBookStates::Record> records;
  ASSERT_TRUE(BookOrbitBookStates::load(records));
  ASSERT_EQ(records.size(), BookOrbitBookStates::MAX_BOOKS);
  EXPECT_EQ(records.front().bookId, 4);
}
