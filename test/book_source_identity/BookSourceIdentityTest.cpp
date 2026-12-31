#include <HalStorage.h>
#include <gtest/gtest.h>

#include "BookSourceIdentity.h"

using namespace BookSourceIdentity;

namespace {
constexpr char BOOK[] = "/books/a.epub";
constexpr char CACHE[] = "/.orbitink/epub_1";

class BookSourceIdentityTest : public testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    put(100, 7);
  }
  static void put(const size_t bytes, const uint32_t modified) {
    auto data = std::make_shared<fault_storage::Data>();
    data->bytes.assign(bytes, 1);
    data->modified = modified;
    fault_storage::card().files[BOOK] = data;
  }
  static State now() {
    Identity identity{};
    return read(BOOK, identity) ? compare(CACHE, identity) : State::Unknown;
  }
};

TEST_F(BookSourceIdentityTest, AReplacedFileIsSeenByItsSizeOrItsDate) {
  EXPECT_EQ(now(), State::Unknown);  // a cache made before this record existed
  Identity identity{};
  ASSERT_TRUE(read(BOOK, identity));
  ASSERT_TRUE(save(CACHE, identity));
  EXPECT_EQ(now(), State::Same);
  put(100, 8);
  EXPECT_EQ(now(), State::Changed);
  put(101, 7);
  EXPECT_EQ(now(), State::Changed);
}

TEST_F(BookSourceIdentityTest, ACardErrorNeverLooksLikeAReplacedBook) {
  Identity identity{};
  ASSERT_TRUE(read(BOOK, identity));
  ASSERT_TRUE(save(CACHE, identity));
  auto& card = fault_storage::card();
  card.readErrorAt[recordPath(CACHE)] = 4;
  EXPECT_EQ(now(), State::Unknown);
  card.readErrorAt.clear();
  card.failOpenRead.insert(BOOK);
  EXPECT_EQ(now(), State::Unknown);
  card.failOpenRead.clear();
  card.files[recordPath(CACHE)]->bytes.resize(9);  // cut short
  EXPECT_EQ(now(), State::Unknown);
}
}  // namespace
