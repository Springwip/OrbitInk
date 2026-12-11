#include <HalStorage.h>
#include <gtest/gtest.h>
#include <unistd.h>

#include "util/PluginBundle.h"
#include "util/PluginEvents.h"

namespace {
int subscriptionRefreshes = 0;
}
namespace pluginevents {
void refreshSubscriptions() { ++subscriptionRefreshes; }
}  // namespace pluginevents

namespace {
class BundleTest : public testing::Test {
 protected:
  static constexpr const char* dest = "/plugins/example";
  void SetUp() override {
    bundle_test::root = std::filesystem::temp_directory_path() / ("crossink-bundle-test-" + std::to_string(getpid()));
    std::filesystem::remove_all(bundle_test::root);
    std::filesystem::create_directories(bundle_test::root / ".crosspoint");
    bundle_test::renameCalls = bundle_test::failRename = 0;
    bundle_test::failJournalClose = false;
    bundle_test::failStageWrite = false;
    subscriptionRefreshes = 0;
    write(std::string(dest) + "/plugin.js", "old script");
    write(std::string(dest) + "/token.json", "saved login");
  }
  void TearDown() override { std::filesystem::remove_all(bundle_test::root); }
  static void write(const std::string& path, const std::string& value) {
    const auto disk = bundle_test::physical(path);
    std::filesystem::create_directories(disk.parent_path());
    std::ofstream(disk) << value;
  }
  static std::string read(const std::string& path) {
    std::ifstream file(bundle_test::physical(path));
    return {std::istreambuf_iterator<char>(file), {}};
  }
  void stage() {
    ASSERT_TRUE(PluginBundle::prepare(dest, nullptr, nullptr));
    write(PluginBundle::stagingPath(dest) + "/plugin.js", "new script");
  }
};
TEST_F(BundleTest, SuccessfulUpdatePreservesExistingLogin) {
  stage();
  ASSERT_TRUE(PluginBundle::publish(dest));
  EXPECT_EQ(read(std::string(dest) + "/plugin.js"), "new script");
  EXPECT_EQ(read(std::string(dest) + "/token.json"), "saved login");
  EXPECT_FALSE(Storage.exists("/.crosspoint/plugin-install.txt"));
  EXPECT_EQ(subscriptionRefreshes, 1);
}
TEST_F(BundleTest, FailedRenameNeverLosesInstalledFolder) {
  for (int failAt = 1; failAt <= 3; ++failAt) {
    stage();
    bundle_test::renameCalls = 0;
    bundle_test::failRename = failAt;
    EXPECT_FALSE(PluginBundle::publish(dest));
    EXPECT_EQ(subscriptionRefreshes, 0);
    bundle_test::failRename = 0;
    ASSERT_TRUE(PluginBundle::recoverPending());
    EXPECT_EQ(read(std::string(dest) + "/plugin.js"), "old script");
    EXPECT_EQ(read(std::string(dest) + "/token.json"), "saved login");
    PluginBundle::discard(dest);
  }
}
TEST_F(BundleTest, InterruptedSwapRestoresOldFolder) {
  stage();
  write("/.crosspoint/plugin-install.txt", dest);
  ASSERT_TRUE(Storage.rename(dest, "/plugins/.example.plugin-old"));
  ASSERT_TRUE(PluginBundle::recoverPending());
  EXPECT_EQ(read(std::string(dest) + "/plugin.js"), "old script");
}
TEST_F(BundleTest, InterruptedCleanupKeepsNewFolder) {
  stage();
  write("/.crosspoint/plugin-install.txt", dest);
  ASSERT_TRUE(Storage.rename(dest, "/plugins/.example.plugin-old"));
  ASSERT_TRUE(Storage.rename(PluginBundle::stagingPath(dest).c_str(), dest));
  ASSERT_TRUE(PluginBundle::recoverPending());
  EXPECT_EQ(read(std::string(dest) + "/plugin.js"), "new script");
  EXPECT_FALSE(Storage.exists("/plugins/.example.plugin-old"));
}
TEST_F(BundleTest, FailedJournalCloseLeavesOriginalIntact) {
  stage();
  bundle_test::failJournalClose = true;
  EXPECT_FALSE(PluginBundle::publish(dest));
  EXPECT_EQ(read(std::string(dest) + "/plugin.js"), "old script");
}
TEST_F(BundleTest, CancelledStagingLeavesOriginalIntact) {
  EXPECT_FALSE(PluginBundle::prepare(dest, [](void*) { return true; }, nullptr));
  EXPECT_EQ(read(std::string(dest) + "/plugin.js"), "old script");
  EXPECT_FALSE(Storage.exists(PluginBundle::stagingPath(dest).c_str()));
}
TEST_F(BundleTest, FullCardWhileStagingKeepsInstalledDictionary) {
  // Reinstalling a dictionary copies the installed folder first; a full card fails that copy.
  write(std::string(dest) + "/french.idx", std::string(5000, 'i'));
  write(std::string(dest) + "/french.qidx.tmp", "left by an interrupted index build");
  bundle_test::failStageWrite = true;
  EXPECT_FALSE(PluginBundle::prepare(dest, nullptr, nullptr));
  EXPECT_EQ(read(std::string(dest) + "/plugin.js"), "old script");
  EXPECT_EQ(read(std::string(dest) + "/french.idx"), std::string(5000, 'i'));
  EXPECT_FALSE(Storage.exists(PluginBundle::stagingPath(dest).c_str()));
  // The next attempt starts clean and succeeds once there is room.
  bundle_test::failStageWrite = false;
  stage();
  ASSERT_TRUE(PluginBundle::publish(dest));
  EXPECT_EQ(read(std::string(dest) + "/plugin.js"), "new script");
  EXPECT_EQ(read(std::string(dest) + "/french.idx"), std::string(5000, 'i'));
}
TEST_F(BundleTest, ReinstallLeavesBundleFilesToTheDownload) {
  // Reinstalling the French dictionary copied every installed file before downloading the
  // same files again: minutes of card writes with no progress on an EEGO A4.
  write(std::string(dest) + "/french.idx", "old index");
  write(std::string(dest) + "/french.dict.dz", "old definitions");
  write(std::string(dest) + "/french.qidx", "index of the old french.idx");
  write(std::string(dest) + "/french.syn.qidx", "index of the old french.syn");
  write(std::string(dest) + "/notes/user.txt", "kept");
  const std::vector<std::string> bundle{"plugin.js", "french.idx", "french.dict.dz", "french.syn", "notes/missing.txt"};
  ASSERT_TRUE(PluginBundle::prepare(dest, nullptr, nullptr, &bundle));
  const std::string stage = PluginBundle::stagingPath(dest);
  EXPECT_FALSE(Storage.exists((stage + "/plugin.js").c_str()));
  EXPECT_FALSE(Storage.exists((stage + "/french.idx").c_str()));
  EXPECT_FALSE(Storage.exists((stage + "/french.dict.dz").c_str()));
  // Quick indexes of re-downloaded indexes are stale and get rebuilt on the next lookup.
  EXPECT_FALSE(Storage.exists((stage + "/french.qidx").c_str()));
  EXPECT_FALSE(Storage.exists((stage + "/french.syn.qidx").c_str()));
  // Files the bundle does not ship are carried over.
  EXPECT_EQ(read(stage + "/token.json"), "saved login");
  EXPECT_EQ(read(stage + "/notes/user.txt"), "kept");
  // Until publish, the installed dictionary is untouched.
  EXPECT_EQ(read(std::string(dest) + "/french.idx"), "old index");
  write(stage + "/plugin.js", "new script");
  write(stage + "/french.idx", "new index");
  write(stage + "/french.dict.dz", "new definitions");
  ASSERT_TRUE(PluginBundle::publish(dest));
  EXPECT_EQ(read(std::string(dest) + "/french.idx"), "new index");
  EXPECT_EQ(read(std::string(dest) + "/french.dict.dz"), "new definitions");
  EXPECT_FALSE(Storage.exists((std::string(dest) + "/french.qidx").c_str()));
  EXPECT_EQ(read(std::string(dest) + "/token.json"), "saved login");
}
TEST_F(BundleTest, FailedReinstallDownloadKeepsInstalledDictionary) {
  write(std::string(dest) + "/french.idx", "old index");
  write(std::string(dest) + "/french.qidx", "index of the old french.idx");
  const std::vector<std::string> bundle{"plugin.js", "french.idx"};
  ASSERT_TRUE(PluginBundle::prepare(dest, nullptr, nullptr, &bundle));
  write(PluginBundle::stagingPath(dest) + "/french.idx", "partial");
  PluginBundle::discard(dest);  // download failed or was cancelled
  EXPECT_EQ(read(std::string(dest) + "/french.idx"), "old index");
  EXPECT_EQ(read(std::string(dest) + "/french.qidx"), "index of the old french.idx");
  EXPECT_EQ(read(std::string(dest) + "/plugin.js"), "old script");
  EXPECT_FALSE(Storage.exists(PluginBundle::stagingPath(dest).c_str()));
}
}  // namespace
