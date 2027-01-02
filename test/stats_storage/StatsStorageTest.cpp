#include <HalStorage.h>
#include <esp_mac.h>
#include <gtest/gtest.h>

#include "BookReadingStats.h"
#include "DailyReadingStats.h"
#include "FinishedBooks.h"
#include "GlobalReadingStats.h"
#include "StatsBackup.h"
#include "TwoSlotFile.h"
#include "sync/SyncFiles.h"
#include "util/StatsStorage.h"

void resetStatsStorageForTest();
void resetGlobalReadingStatsForTest();
namespace DailyReadingStats {
void resetForTest();
}

namespace {
constexpr const char* CACHE = "/.orbitink/epub_book";
constexpr const char* LEGACY_BOOK = "/.orbitink/epub_book/stats_v6.bin";
constexpr const char* ROOT_OWNER = "/.orbitink/stats_origin.bin";

void switchReader(uint8_t device) {
  testMac[5] = device;
  failMac = false;
  resetStatsStorageForTest();
  resetGlobalReadingStatsForTest();
  DailyReadingStats::resetForTest();
}
void writeBytes(const std::string& path, const std::vector<uint8_t>& bytes) {
  FsFile file;
  ASSERT_TRUE(Storage.openFileForWrite("TEST", path, file));
  ASSERT_EQ(file.write(bytes.data(), bytes.size()), bytes.size());
  ASSERT_TRUE(file.close());
}
void legacyBook(uint32_t seconds) {
  std::vector<uint8_t> bytes(75);
  bytes[0] = 6;
  for (size_t i = 0; i < 4; ++i) bytes[3 + i] = seconds >> (i * 8);
  writeBytes(LEGACY_BOOK, bytes);
}
uint32_t dailySeconds(uint32_t day) {
  uint32_t seconds = 0;
  EXPECT_TRUE(DailyReadingStats::secondsFor(day, seconds));
  return seconds;
}
bool dailyCounterId(StatsCounterId& id) {
  return StatsStorage::directoryCounterId(StatsStorage::localPath(DailyReadingStats::DIRECTORY, true), id);
}
}  // namespace
class StatsStorageTest : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    switchReader(5);
    ASSERT_TRUE(Storage.mkdir(CACHE));
  }
};

TEST_F(StatsStorageTest, CorruptGlobalSlotsCannotBecomeANewSavedHistoryOrBackup) {
  auto history = GlobalReadingStats::load();
  history.totalReadingSeconds = 97000;
  ASSERT_TRUE(history.save());
  history.totalReadingSeconds += 60;
  ASSERT_TRUE(history.save());
  const auto path = StatsStorage::localPath("/.orbitink/global_stats.bin");
  for (const auto& slot : {path, path + ".bak"}) Storage.files.at(slot)->bytes.back() ^= 1;
  const auto original = Storage.files.at(path)->bytes;
  const auto previous = Storage.files.at(path + ".bak")->bytes;
  auto unreadable = GlobalReadingStats::load();
  EXPECT_TRUE(GlobalReadingStats::recoveryRequired());
  EXPECT_EQ(unreadable.counterId.bytes, StatsCounterId{}.bytes);
  unreadable.totalReadingSeconds = 60;
  EXPECT_FALSE(unreadable.save());
  EXPECT_FALSE(backupGlobalStats(false));
  EXPECT_FALSE(GlobalReadingStats::loadForUpload(unreadable));
  EXPECT_EQ(Storage.files.at(path)->bytes, original);
  EXPECT_EQ(Storage.files.at(path + ".bak")->bytes, previous);
}

TEST_F(StatsStorageTest, AnEmptiedCardHasNothingToBackUp) {
  // A4 log, 1.1.0-rc.1: the sleep that followed emptying the card reported a failed backup.
  EXPECT_FALSE(GlobalReadingStats::existsOnCard());
  EXPECT_TRUE(backupGlobalStats(false));
  EXPECT_FALSE(backupGlobalStats(true));  // asked for by hand: there is nothing to save
}

TEST_F(StatsStorageTest, ReadOpenFailurePreservesTheExistingHistory) {
  auto history = GlobalReadingStats::load();
  history.totalReadingSeconds = 97000;
  ASSERT_TRUE(history.save());
  const auto path = StatsStorage::localPath("/.orbitink/global_stats.bin");
  const auto bytes = Storage.files.at(path)->bytes;
  faults.failReadPath = path;
  auto unreadable = GlobalReadingStats::load();
  EXPECT_TRUE(GlobalReadingStats::recoveryRequired());
  faults.failReadPath.clear();
  EXPECT_FALSE(unreadable.save());
  EXPECT_EQ(Storage.files.at(path)->bytes, bytes);
}

TEST_F(StatsStorageTest, FailedDirectoryReadIsNotTreatedAsANewHistory) {
  ASSERT_FALSE(StatsStorage::localPath("/.orbitink/global_stats.bin").empty());
  faults.failScan = true;
  auto unknown = GlobalReadingStats::load();
  EXPECT_TRUE(GlobalReadingStats::recoveryRequired());
  EXPECT_EQ(unknown.counterId.bytes, StatsCounterId{}.bytes);
  faults.failScan = false;
  EXPECT_FALSE(unknown.save());
}

TEST_F(StatsStorageTest, DatedBackupHasAChecksumAndRecoversTheOriginalCounterIdentity) {
  auto history = GlobalReadingStats::load();
  history.totalReadingSeconds = 97000;
  ASSERT_TRUE(history.save());
  char name[64];
  ASSERT_TRUE(backupGlobalStats(false, name, sizeof(name)));
  const auto backup = std::string("/.orbitink/stats-backup/") + name;
  ASSERT_EQ(Storage.files.at(backup)->bytes.size(), 183u);
  GlobalReadingStats snapshot;
  ASSERT_TRUE(GlobalReadingStats::readBackup(backup.c_str(), snapshot));
  EXPECT_EQ(snapshot.counterId.bytes, history.counterId.bytes);
  const auto path = StatsStorage::localPath("/.orbitink/global_stats.bin");
  Storage.files.at(path)->bytes.back() ^= 1;
  const auto damaged = Storage.files.at(path)->bytes;
  GlobalReadingStats::load();
  ASSERT_TRUE(GlobalReadingStats::recoveryRequired());
  ASSERT_TRUE(GlobalReadingStats::restoreBackup(backup.c_str()));
  EXPECT_FALSE(GlobalReadingStats::recoveryRequired());
  EXPECT_EQ(GlobalReadingStats::load().totalReadingSeconds, 97000u);
  EXPECT_EQ(GlobalReadingStats::load().counterId.bytes, history.counterId.bytes);
  EXPECT_EQ(Storage.files.at(path + ".damaged.0")->bytes, damaged);
  EXPECT_EQ(GlobalReadingStats::localResetRevision(), 1u);
}

