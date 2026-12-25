#include <gtest/gtest.h>

#include <string>

#include "../../src/reading/BookReadingStats.h"
#include "../../src/reading/BookStatsTracking.h"
#include "../../src/util/BookCacheUtils.h"
#include "CrossPointSettings.h"
#include "Epub.h"
#include "HalStorage.h"
#include "LibraryBuilder.h"
#include "Txt.h"

// Stub only the completion peek; persistence uses the production implementation.
bool BookReadingStats::peekCompleted(const std::string&) { return false; }

namespace {

class BookCacheUtilsTest : public ::testing::Test {
 protected:
  std::string cachePath;

  void SetUp() override {
    fake::reset();
    SETTINGS.trackReadingStats = 1;
    cachePath = Epub("/a.epub", "/.orbitink").getCachePath();
    fake::add(cachePath + "/progress.bin", "progress");
    fake::add(cachePath + "/stats_v6.bin", "stats");
    fake::add(cachePath + "/reader_settings.bin", "settings");
    fake::add(cachePath + "/reading_stats_off", "off");
    fake::add(cachePath + "/book.bin", "derived");
    fake::add("/a.epub", "aaaa");
  }

  // Written by earlier versions for a KOReader server. Nothing reads it now, but it stays on the card.
  void seedSyncHistory() {
    fake::add(cachePath + "/sync.bin", "sync");
    fake::add(cachePath + "/sync.bin.bak", "sync backup");
  }

  void expectSyncHistoryIntact() {
    const auto& bytes = fake::files.at(cachePath + "/sync.bin")->bytes;
    EXPECT_EQ(std::string(bytes.begin(), bytes.end()), "sync");
  }

