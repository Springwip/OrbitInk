#include <HalStorage.h>
#include <SyncLog.h>
#include <gtest/gtest.h>

namespace {
class SyncLogTest : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.files.clear();
    failBookmarkWriteOpen = false;
  }
};

TEST_F(SyncLogTest, RedactsRoutesAndRotatesWithinStorageBudget) {
  ASSERT_TRUE(SyncLog::record("GET", "/syncs/progress/private-book?token=secret", 401, "authentication-failed"));
  ASSERT_TRUE(
      SyncLog::record("GET", "https://user:password@private-server/path?token=secret", -1, "connection-failed"));
  const auto log = Storage.files.at(SyncLog::PATH);
  EXPECT_NE(log.find("/syncs/progress/:document"), std::string::npos);
  for (const char* secret : {"private-book", "token", "secret", "password", "private-server"})
    EXPECT_EQ(log.find(secret), std::string::npos);
  Storage.files[SyncLog::PATH].assign(SyncLog::MAX_BYTES, 'x');
  ASSERT_TRUE(SyncLog::record("PUT", "/syncs/progress", 500, "server-error"));
  EXPECT_EQ(Storage.files.at(SyncLog::PREVIOUS_PATH).size(), SyncLog::MAX_BYTES);
  EXPECT_LT(Storage.files.at(SyncLog::PATH).size(), 224U);
  Storage.files[SyncLog::PATH].assign(SyncLog::MAX_BYTES, 'y');
  ASSERT_TRUE(SyncLog::record("GET", "/syncs/progress/:document", 200, "ok"));
  EXPECT_EQ(Storage.files.at(SyncLog::PREVIOUS_PATH).front(), 'y');
}

// A log that cannot be written must leave the request's own result alone.
TEST_F(SyncLogTest, UnwritableLogKeepsTheRequestResult) {
  failBookmarkWriteOpen = true;
  int httpCode = -1;
  {
    SyncLog::Request request("PUT", "/syncs/progress", httpCode);
    EXPECT_EQ(httpCode, 0);
    httpCode = 200;
    request.finish("ok");
  }
  EXPECT_EQ(httpCode, 200);
  EXPECT_FALSE(Storage.files.contains(SyncLog::PATH));
}
}  // namespace