TEST_F(StatsStorageTest, InterruptedBackupUpdatesRetainThePreviousCompleteSnapshot) {
  auto history = GlobalReadingStats::load();
  history.totalReadingSeconds = 97000;
  ASSERT_TRUE(history.save());
  char name[64];
  ASSERT_TRUE(backupGlobalStats(false, name, sizeof(name)));
  const auto backup = std::string("/.orbitink/stats-backup/") + name;
  history.totalReadingSeconds += 60;
  ASSERT_TRUE(history.save());
  for (int cut = 0; cut < 183; ++cut) {
    faults.bytesUntilFailure = cut;
    EXPECT_FALSE(backupGlobalStats(false)) << "byte " << cut;
    faults.bytesUntilFailure = -1;
    GlobalReadingStats snapshot;
    ASSERT_TRUE(GlobalReadingStats::readBackup(backup.c_str(), snapshot)) << "byte " << cut;
    EXPECT_EQ(snapshot.totalReadingSeconds, 97000u) << "byte " << cut;
    EXPECT_EQ(snapshot.counterId.bytes, history.counterId.bytes);
  }
  ASSERT_TRUE(backupGlobalStats(false));
  GlobalReadingStats snapshot;
  ASSERT_TRUE(GlobalReadingStats::readBackup(backup.c_str(), snapshot));
  EXPECT_EQ(snapshot.totalReadingSeconds, 97060u);
}

TEST_F(StatsStorageTest, InterruptedExplicitRestoreCannotAppearAsFirstUseAfterRestart) {
  auto history = GlobalReadingStats::load();
  history.totalReadingSeconds = 97000;
  ASSERT_TRUE(history.save());
  char name[64];
  ASSERT_TRUE(backupGlobalStats(false, name, sizeof(name)));
  const auto backup = std::string("/.orbitink/stats-backup/") + name;
  const auto path = StatsStorage::localPath("/.orbitink/global_stats.bin");
  Storage.files.at(path)->bytes.back() ^= 1;
  GlobalReadingStats::load();
  faults.failRenameFrom = path;
  EXPECT_FALSE(GlobalReadingStats::restoreBackup(backup.c_str()));
  switchReader(5);  // boot after the failed recovery
  auto unreadable = GlobalReadingStats::load();
  EXPECT_TRUE(GlobalReadingStats::recoveryRequired());
  EXPECT_FALSE(unreadable.save());
  ASSERT_TRUE(GlobalReadingStats::restoreBackup(backup.c_str()));
  EXPECT_EQ(GlobalReadingStats::load().totalReadingSeconds, 97000u);
}

TEST_F(StatsStorageTest, LegacyRawBackupsRemainReadableForExplicitRecovery) {
  std::vector<uint8_t> raw(159);
  raw[0] = 3;
  progress_record::writeU32(raw.data() + 5, 97000);
  const char* path = "/.orbitink/stats-backup/stats_2026-09-01.bin";
  ASSERT_TRUE(Storage.mkdir("/.orbitink/stats-backup"));
  writeBytes(path, raw);
  GlobalReadingStats snapshot;
  ASSERT_TRUE(GlobalReadingStats::readBackup(path, snapshot));
  EXPECT_EQ(snapshot.totalReadingSeconds, 97000u);
  EXPECT_EQ(snapshot.counterId.bytes, StatsCounterId{}.bytes);
  char name[64];
  ASSERT_TRUE(findLatestStatsBackup(name, sizeof(name)));
  EXPECT_STREQ(name, "stats_2026-09-01.bin");
}

TEST_F(StatsStorageTest, RecoverySelectionOrdersClocklessSequenceNumbersNumerically) {
  ASSERT_TRUE(Storage.mkdir("/.orbitink/stats-backup"));
  std::vector<uint8_t> raw(159);
  raw[0] = 3;
  writeBytes("/.orbitink/stats-backup/stats_backup_999.bin", raw);
  writeBytes("/.orbitink/stats-backup/stats_backup_1000.bin", raw);
  char name[64];
  ASSERT_TRUE(findLatestStatsBackup(name, sizeof(name)));
  EXPECT_STREQ(name, "stats_backup_1000.bin");
  writeBytes("/.orbitink/stats-backup/stats_2026-11-13.bin", raw);
  ASSERT_TRUE(findLatestStatsBackup(name, sizeof(name)));
  EXPECT_STREQ(name, "stats_2026-11-13.bin");
}

TEST_F(StatsStorageTest, RecoverySelectionIncludesASoleSurvivingBackupSlot) {
  ASSERT_TRUE(Storage.mkdir("/.orbitink/stats-backup"));
  std::vector<uint8_t> raw(159);
  raw[0] = 3;
  writeBytes("/.orbitink/stats-backup/stats_2026-11-13.bin.bak", raw);
  char name[64];
  ASSERT_TRUE(findLatestStatsBackup(name, sizeof(name)));
  EXPECT_STREQ(name, "stats_2026-11-13.bin");
}

TEST_F(StatsStorageTest, PowerLossAfterArchivingHistoryKeepsRecoveryProtectionAcrossBoots) {
  auto history = GlobalReadingStats::load();
  history.totalReadingSeconds = 97000;
  ASSERT_TRUE(history.save());
  char name[64];
  ASSERT_TRUE(backupGlobalStats(false, name, sizeof(name)));
  const auto backup = std::string("/.orbitink/stats-backup/") + name;
  const auto path = StatsStorage::localPath("/.orbitink/global_stats.bin");
  Storage.files.at(path)->bytes.back() ^= 1;
  GlobalReadingStats::load();
  faults.bytesUntilFailure = 1;  // marker persists, restored stats cannot be written
  EXPECT_FALSE(GlobalReadingStats::restoreBackup(backup.c_str()));
  EXPECT_TRUE(Storage.exists((path + ".damaged.0").c_str()));
  faults.bytesUntilFailure = -1;
  switchReader(5);
  auto interrupted = GlobalReadingStats::load();
  EXPECT_TRUE(GlobalReadingStats::recoveryRequired());
  EXPECT_FALSE(interrupted.save());
  ASSERT_TRUE(GlobalReadingStats::restoreBackup(backup.c_str()));
  EXPECT_EQ(GlobalReadingStats::load().counterId.bytes, history.counterId.bytes);
  EXPECT_EQ(GlobalReadingStats::load().totalReadingSeconds, 97000u);
}

