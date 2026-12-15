#include "DataFolderMigration.h"

#include <AppVersion.h>
#include <Arduino.h>
#include <BootAttempts.h>
#include <DiagnosticsLog.h>
#include <HalStorage.h>
#include <Logging.h>
#include <TraceLog.h>

#include <cstdio>
#include <cstdlib>

namespace data_folders {

namespace {

using storage_migration::Outcome;
using storage_migration::Report;

#ifdef SIMULATOR
// The simulator's card is a host folder: renames are atomic and never leave a duplicate
// entry, folders have no cluster and no half-made state. The migration logic is the
// device's; only these primitives differ (the cut behaviour is proven on the real SdFat by
// test/scripts/test_storage_migration_sdfat.py).
class HostFs : public storage_migration::Fs {
 public:
  bool exists(const char* path) override { return Storage.exists(path); }
  bool isDirectory(const char* path) override {
    HalFile file = Storage.open(path);
    const bool dir = file && file.isDirectory();
    if (file) file.close();
    return dir;
  }
  bool isEmptyDirectory(const char* path) override {
    HalFile dir = Storage.open(path);
    if (!dir || !dir.isDirectory()) return false;
    HalFile entry = dir.openNextFile();
    const bool empty = !entry;
    if (entry) entry.close();
    dir.close();
    return empty;
  }
  bool isSoundDirectory(const char* path) override { return isDirectory(path); }
  uint32_t firstCluster(const char*) override { return 0; }  // never "the same entry twice"
  uint64_t fileSize(const char* path) override {
    HalFile file = Storage.open(path);
    if (!file) return 0;
    const uint64_t size = file.isDirectory() ? 0 : file.fileSize64();
    file.close();
    return size;
  }
  bool rename(const char* from, const char* to) override { return Storage.rename(from, to); }
  bool removeEmptyDirectory(const char* path) override { return isEmptyDirectory(path) && Storage.rmdir(path); }
  bool removeFile(const char* path) override { return !isDirectory(path) && Storage.remove(path); }
  bool removeEntryOnly(const char*) override { return false; }  // unreachable: firstCluster() is 0
  bool mkdir(const char* path) override { return !Storage.exists(path) && Storage.mkdir(path, false); }
  int readFile(const char* path, char* buffer, size_t capacity) override {
    HalFile file;
    if (!Storage.openFileForRead("MIGR", path, file) || file.isDirectory()) return -1;
    const int length = file.read(buffer, capacity);
    file.close();
    return length;
  }
  bool writeFileInPlace(const char* path, const char* data, size_t length) override {
    HalFile file;
    if (!Storage.openFileForWrite("MIGR", path, file)) return false;
    const bool ok = file.write(data, length) == length;
    return file.close() && ok;
  }
};

Report runMigrate(const char* version) {
  HostFs fs;
  return storage_migration::migrate(fs, version);
}
Report runRevert(const char* version) {
  HostFs fs;
  return storage_migration::revert(fs, version);
}
#else
Report runMigrate(const char* version) { return Storage.migrateDataFolders(version); }
Report runRevert(const char* version) { return Storage.revertDataFolders(version); }
#endif

void log(const char* what, const Report& report, unsigned long elapsedMs) {
  if (report.outcome == Outcome::Failed) {
    LOG_ERR("MIGR", "%s failed at \"%s\" (%lu ms)", what, report.failedStep ? report.failedStep : "?", elapsedMs);
    return;
  }
  LOG_INF("MIGR", "%s: %s in %lu ms%s%s%s%s%s%s%s", what, outcomeName(report.outcome), elapsedMs,
          report.resumed ? ", resumed after a cut" : "", report.staleEntryErased ? ", stale entry erased" : "",
          report.emptyFolderRemoved ? ", empty folder removed" : "",
          report.adoptedWithoutJournal ? ", adopted without journal" : "",
          report.partialSetAside ? ", incomplete folder set aside" : "",
          report.legacyArchived ? ", older firmware's folder archived in legacy" : "",
          report.legacyLimitReached ? ", legacy archive limit reached (older folder kept in place)" : "");
  if (report.conflicts) {
    LOG_INF("MIGR", "%u item(s) left in place, target already present: %s", static_cast<unsigned>(report.conflicts),
            report.conflictNames);
  }
}

// Once the old layout is back, the journals must not write again before the restart: they
// would create a new data folder beside it.
void pauseJournals(const bool paused) {
  DiagnosticsLog::setStoragePaused(paused);
  TraceLog::setStoragePaused(paused);
}

#ifdef SIMULATOR
// The simulator restarts as a new process: the count goes to the host file named by
// CROSSINK_SIM_BOOT_ATTEMPTS_FILE (beside the card, never on it) when a test sets it, and
// stays in memory otherwise, like a device after a cold start.
storage_migration::BootAttempts bootAttempts{};
void loadBootAttempts() {
  const char* path = getenv("CROSSINK_SIM_BOOT_ATTEMPTS_FILE");
  FILE* file = path ? fopen(path, "rb") : nullptr;
  if (!file) return;
  if (fread(&bootAttempts, sizeof(bootAttempts), 1, file) != 1) bootAttempts = {};
  fclose(file);
}
void saveBootAttempts() {
  const char* path = getenv("CROSSINK_SIM_BOOT_ATTEMPTS_FILE");
  FILE* file = path ? fopen(path, "wb") : nullptr;
  if (!file) return;
  fwrite(&bootAttempts, sizeof(bootAttempts), 1, file);
  fclose(file);
}
// CROSSINK_SIM_MIGRATION_CRASH=1: the process dies inside the migration (BOOT-1 test).
void crashIfAsked() {
  const char* crash = getenv("CROSSINK_SIM_MIGRATION_CRASH");
  if (crash && crash[0] == '1') {
    LOG_ERR("MIGR", "Simulated crash inside the migration");
    DiagnosticsLog::flush();
    fflush(stdout);
    abort();
  }
}
#else
// RTC memory: kept through a panic, a watchdog reset, a software restart and deep sleep.
RTC_NOINIT_ATTR storage_migration::BootAttempts bootAttempts;
void loadBootAttempts() {}
void saveBootAttempts() {}
void crashIfAsked() {}
#endif

Report timed(const char* what, Report (*run)(const char*)) {
  const unsigned long start = millis();
  const Report report = run(AppVersion::version());
  log(what, report, millis() - start);
  return report;
}

}  // namespace

const char* outcomeName(const Outcome outcome) {
  switch (outcome) {
    case Outcome::AlreadyDone:
      return "already done";
    case Outcome::Fresh:
      return "new data folder";
    case Outcome::Migrated:
      return "migrated";
    case Outcome::Reverted:
      return "old layout restored";
    case Outcome::NothingToRevert:
      return "nothing to restore";
    case Outcome::Failed:
      break;
  }
  return "failed";
}

Report migrateAtBoot() {
  loadBootAttempts();
  if (!bootAttempts.begin()) {
    saveBootAttempts();
    LOG_ERR("MIGR", "Data folder: %u boots in a row stopped inside the migration; not starting it again",
            static_cast<unsigned>(storage_migration::BootAttempts::kMaxUnfinished));
    Report report;
    report.outcome = Outcome::Failed;
    report.failedStep = "unfinished on the previous boots";
    return report;
  }
  saveBootAttempts();
  crashIfAsked();
  const Report report = timed("Data folder", runMigrate);
  bootAttempts.finished();
  saveBootAttempts();
  return report;
}

bool prepareForImage(const bool imageKnowsDataFolder) {
  if (imageKnowsDataFolder) return true;
  LOG_INF("MIGR", "The image predates the single data folder: restoring the old layout first");
  DiagnosticsLog::flush();  // its last lines go with the data
  if (timed("Old layout for an older image", runRevert).outcome == Outcome::Failed) return false;
  pauseJournals(true);
  return true;
}

void restoreAfterCancelledInstall() {
  if (timed("Data folder after a cancelled install", runMigrate).outcome != Outcome::Failed) pauseJournals(false);
}

Report prepareForUsbFlash() {
  DiagnosticsLog::flush();
  const Report report = timed("Old layout for a USB flash", runRevert);
  if (report.outcome != Outcome::Failed) pauseJournals(true);
  return report;
}

}  // namespace data_folders