  void expectUserStateIntact() {
    const auto expectFile = [](const std::string& path, const std::string& expected) {
      ASSERT_TRUE(Storage.exists(path.c_str())) << path;
      const auto& bytes = fake::files.at(path)->bytes;
      EXPECT_EQ(std::string(bytes.begin(), bytes.end()), expected);
    };
    expectFile(cachePath + "/progress.bin", "progress");
    expectFile(cachePath + "/stats_v6.bin", "stats");
    expectFile(cachePath + "/reader_settings.bin", "settings");
    expectFile(cachePath + "/reading_stats_off", "off");
  }
};

TEST_F(BookCacheUtilsTest, ClearsDerivedFilesWhileKeepingReadingState) {
  ASSERT_TRUE(clearBookCachePreservingUserState("/a.epub"));
  expectUserStateIntact();
  EXPECT_FALSE(Storage.exists((cachePath + "/book.bin").c_str()));
  EXPECT_EQ(fake::directoryEntriesByPath[cachePath], 0u);
}

TEST_F(BookCacheUtilsTest, ReplacementPreservesParkedReaderCheckpointAndHistory) {
  const auto txtCache = Txt("/a.txt", "/.orbitink").getCachePath();
  fake::add("/a.txt", "updated text");
  fake::add(txtCache + "/progress.bin.bak", "old position");
  fake::add(cachePath + "/dictionary_history.txt.bak", "prior history");
  ASSERT_TRUE(clearBookCachePreservingUserState("/a.txt"));
  ASSERT_TRUE(clearBookCachePreservingUserState("/a.epub"));
  const auto& position = fake::files.at(txtCache + "/progress.bin.bak")->bytes;
  const auto& history = fake::files.at(cachePath + "/dictionary_history.txt.bak")->bytes;
  EXPECT_EQ(std::string(position.begin(), position.end()), "old position");
  EXPECT_EQ(std::string(history.begin(), history.end()), "prior history");
}

TEST_F(BookCacheUtilsTest, RetryRecoversStatsAfterFailedRestore) {
  fake::failRenameToPath = cachePath + "/stats_v6.bin";
  ASSERT_FALSE(clearBookCachePreservingUserState("/a.epub"));
  ASSERT_TRUE(Storage.exists((cachePath + ".upload_preserve_stats_v6.bin").c_str()));
  ASSERT_TRUE(Storage.exists((cachePath + ".upload_preserve_stats_pending").c_str()));

  ASSERT_TRUE(clearBookCachePreservingUserState("/a.epub"));
  expectUserStateIntact();
  EXPECT_FALSE(Storage.exists((cachePath + ".upload_preserve_stats_v6.bin").c_str()));
  EXPECT_FALSE(Storage.exists((cachePath + ".upload_preserve_stats_pending").c_str()));
}

TEST_F(BookCacheUtilsTest, CacheClearPreservesBothStatsSlotsAndLegacyRecovery) {
  fake::add(cachePath + "/stats_v6.bin.bak", "latest checkpoint");
  fake::add(cachePath + "/stats_v5.bin.tmp", "legacy recovery");
  for (const bool directoryClear : {false, true}) {
    ASSERT_TRUE(directoryClear ? clearBookCacheDirectoryPreservingStats(cachePath)
                               : clearBookCachePreservingUserState("/a.epub"));
    ASSERT_TRUE(Storage.exists((cachePath + "/stats_v6.bin.bak").c_str()));
    const auto& latest = fake::files.at(cachePath + "/stats_v6.bin.bak")->bytes;
    EXPECT_EQ(std::string(latest.begin(), latest.end()), "latest checkpoint");
    EXPECT_TRUE(Storage.exists((cachePath + "/stats_v5.bin.tmp").c_str()));
  }
}

TEST_F(BookCacheUtilsTest, RetryRecoversSoleValidStatsBackupAfterFailedRestore) {
  Storage.remove((cachePath + "/stats_v6.bin").c_str());
  fake::add(cachePath + "/stats_v6.bin.bak", "only checkpoint");
  fake::failRenameToPath = cachePath + "/stats_v6.bin.bak";
  ASSERT_FALSE(clearBookCacheDirectoryPreservingStats(cachePath));
  ASSERT_TRUE(Storage.exists((cachePath + ".clear_preserve_stats_v6.bin.bak").c_str()));
  ASSERT_TRUE(Storage.exists((cachePath + ".clear_preserve_stats_pending").c_str()));
  ASSERT_TRUE(clearBookCacheDirectoryPreservingStats(cachePath));
  ASSERT_TRUE(Storage.exists((cachePath + "/stats_v6.bin.bak").c_str()));
  const auto& latest = fake::files.at(cachePath + "/stats_v6.bin.bak")->bytes;
  EXPECT_EQ(std::string(latest.begin(), latest.end()), "only checkpoint");
  EXPECT_FALSE(Storage.exists((cachePath + ".clear_preserve_stats_pending").c_str()));
}

TEST_F(BookCacheUtilsTest, CapacityRefusesCleanupInsteadOfDroppingDeviceHistory) {
  for (int version = 1; version <= 9; ++version)
    for (const char* suffix : {"", ".bak", ".tmp"})
      fake::add(cachePath + "/stats_v" + std::to_string(version) + ".bin" + suffix, "checkpoint");
  EXPECT_FALSE(clearBookCachePreservingUserState("/a.epub"));
  for (int version = 1; version <= 9; ++version)
    for (const char* suffix : {"", ".bak", ".tmp"})
      EXPECT_TRUE(Storage.exists((cachePath + "/stats_v" + std::to_string(version) + ".bin" + suffix).c_str()));
}

TEST_F(BookCacheUtilsTest, SourceReplacementKeepsNewestStatsSlot) {
  seedSyncHistory();
  fake::add(cachePath + "/stats_v6.bin.bak", "newest");
  fake::add("/a.epub", "updated content");
  ASSERT_TRUE(clearBookCachePreservingUserState("/a.epub"));
  ASSERT_TRUE(Storage.exists((cachePath + "/stats_v6.bin.bak").c_str()));
  const auto& latest = fake::files.at(cachePath + "/stats_v6.bin.bak")->bytes;
  EXPECT_EQ(std::string(latest.begin(), latest.end()), "newest");
}

TEST_F(BookCacheUtilsTest, RetryRecoversProgressAfterFailedRestore) {
  fake::failRenameToPath = cachePath + "/progress.bin";
  ASSERT_FALSE(clearBookCachePreservingUserState("/a.epub"));
  ASSERT_TRUE(Storage.exists((cachePath + ".upload_preserve_progress.bin").c_str()));

  ASSERT_TRUE(clearBookCachePreservingUserState("/a.epub"));
  expectUserStateIntact();
  EXPECT_FALSE(Storage.exists((cachePath + ".upload_preserve_progress.bin").c_str()));
}

TEST_F(BookCacheUtilsTest, BookTrackingDefaultsOnAndGlobalOffTakesPrecedence) {
  fake::files.erase(cachePath + "/reading_stats_off");
  EXPECT_TRUE(BookStatsTracking::isEnabled(cachePath));
  SETTINGS.trackReadingStats = 0;
  EXPECT_FALSE(BookStatsTracking::isEnabled(cachePath));
  SETTINGS.trackReadingStats = 1;
  EXPECT_TRUE(BookStatsTracking::isEnabled(cachePath));
}

TEST_F(BookCacheUtilsTest, BookChoiceSurvivesCacheClearAndStatsDeletion) {
  ASSERT_FALSE(BookStatsTracking::isBookEnabled(cachePath));
  ASSERT_TRUE(clearBookCachePreservingUserState("/a.epub"));
  ASSERT_FALSE(BookStatsTracking::isBookEnabled(cachePath));
  ASSERT_TRUE(Storage.remove((cachePath + "/stats_v6.bin").c_str()));
  EXPECT_FALSE(BookStatsTracking::isBookEnabled(cachePath));
  ASSERT_TRUE(BookStatsTracking::setBookEnabled(cachePath, true));
  EXPECT_TRUE(BookStatsTracking::isEnabled(cachePath));
}

TEST_F(BookCacheUtilsTest, FailedBookToggleKeepsPreviousChoice) {
  ASSERT_TRUE(BookStatsTracking::setBookEnabled(cachePath, true));
  fake::failRenameToPath = cachePath + "/reading_stats_off";
  EXPECT_FALSE(BookStatsTracking::setBookEnabled(cachePath, false));
  EXPECT_TRUE(BookStatsTracking::isBookEnabled(cachePath));
  EXPECT_FALSE(Storage.exists((cachePath + "/reading_stats_off.tmp").c_str()));
  ASSERT_TRUE(BookStatsTracking::setBookEnabled(cachePath, false));
  EXPECT_FALSE(BookStatsTracking::isEnabled(cachePath));
}

TEST_F(BookCacheUtilsTest, CacheClearsPreserveSyncMainBackupAndInterruptedWrite) {
  seedSyncHistory();
  const auto main = fake::files.at(cachePath + "/sync.bin")->bytes;
  const auto backup = fake::files.at(cachePath + "/sync.bin.bak")->bytes;
  fake::add(cachePath + "/sync.bin.tmp", "interrupted");
  ASSERT_TRUE(clearBookCachePreservingUserState("/a.epub"));
  EXPECT_EQ(fake::files.at(cachePath + "/sync.bin")->bytes, main);
  EXPECT_EQ(fake::files.at(cachePath + "/sync.bin.bak")->bytes, backup);
  EXPECT_TRUE(Storage.exists((cachePath + "/sync.bin.tmp").c_str()));
  expectSyncHistoryIntact();
  ASSERT_TRUE(clearBookCacheDirectoryPreservingStats(cachePath));
  EXPECT_EQ(fake::files.at(cachePath + "/sync.bin")->bytes, main);
  EXPECT_EQ(fake::files.at(cachePath + "/sync.bin.bak")->bytes, backup);
  EXPECT_TRUE(Storage.exists((cachePath + "/sync.bin.tmp").c_str()));
}

TEST_F(BookCacheUtilsTest, CacheClearKeepsRecoverableSyncBackupWithoutMain) {
  seedSyncHistory();
  ASSERT_TRUE(Storage.remove((cachePath + "/sync.bin").c_str()));
  ASSERT_TRUE(clearBookCachePreservingUserState("/a.epub"));
  EXPECT_TRUE(Storage.exists((cachePath + "/sync.bin.bak").c_str()));
}

TEST_F(BookCacheUtilsTest, RetryRecoversSyncAfterFailedRestore) {
  seedSyncHistory();
  fake::failRenameToPath = cachePath + "/sync.bin";
  ASSERT_FALSE(clearBookCachePreservingUserState("/a.epub"));
  EXPECT_TRUE(Storage.exists((cachePath + ".upload_preserve_sync.bin").c_str()));
  ASSERT_TRUE(clearBookCachePreservingUserState("/a.epub"));
  expectSyncHistoryIntact();
}

// The library index reaches the cache clear through the handler it declares.
TEST_F(BookCacheUtilsTest, LibraryReplacementHandlerKeepsReadingState) {
  seedSyncHistory();
  fake::add("/a.epub", "different length");
  ASSERT_TRUE(library::clearReplacedBookCache("/a.epub"));
  EXPECT_FALSE(Storage.exists((cachePath + "/book.bin").c_str()));
  expectSyncHistoryIntact();
  expectUserStateIntact();
}

TEST_F(BookCacheUtilsTest, FreshUploadDoesNotCreateBookState) {
  fake::reset();
  fake::add("/a.epub", "new book");
  ASSERT_TRUE(clearBookCachePreservingUserState("/a.epub"));
  EXPECT_FALSE(Storage.exists(cachePath.c_str()));
}

TEST_F(BookCacheUtilsTest, NonBookUploadHasNoCacheToRefresh) {
  ASSERT_TRUE(clearBookCachePreservingUserState("/cover.jpg"));
}

TEST_F(BookCacheUtilsTest, MovingNewBytesOntoDeletedPathPreservesDestinationHistory) {
  seedSyncHistory();
  ASSERT_TRUE(Storage.remove("/a.epub"));
  clearBookCache("/a.epub");
  fake::add("/Inbox/a.epub", "bbbb");
  ASSERT_TRUE(Storage.rename("/Inbox/a.epub", "/a.epub"));
  ASSERT_TRUE(clearBookCachePreservingUserState("/a.epub"));
  expectUserStateIntact();
  expectSyncHistoryIntact();
}

}  // namespace

TEST_F(BookCacheUtilsTest, CacheCleanupKeepsEveryDeviceStatsFileAndLegacyOrigin) {
  for (const char* name : {"stats_v6_crossink-000102030405.bin", "stats_v6_crossink-000102030405.bin.bak",
                           "stats_v6_crossink-000102030406.bin", "stats_origin.bin"}) {
    fake::add(cachePath + "/" + name, "history");
  }
  ASSERT_TRUE(clearBookCachePreservingUserState("/a.epub"));
  for (const char* name : {"stats_v6_crossink-000102030405.bin", "stats_v6_crossink-000102030405.bin.bak",
                           "stats_v6_crossink-000102030406.bin", "stats_origin.bin"}) {
    EXPECT_TRUE(Storage.exists((cachePath + "/" + name).c_str()));
  }
}