TEST_F(StatsStorageTest, CopiedBookStartsSeparateCountersAndSourceResumes) {
  BookReadingStats a;
  a.totalReadingSeconds = 3600;
  a.isCompleted = true;
  ASSERT_TRUE(a.save(CACHE));
  switchReader(6);
  BookReadingStats b;
  EXPECT_FALSE(BookReadingStats::loadForUpload(CACHE, b));
  EXPECT_EQ(b.totalReadingSeconds, 0u);
  EXPECT_FALSE(BookReadingStats::peekCompleted(CACHE));
  b.totalReadingSeconds = 60;
  ASSERT_TRUE(b.save(CACHE));
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 60u);
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 3600u);
  EXPECT_TRUE(BookReadingStats::peekCompleted(CACHE));
}
TEST_F(StatsStorageTest, BookFolderCopiedWithoutRootMarkerRetainsItsOrigin) {
  BookReadingStats a;
  a.totalReadingSeconds = 3600;
  ASSERT_TRUE(a.save(CACHE));
  ASSERT_TRUE(Storage.remove(ROOT_OWNER));
  switchReader(6);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 0u);
  a.totalReadingSeconds = 60;
  ASSERT_TRUE(a.save(CACHE));
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 3600u);
}
TEST_F(StatsStorageTest, LegacyStatsAreClaimedOnceAndNotReclaimedOnAnotherReader) {
  legacyBook(3600);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 3600u);
  EXPECT_FALSE(Storage.exists(LEGACY_BOOK));
  switchReader(6);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 0u);
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 3600u);
}
TEST_F(StatsStorageTest, RootClaimProtectsPreviouslyUnopenedLegacyBooks) {
  ASSERT_FALSE(StatsStorage::localPath("/.orbitink/global_stats.bin").empty());
  legacyBook(3600);
  switchReader(6);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 0u);
  EXPECT_TRUE(Storage.exists(LEGACY_BOOK));
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 3600u);
}
TEST_F(StatsStorageTest, ReadOnlyCompletionDoesNotWriteOrMigrate) {
  legacyBook(3600);
  const auto writes = faults.writes;
  EXPECT_FALSE(BookReadingStats::peekCompleted(CACHE));
  EXPECT_EQ(faults.writes, writes);
  EXPECT_TRUE(Storage.exists(LEGACY_BOOK));
  EXPECT_FALSE(Storage.exists(ROOT_OWNER));
}
TEST_F(StatsStorageTest, CompletionSkipsAbsentStatsAndFindsOlderFilesOnTheirOwningReader) {
  ASSERT_FALSE(StatsStorage::localPath("/.orbitink/global_stats.bin").empty());
  writeBytes(std::string(CACHE) + "/progress.bin", {1});
  faults = {};
  EXPECT_FALSE(BookReadingStats::peekCompleted(CACHE));
  EXPECT_LE(faults.existsChecks, 7u);
  EXPECT_EQ(faults.readOpens, 1u);  // Card origin for the current format.
  EXPECT_EQ(faults.directoryOpens, 1u);
  EXPECT_EQ(faults.directorySteps, 2u);
  legacyBook(3600);
  Storage.files.at(LEGACY_BOOK)->bytes[11] = 1;
  faults = {};
  EXPECT_TRUE(BookReadingStats::peekCompleted(CACHE));
  EXPECT_LE(faults.existsChecks, 16u);
  EXPECT_EQ(faults.readOpens, 3u);  // Two origin checks and the legacy payload.
  EXPECT_EQ(faults.directoryOpens, 1u);
  EXPECT_EQ(faults.directorySteps, 3u);
  EXPECT_EQ(faults.writes, 0u);
  switchReader(6);
  EXPECT_FALSE(BookReadingStats::peekCompleted(CACHE));
  EXPECT_TRUE(Storage.exists(LEGACY_BOOK));
}

TEST_F(StatsStorageTest, CurrentCompletionUsesNewestSlotWithoutWalkingImageFiles) {
  for (int i = 0; i < 40; ++i) writeBytes(std::string(CACHE) + "/image_" + std::to_string(i), {0});
  BookReadingStats book;
  ASSERT_TRUE(book.save(CACHE));
  book.isCompleted = true;
  ASSERT_TRUE(book.save(CACHE));
  faults = {};
  EXPECT_TRUE(BookReadingStats::peekCompleted(CACHE));
  EXPECT_EQ(faults.directoryOpens, 0u);
  EXPECT_EQ(faults.directorySteps, 0u);
  EXPECT_LE(faults.existsChecks, 7u);
  EXPECT_LE(faults.readOpens, 3u);
  EXPECT_EQ(faults.writes, 0u);
}

TEST_F(StatsStorageTest, CompletionFallsBackWhenDirectoryWalkIsIncomplete) {
  legacyBook(3600);
  Storage.files.at(LEGACY_BOOK)->bytes[11] = 1;
  faults.failScan = true;
  EXPECT_TRUE(BookReadingStats::peekCompleted(CACHE));
  faults.failScan = false;
  for (int i = 0; i < 40; ++i) writeBytes(std::string(CACHE) + "/image_" + std::to_string(i), {0});
  faults = {};
  EXPECT_TRUE(BookReadingStats::peekCompleted(CACHE));
  EXPECT_LE(faults.directorySteps, 32u);
  EXPECT_EQ(faults.writes, 0u);
}

TEST_F(StatsStorageTest, CompletionUsesLegacyRecoveryWithoutMixingReadersOrWriting) {
  legacyBook(3600);
  Storage.files.at(LEGACY_BOOK)->bytes[11] = 1;
  ASSERT_FALSE(StatsStorage::localPath("/.orbitink/global_stats.bin").empty());
  ASSERT_TRUE(Storage.rename(LEGACY_BOOK, (std::string(LEGACY_BOOK) + ".bak").c_str()));
  writeBytes(std::string(LEGACY_BOOK) + ".tmp", {6});
  EXPECT_TRUE(BookReadingStats::peekCompleted(CACHE));
  switchReader(6);
  EXPECT_FALSE(BookReadingStats::peekCompleted(CACHE));
  BookReadingStats own;
  ASSERT_TRUE(own.save(CACHE));
  switchReader(5);
  EXPECT_TRUE(BookReadingStats::peekCompleted(CACHE));
  EXPECT_TRUE(Storage.exists((std::string(LEGACY_BOOK) + ".tmp").c_str()));
  EXPECT_FALSE(Storage.exists(LEGACY_BOOK));
}

