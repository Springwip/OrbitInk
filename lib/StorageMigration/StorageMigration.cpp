#include "StorageMigration.h"

#include <StoragePaths.h>

#include <cstdio>
#include <cstring>

namespace storage_migration {

const char* const kExtraItems[] = {"sync.log", "sync.previous.log", "server.txt", "hyphenation", "languages"};
const size_t kExtraItemCount = sizeof(kExtraItems) / sizeof(kExtraItems[0]);

namespace {

constexpr const char* kOld = ORBITINK_LEGACY_DATA_DIR;
constexpr const char* kNew = ORBITINK_MIGRATED_DATA_DIR;
constexpr const char* kExtra = ORBITINK_LEGACY_EXTRA_DIR;
constexpr const char* kOldStatsBackup = ORBITINK_LEGACY_STATS_BACKUP_DIR;
constexpr int kLegacyArchiveLimit = 2;  // MIG-L4: beyond that, report and keep in place
constexpr int kPartialLimit = 9;
constexpr size_t kPathMax = 128;

enum class State : uint8_t { None, Started, Done, Reverted };

const char* stateName(State state) {
  switch (state) {
    case State::Started:
      return "started";
    case State::Done:
      return "done";
    case State::Reverted:
      return "reverted";
    case State::None:
      break;
  }
  return "none";
}

void join(char* out, const char* dir, const char* name) { snprintf(out, kPathMax, "%s/%s", dir, name); }

// The journal is one fixed-size record of key=value lines, then a CRC-32 of everything
// before it and "end". It is always rewritten in place at the same size: no truncation or
// removal frees its cluster (SdFat frees before it updates the entry, so a cut there could
// leave an entry on free clusters), and the record fits in one sector. A torn record (part
// of a new sector over the old one), a short one or a foreign file reads as no journal.
constexpr size_t kJournalSize = 256;
constexpr size_t kJournalTailSize = 18;  // "\ncrc=XXXXXXXX\nend\n"
constexpr size_t kJournalBodySize = kJournalSize - kJournalTailSize;

uint32_t crc32(const char* data, size_t length) {
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < length; i++) {
    crc ^= static_cast<uint8_t>(data[i]);
    for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

void journalTail(const char* body, char* tail) {
  char text[kJournalTailSize + 1];
  snprintf(text, sizeof(text), "\ncrc=%08lx\nend\n", static_cast<unsigned long>(crc32(body, kJournalBodySize)));
  memcpy(tail, text, kJournalTailSize);
}

State parseJournal(const char* text, size_t length) {
  if (length != kJournalSize) return State::None;
  char tail[kJournalTailSize];
  journalTail(text, tail);
  if (memcmp(text + kJournalBodySize, tail, kJournalTailSize) != 0) return State::None;
  if (strncmp(text, "state=", 6) != 0) return State::None;
  const char* state = text + 6;
  if (strncmp(state, "started\n", 8) == 0) return State::Started;
  if (strncmp(state, "done\n", 5) == 0) return State::Done;
  if (strncmp(state, "reverted\n", 9) == 0) return State::Reverted;
  return State::None;
}

State readJournal(Fs& fs, const char* dir) {
  char path[kPathMax];
  join(path, dir, ORBITINK_MIGRATION_JOURNAL);
  char text[kJournalSize + 1];
  const int length = fs.readFile(path, text, kJournalSize);
  if (length <= 0) return State::None;
  text[length] = '\0';
  return parseJournal(text, static_cast<size_t>(length));
}

bool sameEntry(Fs& fs, const char* a, const char* b) {
  const uint32_t cluster = fs.firstCluster(a);
  return cluster != 0 && cluster == fs.firstCluster(b);
}

bool writeJournal(Fs& fs, const char* dir, State state, const char* version, const Report& report) {
  char path[kPathMax];
  join(path, dir, ORBITINK_MIGRATION_JOURNAL);
  char record[kJournalSize];
  const int length = snprintf(record, sizeof(record), "state=%s\nversion=%.40s\nconflicts=%s\n", stateName(state),
                              version ? version : "", report.conflictNames);
  if (length <= 0 || static_cast<size_t>(length) > kJournalBodySize) return false;
  memset(record + length, ' ', kJournalBodySize - length);
  journalTail(record, record + kJournalBodySize);
  if (fs.exists(path)) {
    const uint64_t size = fs.fileSize(path);
    // Another size can only be a foreign file: it goes, entry first.
    if (size != 0 && size != kJournalSize && !fs.removeFile(path)) return false;
  }
  return fs.writeFileInPlace(path, record, sizeof(record));
}

void noteConflict(Report& report, const char* name) {
  report.conflicts++;
  const size_t used = strlen(report.conflictNames);
  snprintf(report.conflictNames + used, sizeof(report.conflictNames) - used, "%s%s", used ? "," : "", name);
}

// The zero-length file SdFat's mkdir writes before turning it into a folder: a cut
// directory rename can leave it at the target name.
bool isEmptyStub(Fs& fs, const char* path) {
  return fs.exists(path) && !fs.isDirectory(path) && fs.fileSize(path) == 0 && fs.firstCluster(path) == 0;
}

// A folder that must exist, replacing what a cut mkdir can leave: the zero-length entry,
// or a folder whose "." and ".." never reached the card (it holds nothing of ours).
bool ensureDirectory(Fs& fs, const char* path, Report& report) {
  if (isEmptyStub(fs, path)) {
    if (!fs.removeFile(path)) return false;
    report.emptyFolderRemoved = true;
  }
  if (fs.isDirectory(path) && !fs.isSoundDirectory(path)) {
    if (!fs.removeEmptyDirectory(path)) return false;
    report.emptyFolderRemoved = true;
  }
  return fs.isDirectory(path) || fs.mkdir(path);
}

enum class Move : uint8_t { Moved, Absent, Conflict, Error };

// Renames `from` to `to`, finishing a rename a cut left halfway (both entries on one first
// cluster, or an empty folder created before the cut). An existing target with content is
// never replaced.
Move moveEntry(Fs& fs, const char* from, const char* to, Report& report) {
  if (!fs.exists(from)) return Move::Absent;
  if (fs.exists(to)) {
    if (sameEntry(fs, from, to)) {
      report.staleEntryErased = true;
      if (!fs.isDirectory(from)) return fs.removeEntryOnly(from) ? Move::Moved : Move::Error;
      // A folder moved to another parent also has its ".." rewritten, which the cut may
      // have missed: drop the NEW entry and redo the rename, which rewrites "..".
      if (!fs.removeEntryOnly(to)) return Move::Error;
      return fs.rename(from, to) ? Move::Moved : Move::Error;
    }
    const bool fromDir = fs.isDirectory(from);
    const bool toDir = fs.isDirectory(to);
    if (isEmptyStub(fs, from)) {
      // Holds nothing (an empty file, or the entry a cut mkdir left on the way back).
      if (!fs.removeFile(from)) return Move::Error;
      return Move::Moved;
    }
    if (fromDir && fs.isEmptyDirectory(from)) {
      // The empty folder a cut rename created on the way back (or any empty one): it
      // holds nothing, the target keeps the data.
      if (!fs.removeEmptyDirectory(from)) return Move::Error;
      report.emptyFolderRemoved = true;
      return Move::Moved;
    }
    if (fromDir && toDir && fs.isEmptyDirectory(to)) {
      if (!fs.removeEmptyDirectory(to)) return Move::Error;
      report.emptyFolderRemoved = true;
    } else if (!toDir && fs.fileSize(to) == 0) {
      // A zero-length file holds nothing: a target left that way, or the entry SdFat's
      // mkdir writes before it becomes a folder (a cut directory rename). An empty source
      // file that is a copy of it holds nothing either.
      if (!fromDir && fs.fileSize(from) == 0 && fs.firstCluster(from) == 0) {
        return fs.removeFile(from) ? Move::Moved : Move::Error;
      }
      if (!fs.removeFile(to)) return Move::Error;
    } else {
      return Move::Conflict;
    }
  }
  return fs.rename(from, to) ? Move::Moved : Move::Error;
}

Report failed(Report report, const char* step) {
  report.outcome = Outcome::Failed;
  report.failedStep = step;
  return report;
}

// An old data folder beside /.orbitink: a stale entry of a cut rename, an empty folder, or
// an older firmware's own data (flashed by USB after the migration), which is archived.
bool settleOldFolder(Fs& fs, Report& report) {
  if (!fs.exists(kOld)) return true;
  if (isEmptyStub(fs, kOld)) {
    if (!fs.removeFile(kOld)) return false;
    report.emptyFolderRemoved = true;
    return true;
  }
  if (sameEntry(fs, kOld, kNew)) {
    if (!fs.removeEntryOnly(kOld)) return false;
    report.staleEntryErased = true;
    return true;
  }
  if (fs.isDirectory(kOld) && fs.isEmptyDirectory(kOld)) {
    if (!fs.removeEmptyDirectory(kOld)) return false;
    report.emptyFolderRemoved = true;
    return true;
  }
  char archives[kPathMax];
  join(archives, kNew, ORBITINK_LEGACY_ARCHIVE_DIR);
  if (!ensureDirectory(fs, archives, report)) return false;
  for (int index = 1; index <= kLegacyArchiveLimit; index++) {
    char target[kPathMax];
    snprintf(target, sizeof(target), "%s/crosspoint-%d", archives, index);
    switch (moveEntry(fs, kOld, target, report)) {
      case Move::Moved:
      case Move::Absent:
        report.legacyArchived = true;
        return true;
      case Move::Conflict:
        continue;
      case Move::Error:
        return false;
    }
  }
  report.legacyLimitReached = true;  // kept in place, nothing deleted
  return true;
}

// Steps 4 to 6: the /.crossink items and the statistics backups join /.orbitink, then the
// journal says done.
Report finish(Fs& fs, const char* version, Report report) {
  for (size_t i = 0; i < kExtraItemCount; i++) {
    char from[kPathMax];
    char to[kPathMax];
    join(from, kExtra, kExtraItems[i]);
    join(to, kNew, kExtraItems[i]);
    const Move move = moveEntry(fs, from, to, report);
    if (move == Move::Error) return failed(report, "move an extra-folder item");
    if (move == Move::Conflict) noteConflict(report, kExtraItems[i]);
  }
  char backups[kPathMax];
  join(backups, kNew, ORBITINK_MIGRATED_STATS_BACKUP_NAME);
  const Move move = moveEntry(fs, kOldStatsBackup, backups, report);
  if (move == Move::Error) return failed(report, "move the statistics backups");
  if (move == Move::Conflict) noteConflict(report, ORBITINK_MIGRATED_STATS_BACKUP_NAME);
  if (isEmptyStub(fs, kExtra) && !fs.removeFile(kExtra)) return failed(report, "remove an empty extra-folder entry");
  if (fs.exists(kExtra) && fs.isDirectory(kExtra) && fs.isEmptyDirectory(kExtra) && !fs.removeEmptyDirectory(kExtra)) {
    return failed(report, "remove the empty extra folder");
  }
  if (!writeJournal(fs, kNew, State::Done, version, report)) return failed(report, "write the done journal");
  return report;
}

Report migrateFromOld(Fs& fs, const char* version, Report report) {
  if (!fs.isDirectory(kOld)) return failed(report, "the old data folder is a file");
  if (readJournal(fs, kOld) == State::Started) report.resumed = true;
  if (!writeJournal(fs, kOld, State::Started, version, report)) return failed(report, "write the started journal");
  if (!fs.rename(kOld, kNew)) return failed(report, "rename the data folder");
  report.outcome = Outcome::Migrated;
  return finish(fs, version, report);
}

}  // namespace

Report migrate(Fs& fs, const char* version) {
  Report report;
  if (isEmptyStub(fs, kNew)) {
    if (!fs.removeFile(kNew)) return failed(report, "remove an empty data folder entry");
    report.emptyFolderRemoved = true;
  }
  if (!fs.exists(kNew)) {
    if (fs.exists(kOld)) return migrateFromOld(fs, version, report);
    if (!ensureDirectory(fs, kNew, report)) return failed(report, "create the data folder");
    report.outcome = Outcome::Fresh;
    return finish(fs, version, report);
  }
  if (!fs.isDirectory(kNew)) return failed(report, "a file is named like the data folder");

  const State state = readJournal(fs, kNew);
  if (state == State::None) {
    if (fs.exists(kOld) && !sameEntry(fs, kOld, kNew)) {
      // MIG-2 (iii) and cut state 1: the old folder is the real data, the new one was
      // created by a cut rename (empty) or by something else (set aside, never deleted).
      if (fs.isEmptyDirectory(kNew)) {
        if (!fs.removeEmptyDirectory(kNew)) return failed(report, "remove an empty data folder");
        report.emptyFolderRemoved = true;
      } else {
        bool placed = false;
        for (int index = 1; index <= kPartialLimit && !placed; index++) {
          char target[kPathMax];
          snprintf(target, sizeof(target), "%s%d", ORBITINK_PARTIAL_DIR_PREFIX, index);
          const Move move = moveEntry(fs, kNew, target, report);
          if (move == Move::Error) return failed(report, "set an incomplete data folder aside");
          placed = move != Move::Conflict;
        }
        if (!placed) return failed(report, "too many incomplete data folders set aside");
        report.partialSetAside = true;
      }
      return migrateFromOld(fs, version, report);
    }
    if (!fs.exists(kOld) && !fs.isSoundDirectory(kNew)) {
      // A fresh install whose mkdir was cut: nothing in it can be ours.
      if (!ensureDirectory(fs, kNew, report)) return failed(report, "create the data folder");
      report.outcome = Outcome::Fresh;
      return finish(fs, version, report);
    }
    // MIG-2 (ii): renamed, journal lost.
    report.adoptedWithoutJournal = true;
  }
  if (state == State::Done && !fs.exists(kOld)) {
    report.outcome = Outcome::AlreadyDone;
    return report;
  }
  if (state == State::Started || state == State::Reverted) report.resumed = true;
  if (!settleOldFolder(fs, report)) return failed(report, "settle the old data folder");
  report.outcome = state == State::Done ? Outcome::AlreadyDone : Outcome::Migrated;
  return finish(fs, version, report);
}

Report revert(Fs& fs, const char* version) {
  Report report;
  if (isEmptyStub(fs, kNew)) {
    if (!fs.removeFile(kNew)) return failed(report, "remove an empty data folder entry");
    report.emptyFolderRemoved = true;
  }
  if (!fs.exists(kNew)) {
    // A revert whose last step was cut after the rename landed is complete.
    const bool done = fs.exists(kOld) && readJournal(fs, kOld) == State::Reverted;
    report.outcome = done ? Outcome::Reverted : Outcome::NothingToRevert;
    return report;
  }
  if (!fs.isDirectory(kNew)) return failed(report, "a file is named like the data folder");
  if (!settleOldFolder(fs, report)) return failed(report, "settle the old data folder");
  if (fs.exists(kOld)) return failed(report, "an older data folder is in the way");
  // Journal first: if the current firmware boots again before the revert ends, migrate()
  // sees "reverted" and moves back whatever already left.
  if (!writeJournal(fs, kNew, State::Reverted, version, report)) return failed(report, "write the reverted journal");

  bool extraNeeded = false;
  for (size_t i = 0; i < kExtraItemCount && !extraNeeded; i++) {
    char from[kPathMax];
    join(from, kNew, kExtraItems[i]);
    extraNeeded = fs.exists(from);
  }
  if (extraNeeded && !ensureDirectory(fs, kExtra, report)) return failed(report, "create the extra folder");
  for (size_t i = 0; i < kExtraItemCount; i++) {
    char from[kPathMax];
    char to[kPathMax];
    join(from, kNew, kExtraItems[i]);
    join(to, kExtra, kExtraItems[i]);
    const Move move = moveEntry(fs, from, to, report);
    if (move == Move::Error) return failed(report, "move an item back to the extra folder");
    if (move == Move::Conflict) noteConflict(report, kExtraItems[i]);
  }
  char backups[kPathMax];
  join(backups, kNew, ORBITINK_MIGRATED_STATS_BACKUP_NAME);
  const Move move = moveEntry(fs, backups, kOldStatsBackup, report);
  if (move == Move::Error) return failed(report, "move the statistics backups back");
  if (move == Move::Conflict) noteConflict(report, ORBITINK_MIGRATED_STATS_BACKUP_NAME);
  if (report.conflicts && !writeJournal(fs, kNew, State::Reverted, version, report)) {
    return failed(report, "note the conflicts in the journal");
  }
  if (!fs.rename(kNew, kOld)) return failed(report, "rename the data folder back");
  report.outcome = Outcome::Reverted;
  return report;
}

}  // namespace storage_migration
