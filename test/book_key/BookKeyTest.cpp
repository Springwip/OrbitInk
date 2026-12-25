// The key file of a copy-protected book follows its book through a rename, although the
// firmware no longer opens such books: nothing the card holds may be lost.
#include <BookKey.h>
#include <HalStorage.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace {
const std::string BOOK = "/Books/a.epub";
const std::string MOVED = "/Sorted/b.epub";

// A version 2 record for a 16-byte key: the header the firmware checks, then any bytes.
std::vector<uint8_t> keyRecord() {
  std::vector<uint8_t> bytes(58, 7);
  const uint8_t header[] = {'F', 'I', 'B', 'K', 2, 16};
  std::copy(std::begin(header), std::end(header), bytes.begin());
  return bytes;
}

class BookKeyTest : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    Storage.put(BOOK, {'b', 'o', 'o', 'k'});
  }
};

TEST_F(BookKeyTest, ThePlainBookIsRenamed) {
  EXPECT_FALSE(bookkey::hasSidecar(BOOK));
  EXPECT_TRUE(bookkey::moveFile(BOOK, MOVED));
  EXPECT_FALSE(Storage.exists(BOOK.c_str()));
  EXPECT_TRUE(Storage.exists(MOVED.c_str()));
}

TEST_F(BookKeyTest, TheKeyFollowsItsBookUnchanged) {
  Storage.put(BOOK + ".key", keyRecord());
  EXPECT_TRUE(bookkey::hasSidecar(BOOK));
  ASSERT_TRUE(bookkey::moveFile(BOOK, MOVED));
  ASSERT_NE(Storage.bytes(MOVED + ".key"), nullptr);
  EXPECT_EQ(*Storage.bytes(MOVED + ".key"), keyRecord());
  EXPECT_FALSE(Storage.exists((BOOK + ".key").c_str()));
}

TEST_F(BookKeyTest, OnlyAKeyRecordNamedOldCountsAsAKey) {
  Storage.put(BOOK + ".key.old", {'n', 'o', 't', 'e'});
  EXPECT_FALSE(bookkey::hasSidecar(BOOK));
  ASSERT_TRUE(bookkey::moveFile(BOOK, MOVED));
  EXPECT_TRUE(Storage.exists((BOOK + ".key.old").c_str()));

  ASSERT_TRUE(bookkey::moveFile(MOVED, BOOK));
  Storage.put(BOOK + ".key.old", keyRecord());
  ASSERT_TRUE(bookkey::moveFile(BOOK, MOVED));
  ASSERT_NE(Storage.bytes(MOVED + ".key"), nullptr);
  EXPECT_EQ(*Storage.bytes(MOVED + ".key"), keyRecord());
}

TEST_F(BookKeyTest, AnOccupiedNameIsNeverReplaced) {
  Storage.put(BOOK + ".key", keyRecord());
  Storage.put(MOVED + ".key", {'o', 't', 'h', 'e', 'r'});
  EXPECT_FALSE(bookkey::moveFile(BOOK, MOVED));
  Storage.put(MOVED, {'x'});
  EXPECT_FALSE(bookkey::moveFile(BOOK, MOVED));
  EXPECT_TRUE(Storage.exists(BOOK.c_str()));
  EXPECT_EQ(*Storage.bytes(BOOK + ".key"), keyRecord());
}

// Wherever the power is cut, the book exists once and a complete key sits beside it.
TEST_F(BookKeyTest, ACutAtAnyStepKeepsTheBookAndItsKey) {
  for (long cut = 0; cut < 12; ++cut) {
    Storage.reset();
    Storage.put(BOOK, {'b', 'o', 'o', 'k'});
    Storage.put(BOOK + ".key", keyRecord());
    Storage.faults().powerCutAfter = cut;
    bookkey::moveFile(BOOK, MOVED);
    const bool atSource = Storage.exists(BOOK.c_str());
    ASSERT_NE(atSource, Storage.exists(MOVED.c_str())) << cut;
    const auto* key = Storage.bytes((atSource ? BOOK : MOVED) + ".key");
    ASSERT_NE(key, nullptr) << cut;
    EXPECT_EQ(*key, keyRecord()) << cut;
  }
}
}  // namespace