// The real name decoding behind the completion check (L1 STATS-t): other test
// targets stub bookFiles() to report every slot.
TEST_F(StatsStorageTest, BookFilesDecodesEveryStatsNameOfTheBookFolder) {
  const std::string dir = CACHE;
  for (const char* name : {"stats.bin", "STATS_V4.BIN.bak", "stats_v5_crossink-0a0b0c0d0e0f.bin",
                           "stats_v6_crossink-0a0b0c0d0e0f.bin.tmp", "stats_v6.bin.tmp", "stats_v0.bin", "stats_v8.bin",
                           "stats_vx.bin", "statsx.bin", "stats_v5.bin.old", "progress.bin", "section_3.bin"})
    writeBytes(dir + "/" + name, {0});
  auto files = StatsStorage::bookFiles(dir);
  using F = StatsStorage::BookFiles;
  EXPECT_EQ(files.slots[0], F::Primary);
  EXPECT_EQ(files.slots[1], 0);
  EXPECT_EQ(files.slots[2], 0);
  EXPECT_EQ(files.slots[3], 0);
  EXPECT_EQ(files.slots[4], F::Backup);
  EXPECT_EQ(files.slots[5], F::Primary);
  EXPECT_EQ(files.slots[6], F::Temp);
  EXPECT_EQ(files.slots[7], 0);

  // More than 32 entries: the bounded walk cannot tell, so every slot is probed.
  for (int i = 0; i < 25; ++i) writeBytes(dir + "/image_" + std::to_string(i) + ".bmp", {0});
  files = StatsStorage::bookFiles(dir);
  for (const uint8_t slot : files.slots) EXPECT_EQ(slot, F::All);

  // A missing folder is not "no stats" either.
  files = StatsStorage::bookFiles("/.orbitink/epub_absent");
  for (const uint8_t slot : files.slots) EXPECT_EQ(slot, F::All);
}

TEST_F(StatsStorageTest, VersionFourStatsAreFoundByTheWalkAndReadBack) {
  const std::string v4 = std::string(CACHE) + "/stats_v4.bin";
  std::vector<uint8_t> bytes(69);
  bytes[0] = 4;
  for (size_t i = 0; i < 4; ++i) bytes[3 + i] = uint32_t(5400) >> (i * 8);
  bytes[11] = 1;
  writeBytes(v4, bytes);
  writeBytes(std::string(CACHE) + "/progress.bin", {1});
  EXPECT_EQ(StatsStorage::bookFiles(CACHE).slots[4], StatsStorage::BookFiles::Primary);
  faults = {};
  EXPECT_TRUE(BookReadingStats::peekCompleted(CACHE));
  EXPECT_EQ(faults.directoryOpens, 1u);
  EXPECT_EQ(faults.writes, 0u);
  const BookReadingStats loaded = BookReadingStats::load(CACHE);
  EXPECT_EQ(loaded.totalReadingSeconds, 5400u);
  EXPECT_TRUE(loaded.isCompleted);
}

TEST_F(StatsStorageTest, DailyHistoryIsDeviceLocal) {
  const uint32_t day = readingStatsDayIndex({2026, 11, 1});
  ASSERT_TRUE(DailyReadingStats::record(day, 3600));
  ASSERT_TRUE(DailyReadingStats::flush());
  switchReader(6);
  EXPECT_EQ(dailySeconds(day), 0u);
  ASSERT_TRUE(DailyReadingStats::record(day, 60));
  ASSERT_TRUE(DailyReadingStats::flush());
  EXPECT_EQ(dailySeconds(day), 60u);
  switchReader(5);
  EXPECT_EQ(dailySeconds(day), 3600u);
}
TEST_F(StatsStorageTest, GlobalMigrationRetainsBothSlotsAndInterruptedSaves) {
  for (const char* suffix : {"", ".bak", ".tmp"})
    writeBytes(std::string("/.orbitink/global_stats.bin") + suffix, {1, 2, 3});
  const auto path = StatsStorage::localPath("/.orbitink/global_stats.bin");
  ASSERT_FALSE(path.empty());
  for (const char* suffix : {"", ".bak", ".tmp"}) {
    EXPECT_TRUE(Storage.exists((path + suffix).c_str()));
    EXPECT_FALSE(Storage.exists((std::string("/.orbitink/global_stats.bin") + suffix).c_str()));
  }
  switchReader(6);
  EXPECT_NE(StatsStorage::localPath("/.orbitink/global_stats.bin"), path);
}
TEST_F(StatsStorageTest, InterruptedMigrationCannotOverwriteRecoveredHistory) {
  legacyBook(3600);
  faults.failRenameFrom = LEGACY_BOOK;
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 0u);
  BookReadingStats empty;
  EXPECT_FALSE(empty.save(CACHE));
  EXPECT_TRUE(Storage.exists(LEGACY_BOOK));
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 3600u);
}
TEST_F(StatsStorageTest, FailedClaimDoesNotMoveOrOverwriteHistory) {
  legacyBook(3600);
  faults.failOpenWrite = true;
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 0u);
  EXPECT_TRUE(Storage.exists(LEGACY_BOOK));
  faults.failOpenWrite = false;
  EXPECT_FALSE(BookReadingStats{}.save(CACHE));
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 3600u);
}
TEST_F(StatsStorageTest, CorruptOwnershipFailsClosed) {
  legacyBook(3600);
  writeBytes(ROOT_OWNER, {1, 2, 3});
  EXPECT_TRUE(StatsStorage::localPath("/.orbitink/global_stats.bin").empty());
  EXPECT_FALSE(BookReadingStats{}.save(CACHE));
  EXPECT_TRUE(Storage.exists(LEGACY_BOOK));
}
TEST_F(StatsStorageTest, IdentityFailureNeverUsesGenericStats) {
  legacyBook(3600);
  failMac = true;
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 0u);
  EXPECT_FALSE(BookReadingStats{}.save(CACHE));
  EXPECT_TRUE(Storage.exists(LEGACY_BOOK));
}
TEST_F(StatsStorageTest, ResetBookStatsPreservesOtherReadersHistory) {
  BookReadingStats a;
  a.totalReadingSeconds = 3600;
  ASSERT_TRUE(a.save(CACHE));
  switchReader(6);
  a.totalReadingSeconds = 60;
  ASSERT_TRUE(a.save(CACHE));
  ASSERT_TRUE(BookReadingStats::remove(CACHE));
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 0u);
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 3600u);
}
TEST_F(StatsStorageTest, LifetimeTotalsUseOnlyTheCurrentReaderAndResetIsScoped) {
  GlobalReadingStats a;
  a.totalReadingSeconds = 3600;
  a.totalSessions = 10;
  ASSERT_TRUE(a.save());
  switchReader(6);
  GlobalReadingStats b;
  EXPECT_FALSE(GlobalReadingStats::loadForUpload(b));
  EXPECT_EQ(GlobalReadingStats::load().totalReadingSeconds, 0u);
  b.totalReadingSeconds = 60;
  b.totalSessions = 1;
  ASSERT_TRUE(b.save());
  ASSERT_TRUE(GlobalReadingStats::loadForUpload(b));
  EXPECT_EQ(b.totalReadingSeconds, 60u);
  ASSERT_TRUE(GlobalReadingStats::resetLocal());
  EXPECT_EQ(GlobalReadingStats::load().totalReadingSeconds, 0u);
  switchReader(5);
  ASSERT_TRUE(GlobalReadingStats::loadForUpload(a));
  EXPECT_EQ(a.totalReadingSeconds, 3600u);
  EXPECT_EQ(a.totalSessions, 10u);
}

