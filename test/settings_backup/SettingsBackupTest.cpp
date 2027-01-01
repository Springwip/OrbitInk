// Backups of the settings files on the card, which no test ran before.
#include <AppVersion.h>
#include <CrossPointSettings.h>
#include <HalStorage.h>
#include <SettingsBackup.h>
#include <WifiCredentialStore.h>
#include <gtest/gtest.h>

#include <string>

const char* AppVersion::version() { return "1.2.3"; }

namespace {
using SettingsBackupFormat::Reason;

void put(const std::string& path, const std::string& text) { fake::add(path, text); }

std::string text(const std::string& path) {
  const auto found = fake::files.find(path);
  return found == fake::files.end() ? "(none)" : std::string(found->second->bytes.begin(), found->second->bytes.end());
}

class SettingsBackupTest : public ::testing::Test {
 protected:
  void SetUp() override { fake::files.clear(); }

  const std::string settings = CrossPointSettings::getFilePath();
  const std::string wifi = WifiCredentialStore::getFilePath();
  SettingsBackup::Entry entries[10];

  // Backups 1 to n, each holding its number.
  void fill(const int n) {
    for (int i = 1; i <= n; ++i) {
      put(settings, "settings " + std::to_string(i));
      ASSERT_TRUE(SettingsBackup::create(Reason::Manual));
    }
  }
};

TEST_F(SettingsBackupTest, RestoresEveryFileAndSavesWhatWasInPlace) {
  put(settings, "old");
  put(wifi, std::string(3000, 'w'));
  ASSERT_TRUE(SettingsBackup::create(Reason::Update));
  put(settings, "new");
  put(wifi, "changed");

  ASSERT_EQ(SettingsBackup::list(entries, 10), 1);
  EXPECT_STREQ(entries[0].manifest.version, "1.2.3");
  EXPECT_EQ(entries[0].manifest.files, 2);
  ASSERT_TRUE(SettingsBackup::restore(entries[0].number));
  EXPECT_EQ(text(settings), "old");
  EXPECT_EQ(text(wifi), std::string(3000, 'w'));

  ASSERT_EQ(SettingsBackup::list(entries, 10), 2);
  EXPECT_EQ(entries[0].manifest.reason, Reason::Restore);
  ASSERT_TRUE(SettingsBackup::restore(entries[0].number));
  EXPECT_EQ(text(settings), "new");
}

TEST_F(SettingsBackupTest, KeepsTheNewest) {
  fill(SettingsBackup::KEEP + 3);
  ASSERT_EQ(SettingsBackup::list(entries, 10), SettingsBackup::KEEP);
  for (int i = 0; i < SettingsBackup::KEEP; ++i) {
    EXPECT_EQ(entries[i].number, static_cast<unsigned>(SettingsBackup::KEEP + 3 - i));
  }
}

// Saving the settings in place made one backup too many, and the one to restore was removed.
TEST_F(SettingsBackupTest, RestoresTheOldestBackup) {
  fill(SettingsBackup::KEEP);
  put(settings, "now");
  ASSERT_TRUE(SettingsBackup::restore(1));
  EXPECT_EQ(text(settings), "settings 1");
  EXPECT_EQ(text("/.orbitink/backups/settings-1/crossink-settings.json"), "settings 1");
  EXPECT_EQ(text("/.orbitink/backups/settings-6/crossink-settings.json"), "now");
  // The next backup brings the count back.
  ASSERT_TRUE(SettingsBackup::create(Reason::Manual));
  EXPECT_EQ(SettingsBackup::list(entries, 10), SettingsBackup::KEEP);
}

TEST_F(SettingsBackupTest, AnInterruptedBackupIsNeitherListedNorRestored) {
  put(settings, "in place");
  put("/.orbitink/backups/settings-1/crossink-settings.json", "half");
  fake::files["/.orbitink/backups"] = std::make_shared<fake::Node>();
  EXPECT_EQ(SettingsBackup::list(entries, 10), 0);
  EXPECT_FALSE(SettingsBackup::restore(1));
  EXPECT_EQ(text(settings), "in place");
}
}  // namespace
