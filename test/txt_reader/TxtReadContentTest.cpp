#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "Txt.h"

namespace {

constexpr const char* kPath = "/read/book.txt";

class TxtReadContentTest : public ::testing::Test {
 protected:
  void SetUp() override {
    stubFailRead = false;
    stubShortRead = -1;
    Storage.files.clear();
    Storage.files[kPath] = "First page text. Second page text.";
    ASSERT_TRUE(txt.load());
  }
  Txt txt{kPath, "/.crosspoint"};
};

TEST_F(TxtReadContentTest, ReadsTheRequestedBytes) {
  char buffer[12] = {};
  ASSERT_TRUE(txt.readContent(reinterpret_cast<uint8_t*>(buffer), 17, 11));
  EXPECT_EQ(std::string(buffer, 11), "Second page");
}

TEST_F(TxtReadContentTest, SdReadErrorIsAnError) {
  // read() returns -1 on an SD error; it used to be stored in a size_t and taken as data.
  stubFailRead = true;
  uint8_t buffer[8];
  EXPECT_FALSE(txt.readContent(buffer, 0, sizeof(buffer)));
}

TEST_F(TxtReadContentTest, ShortReadIsAnError) {
  // The end of the buffer would still hold the previous page.
  char buffer[11];
  std::memset(buffer, 'x', sizeof(buffer));
  stubShortRead = 4;
  EXPECT_FALSE(txt.readContent(reinterpret_cast<uint8_t*>(buffer), 0, sizeof(buffer)));
}

}  // namespace