TEST_F(StatsStorageTest, ReadOnlyCompletionDoesNotPromoteAnInterruptedOriginClaim) {
  ASSERT_FALSE(StatsStorage::localPath("/.orbitink/global_stats.bin").empty());
  ASSERT_TRUE(Storage.rename(ROOT_OWNER, "/.orbitink/stats_origin.bin.tmp"));
  legacyBook(3600);
  const auto writes = faults.writes;
  EXPECT_FALSE(BookReadingStats::peekCompleted(CACHE));
  EXPECT_EQ(faults.writes, writes);
  EXPECT_FALSE(Storage.exists(ROOT_OWNER));
  EXPECT_TRUE(Storage.exists("/.orbitink/stats_origin.bin.tmp"));
  EXPECT_TRUE(Storage.exists(LEGACY_BOOK));
}

TEST_F(StatsStorageTest, TornInitialRootClaimRetriesWithoutLosingLegacyStats) {
  legacyBook(3600);
  writeBytes("/.orbitink/stats_origin.bin.tmp", {1, 2, 3});
  const auto writes = faults.writes;
  EXPECT_FALSE(BookReadingStats::peekCompleted(CACHE));
  EXPECT_EQ(faults.writes, writes);
  EXPECT_TRUE(Storage.exists("/.orbitink/stats_origin.bin.tmp"));
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 3600u);
  EXPECT_TRUE(Storage.exists(ROOT_OWNER));
  EXPECT_FALSE(Storage.exists("/.orbitink/stats_origin.bin.tmp"));
}
TEST_F(StatsStorageTest, TornInitialBookClaimRetriesUsingTheCardOrigin) {
  ASSERT_FALSE(StatsStorage::localPath("/.orbitink/global_stats.bin").empty());
  legacyBook(3600);
  writeBytes(std::string(CACHE) + "/stats_origin.bin.tmp", {1, 2, 3});
  switchReader(6);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 0u);
  EXPECT_TRUE(Storage.exists(LEGACY_BOOK));
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 3600u);
}
TEST_F(StatsStorageTest, UnreadableInitialClaimIsRetainedRatherThanTreatedAsTorn) {
  legacyBook(3600);
  const std::string temporary = "/.orbitink/stats_origin.bin.tmp";
  writeBytes(temporary, {1, 2, 3});
  faults.failReadPath = temporary;
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 0u);
  EXPECT_TRUE(Storage.exists(temporary.c_str()));
  EXPECT_TRUE(Storage.exists(LEGACY_BOOK));
  faults.failReadPath.clear();
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 3600u);
}

TEST_F(StatsStorageTest, EmptyInitialClaimCanRetryAfterPowerLossBeforeTheFirstByte) {
  legacyBook(3600);
  writeBytes("/.orbitink/stats_origin.bin.tmp", {});
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 3600u);
}
TEST_F(StatsStorageTest, UnsupportedCompleteTemporaryClaimIsNeverReplaced) {
  ASSERT_FALSE(StatsStorage::localPath("/.orbitink/global_stats.bin").empty());
  auto bytes = Storage.files.at(ROOT_OWNER)->bytes;
  bytes[0] = 2;
  const uint32_t crc = SyncFiles::crc(bytes.data(), 33, 0);
  for (size_t i = 0; i < 4; ++i) bytes[33 + i] = crc >> (8 * i);
  ASSERT_TRUE(Storage.remove(ROOT_OWNER));
  writeBytes("/.orbitink/stats_origin.bin.tmp", bytes);
  legacyBook(3600);
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 0u);
  EXPECT_TRUE(Storage.exists(LEGACY_BOOK));
  EXPECT_EQ(Storage.files.at("/.orbitink/stats_origin.bin.tmp")->bytes, bytes);
  EXPECT_FALSE(Storage.exists(ROOT_OWNER));
}

TEST_F(StatsStorageTest, LegacyBookRecreatedByOlderFirmwareKeepsLocalHistoryWritable) {
  BookReadingStats saved;
  saved.totalReadingSeconds = 565;
  saved.startDate = {2026, 11, 5};
  saved.avgSecondsPerForwardPage = 30;
  saved.paceSampleCount = 18;
  ASSERT_TRUE(saved.save(CACHE));
  legacyBook(95);
  const auto legacy = Storage.files.at(LEGACY_BOOK)->bytes;
  switchReader(5);
  auto loaded = BookReadingStats::load(CACHE);
  ASSERT_EQ(loaded.totalReadingSeconds, 565u);
  EXPECT_EQ(loaded.startDate.year, 2026);
  EXPECT_EQ(loaded.paceSampleCount, 18u);
  loaded.totalReadingSeconds += 120;
  ASSERT_TRUE(loaded.save(CACHE));
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 685u);
  EXPECT_EQ(Storage.files.at(LEGACY_BOOK)->bytes, legacy);
}

TEST_F(StatsStorageTest, LegacyGlobalCollisionDoesNotDisableBookStats) {
  GlobalReadingStats global;
  global.totalReadingSeconds = 3600;
  ASSERT_TRUE(global.save());
  BookReadingStats book;
  book.totalReadingSeconds = 565;
  ASSERT_TRUE(book.save(CACHE));
  writeBytes("/.orbitink/global_stats.bin", {1, 2, 3});
  switchReader(5);
  ASSERT_TRUE(GlobalReadingStats::loadForUpload(global));
  EXPECT_EQ(global.totalReadingSeconds, 3600u);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 565u);
  global.totalReadingSeconds += 60;
  EXPECT_TRUE(global.save());
}

TEST_F(StatsStorageTest, ExistingLocalRecoverySlotKeepsLegacySlotsSeparate) {
  for (const char* suffix : {"", ".bak", ".tmp"}) {
    Storage.reset();
    switchReader(5);
    const auto local = StatsStorage::localPath(LEGACY_BOOK);
    writeBytes(local + suffix, {6, 7, 8});
    legacyBook(95);
    writeBytes(std::string(LEGACY_BOOK) + ".bak", {1, 2, 3});
    writeBytes(std::string(LEGACY_BOOK) + ".tmp", {4, 5, 6});
    EXPECT_EQ(StatsStorage::localPath(LEGACY_BOOK), local);
    EXPECT_EQ(StatsStorage::localPath(LEGACY_BOOK, false, true), local);
    EXPECT_TRUE(Storage.exists(LEGACY_BOOK));
    EXPECT_TRUE(Storage.exists((std::string(LEGACY_BOOK) + ".bak").c_str()));
    EXPECT_TRUE(Storage.exists((std::string(LEGACY_BOOK) + ".tmp").c_str()));
  }
}

TEST_F(StatsStorageTest, RecreatedLegacyDailyDirectoryDoesNotBlockLocalWrites) {
  const uint32_t day = readingStatsDayIndex({2026, 11, 1});
  ASSERT_TRUE(DailyReadingStats::record(day, 3600));
  ASSERT_TRUE(DailyReadingStats::flush());
  ASSERT_TRUE(Storage.mkdir("/.orbitink/daily_reading"));
  switchReader(5);
  ASSERT_TRUE(DailyReadingStats::record(day, 60));
  ASSERT_TRUE(DailyReadingStats::flush());
  EXPECT_EQ(dailySeconds(day), 3660u);
  EXPECT_TRUE(Storage.exists("/.orbitink/daily_reading"));
}

TEST_F(StatsStorageTest, InterruptedMigrationStillRecoversTheNewerLegacyBackup) {
  BookReadingStats book;
  book.totalReadingSeconds = 100;
  ASSERT_TRUE(book.save(CACHE));
  book.totalReadingSeconds = 200;
  book.isCompleted = true;
  ASSERT_TRUE(book.save(CACHE));
  const std::string generic = std::string(CACHE) + "/stats_v7.bin";
  const auto local = StatsStorage::localPath(generic);
  ASSERT_TRUE(Storage.rename(local.c_str(), generic.c_str()));
  ASSERT_TRUE(Storage.rename((local + ".bak").c_str(), (generic + ".bak").c_str()));
  faults.failRenameFrom = generic + ".bak";
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 0u);
  EXPECT_TRUE(Storage.exists(local.c_str()));
  EXPECT_TRUE(Storage.exists((generic + ".bak").c_str()));
  switchReader(6);
  EXPECT_FALSE(BookReadingStats::peekCompleted(CACHE));
  switchReader(5);
  EXPECT_TRUE(BookReadingStats::peekCompleted(CACHE));
  EXPECT_TRUE(Storage.exists((generic + ".bak").c_str()));
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 200u);
  EXPECT_FALSE(Storage.exists((generic + ".bak").c_str()));
}

TEST_F(StatsStorageTest, ResetCannotRevivePreservedLegacyStatsOrEraseAnotherReader) {
  BookReadingStats book;
  book.totalReadingSeconds = 565;
  ASSERT_TRUE(book.save(CACHE));
  const auto generic = std::string(CACHE) + "/stats_v7.bin";
  auto recreated = std::vector<uint8_t>(91);
  recreated[0] = 7;
  recreated[3] = 95;
  writeBytes(generic, recreated);
  switchReader(6);
  book.totalReadingSeconds = 60;
  ASSERT_TRUE(book.save(CACHE));
  switchReader(5);
  ASSERT_TRUE(BookReadingStats::remove(CACHE));
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 0u);
  EXPECT_TRUE(Storage.exists(generic.c_str()));
  switchReader(6);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 60u);
}

TEST_F(StatsStorageTest, FailedResetWriteKeepsNewestHistoryWithLegacyCollision) {
  BookReadingStats book;
  book.totalReadingSeconds = 565;
  ASSERT_TRUE(book.save(CACHE));
  legacyBook(95);
  faults.bytesUntilFailure = 0;
  EXPECT_FALSE(BookReadingStats::remove(CACHE));
  faults.bytesUntilFailure = -1;
  switchReader(5);
  EXPECT_EQ(BookReadingStats::load(CACHE).totalReadingSeconds, 565u);
}

TEST_F(StatsStorageTest, FreshCountersKeepTheirIdsAcrossCheckpointsAndRestoredCards) {
  auto global = GlobalReadingStats::load();
  auto book = BookReadingStats::load(CACHE);
  EXPECT_NE(global.counterId.bytes, StatsCounterId{}.bytes);
  EXPECT_NE(book.counterId.bytes, global.counterId.bytes);
  global.totalReadingSeconds = book.totalReadingSeconds = 3600;
  ASSERT_TRUE(global.save());
  ASSERT_TRUE(book.save(CACHE));
  std::map<std::string, HostFileData> backup;
  for (const auto& [path, data] : Storage.files) backup.emplace(path, *data);
  const auto globalId = global.counterId.bytes;
  const auto bookId = book.counterId.bytes;
  switchReader(5);  // reboot
  EXPECT_EQ(GlobalReadingStats::load().counterId.bytes, globalId);
  EXPECT_EQ(BookReadingStats::load(CACHE).counterId.bytes, bookId);
  ASSERT_TRUE(GlobalReadingStats::resetLocal());
  ASSERT_TRUE(BookReadingStats::remove(CACHE));
  EXPECT_NE(GlobalReadingStats::load().counterId.bytes, globalId);
  EXPECT_NE(BookReadingStats::load(CACHE).counterId.bytes, bookId);
  Storage.reset();
  for (const auto& [path, data] : backup) Storage.files.emplace(path, std::make_shared<HostFileData>(data));
  switchReader(5);
  EXPECT_EQ(GlobalReadingStats::load().counterId.bytes, globalId);
  EXPECT_EQ(BookReadingStats::load(CACHE).counterId.bytes, bookId);
  EXPECT_EQ(GlobalReadingStats::load().totalReadingSeconds, 3600u);
}

TEST_F(StatsStorageTest, ResetFailureRetainsThePreviousCounterIdentity) {
  auto global = GlobalReadingStats::load();
  global.totalReadingSeconds = 3600;
  ASSERT_TRUE(global.save());
  faults.bytesUntilFailure = 0;
  EXPECT_FALSE(GlobalReadingStats::resetLocal());
  faults.bytesUntilFailure = -1;
  const auto recovered = GlobalReadingStats::load();
  EXPECT_EQ(recovered.totalReadingSeconds, 3600u);
  EXPECT_EQ(recovered.counterId.bytes, global.counterId.bytes);
}

TEST_F(StatsStorageTest, UpgradingVersionThreeSlotsRetainsNewestCountersAndLegacyIdentity) {
  const auto path = StatsStorage::localPath("/.orbitink/global_stats.bin");
  for (uint32_t seq = 1; seq <= 2; ++seq) {
    std::vector<uint8_t> bytes(167);
    bytes[0] = 3;
    progress_record::writeU32(bytes.data() + 5, seq * 3600);
    progress_record::writeU32(bytes.data() + 159, seq);
    progress_record::writeU32(bytes.data() + 163, progress_record::crc32(bytes.data(), 163));
    writeBytes(path + (seq == 1 ? "" : ".bak"), bytes);
  }
  auto stats = GlobalReadingStats::load();
  ASSERT_EQ(stats.totalReadingSeconds, 7200u);
  EXPECT_EQ(stats.counterId.bytes, StatsCounterId{}.bytes);
  stats.totalReadingSeconds += 60;
  ASSERT_TRUE(stats.save());
  EXPECT_EQ(GlobalReadingStats::load().totalReadingSeconds, 7260u);
  EXPECT_EQ(GlobalReadingStats::load().counterId.bytes, StatsCounterId{}.bytes);
  // A failed new-format save must still recover the previous old-format slot.
  faults.bytesUntilFailure = 20;
  stats.totalReadingSeconds += 60;
  EXPECT_FALSE(stats.save());
  faults.bytesUntilFailure = -1;
  EXPECT_EQ(GlobalReadingStats::load().totalReadingSeconds, 7260u);
}

TEST_F(StatsStorageTest, DailyIdentitySurvivesGlobalResetAndChangesForAFreshCard) {
  StatsCounterId before, after;
  ASSERT_TRUE(dailyCounterId(before));
  EXPECT_NE(before.bytes, StatsCounterId{}.bytes);
  const uint32_t day = readingStatsDayIndex({2026, 11, 1});
  ASSERT_TRUE(DailyReadingStats::record(day, 600));
  ASSERT_TRUE(DailyReadingStats::flush());
  ASSERT_TRUE(GlobalReadingStats::resetLocal());
  switchReader(5);
  ASSERT_TRUE(dailyCounterId(after));
  EXPECT_EQ(after.bytes, before.bytes);
  Storage.reset();  // fresh SD on the same hardware
  switchReader(5);
  ASSERT_TRUE(dailyCounterId(after));
  EXPECT_NE(after.bytes, before.bytes);
}

TEST_F(StatsStorageTest, ExistingDailyHistoryAdoptsLegacyIdentityAndNeverChangesIt) {
  const uint32_t day = readingStatsDayIndex({2026, 11, 1});
  ASSERT_TRUE(DailyReadingStats::record(day, 600));
  ASSERT_TRUE(DailyReadingStats::flush());
  const auto path = StatsStorage::localPath(DailyReadingStats::DIRECTORY, true) + "/counter_id.bin";
  ASSERT_TRUE(Storage.remove(path.c_str()));  // simulate a pre-ID daily directory
  switchReader(5);
  StatsCounterId id;
  ASSERT_TRUE(dailyCounterId(id));
  EXPECT_EQ(id.bytes, StatsCounterId{}.bytes);
  uint32_t seconds = 0;
  ASSERT_TRUE(DailyReadingStats::secondsFor(day, seconds));
  EXPECT_EQ(seconds, 600u);
  switchReader(5);
  ASSERT_TRUE(dailyCounterId(id));
  EXPECT_EQ(id.bytes, StatsCounterId{}.bytes);
}

TEST_F(StatsStorageTest, UncertainDailyIdentityNeverStartsAnotherLifetime) {
  StatsCounterId id;
  ASSERT_TRUE(dailyCounterId(id));
  const auto path = StatsStorage::localPath(DailyReadingStats::DIRECTORY, true) + "/counter_id.bin";
  const auto bytes = Storage.files.at(path)->bytes;
  for (const auto& bad : {std::vector<uint8_t>{}, std::vector<uint8_t>{2}, std::vector<uint8_t>{1, 2, 3}}) {
    writeBytes(path, bad);
    switchReader(5);
    EXPECT_FALSE(dailyCounterId(id));
  }
  writeBytes(path, bytes);
  switchReader(5);
  ASSERT_TRUE(dailyCounterId(id));
  faults.failReadPath = path;
  switchReader(5);
  EXPECT_FALSE(dailyCounterId(id));
}

TEST_F(StatsStorageTest, DailyIdentityPublicationFailureKeepsReadingPending) {
  ASSERT_FALSE(StatsStorage::localPath(DailyReadingStats::DIRECTORY, true).empty());
  faults.failOpenWrite = true;
  EXPECT_FALSE(DailyReadingStats::record(readingStatsDayIndex({2026, 11, 1}), 60));
  faults.failOpenWrite = false;
  StatsCounterId id;
  EXPECT_TRUE(dailyCounterId(id));
  EXPECT_TRUE(DailyReadingStats::record(readingStatsDayIndex({2026, 11, 1}), 60));
}

TEST_F(StatsStorageTest, DailyIdentityRecoversACompleteUnpublishedMarker) {
  StatsCounterId before, after;
  ASSERT_TRUE(dailyCounterId(before));
  const auto path = StatsStorage::localPath(DailyReadingStats::DIRECTORY, true) + "/counter_id.bin";
  ASSERT_TRUE(Storage.rename(path.c_str(), (path + ".tmp").c_str()));
  switchReader(5);
  ASSERT_TRUE(dailyCounterId(after));
  EXPECT_EQ(after.bytes, before.bytes);
  EXPECT_TRUE(Storage.exists(path.c_str()));
}

TEST_F(StatsStorageTest, FailedDailyDirectoryScanNeverInventsAnIdentity) {
  const auto directory = StatsStorage::localPath(DailyReadingStats::DIRECTORY, true);
  ASSERT_TRUE(Storage.mkdir(directory.c_str()));
  faults.failScan = true;
  StatsCounterId id;
  EXPECT_FALSE(dailyCounterId(id));
  EXPECT_FALSE(Storage.exists((directory + "/counter_id.bin").c_str()));
  faults.failScan = false;
  EXPECT_TRUE(dailyCounterId(id));
}

namespace {
// A statistics file of one of the formats, finished or not. seq 0 leaves the checksum out, as older
// firmware did; a torn one fails it.
std::vector<uint8_t> statsBytes(const uint8_t version, const bool finished, const uint32_t seq, const bool torn) {
  constexpr size_t SIZES[] = {0, 11, 12, 16, 69, 73, 75, 91};
  std::vector<uint8_t> bytes(SIZES[version]);
  bytes[0] = version;
  if (version >= 2) bytes[11] = finished;
  if (seq == 0) return bytes;
  const size_t payload = bytes.size();
  bytes.resize(payload + two_slot::TRAILER_BYTES);
  progress_record::writeU32(bytes.data() + payload, seq);
  progress_record::writeU32(bytes.data() + payload + 4,
                            progress_record::crc32(bytes.data(), payload + 4) ^ (torn ? 1u : 0u));
  return bytes;
}

std::string cacheOf(const uint64_t key) { return "/.orbitink/epub_" + std::to_string(key); }
}  // namespace

// The pass over every book must give the answer each book's own check gives, whatever files an
// interrupted save, an older firmware or another reader left: a wrong "finished" goes to the server.
TEST_F(StatsStorageTest, ThePassOverEveryBookAnswersAsEachBooksOwnCheck) {
  const std::string current = StatsStorage::localPath(BookReadingStats::currentFile(CACHE));
  const std::string own = current.substr(current.find_last_of('/') + 1);
  const std::string names[] = {own,
                               own + ".bak",
                               own + ".tmp",
                               "stats_v7.bin",
                               "stats_v7.bin.bak",
                               "stats_v7_crossink-aabbccddeeff.bin",
                               "stats_v6" + own.substr(8),
                               "stats_v5.bin",
                               "stats_v4.bin.bak",
                               "stats.bin"};
  const uint8_t versions[] = {7, 7, 7, 7, 7, 7, 6, 5, 4, 2};
  uint32_t state = 12345;
  const auto pick = [&state](const uint32_t n) {
    state = state * 1103515245u + 12345u;
    return (state >> 16) % n;
  };
  constexpr uint64_t BOOKS = 3000;
  for (uint64_t key = 1; key <= BOOKS; ++key) {
    const std::string cache = cacheOf(key * 6148914691236517ull);
    ASSERT_TRUE(Storage.mkdir(cache.c_str()));
    writeBytes(cache + "/book.bin", {1, 2, 3});
    if (pick(4) == 0) writeBytes(cache + "/stats_origin.bin", {1});
    for (size_t i = 0; i < std::size(names); ++i) {
      if (pick(i < 2 ? 2 : 6) != 0) continue;
      auto bytes = statsBytes(versions[i], pick(2) != 0, pick(4), pick(5) == 0);
      if (pick(12) == 0) bytes.resize(pick(20));
      writeBytes(cache + "/" + names[i], bytes);
    }
  }
  FinishedBooks finished;
  finished.read(nullptr);
  size_t completed = 0;
  for (uint64_t key = 1; key <= BOOKS; ++key) {
    const std::string cache = cacheOf(key * 6148914691236517ull);
    // One book of uncertain origin stops every later check of the boot: each answers on its own here.
    resetStatsStorageForTest();
    const bool expected = BookReadingStats::peekCompleted(cache);
    completed += expected;
    resetStatsStorageForTest();
    ASSERT_EQ(finished.contains(cache), expected) << cache;
  }
  EXPECT_GT(completed, BOOKS / 10);
  EXPECT_LT(completed, BOOKS * 9 / 10);
}

TEST_F(StatsStorageTest, ThePassOverEveryBookSearchesForNoneOfThem) {
  constexpr uint64_t BOOKS = 126;
  for (uint64_t key = 1; key <= BOOKS; ++key) {
    ASSERT_TRUE(Storage.mkdir(cacheOf(key).c_str()));
    if (key % 3 != 0) continue;
    BookReadingStats stats;
    stats.isCompleted = key % 2 == 0;
    ASSERT_TRUE(stats.save(cacheOf(key)));
  }
  faults.existsChecks = faults.readOpens = faults.directoryOpens = 0;
  FinishedBooks finished;
  finished.read(nullptr);
  for (uint64_t key = 1; key <= BOOKS; ++key) EXPECT_EQ(finished.contains(cacheOf(key)), key % 6 == 0);
  EXPECT_FALSE(finished.contains(cacheOf(BOOKS + 1)));  // never opened: no cache folder
  EXPECT_LT(faults.existsChecks + faults.readOpens + faults.directoryOpens, 10u);
}

TEST_F(StatsStorageTest, APassThatCannotReadTheCardLeavesTheAnswerToEachBook) {
  const std::string cache = cacheOf(7);
  ASSERT_TRUE(Storage.mkdir(cache.c_str()));
  BookReadingStats stats;
  stats.isCompleted = true;
  ASSERT_TRUE(stats.save(cache));
  FinishedBooks finished;
  EXPECT_TRUE(finished.contains(cache));  // never read
  faults.failScan = true;
  finished.read(nullptr);
  faults.failScan = false;
  EXPECT_TRUE(finished.contains(cache));
  finished.read([] { return true; });  // cancelled
  EXPECT_TRUE(finished.contains(cache));
  faults.readErrorPath = StatsStorage::localPath(BookReadingStats::currentFile(cache));
  finished.read(nullptr);
  faults.readErrorPath.clear();
  EXPECT_TRUE(finished.contains(cache));
  EXPECT_FALSE(finished.contains("/.orbitink/epub_"));
}

TEST_F(StatsStorageTest, AFinishedBookFromTheOldestFormatsStaysFinished) {
  for (const uint8_t version : {2, 3}) {
    for (const bool completed : {true, false}) {
      const std::string cache = cacheOf(version * 10 + completed);
      ASSERT_TRUE(Storage.mkdir(cache.c_str()));
      writeBytes(cache + "/stats.bin", statsBytes(version, completed, 0, false));
      FinishedBooks finished;
      finished.read(nullptr);
      EXPECT_EQ(finished.contains(cache), completed);
    }
  }
}
