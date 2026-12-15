#pragma once

#include <cstddef>
#include <cstdint>

// beta.3 n° 1, lot B of the /.orbitink/ migration plan (project file
// orbitink-next/beta3/plan-migration-orbitink.md).
//
// Moves the folders of the CrossPoint/CrossInk layout into one /.orbitink/ folder by
// RENAMING them (a directory entry changes, no data is copied), and back again before an
// older firmware image is installed. Every step can be cut by a power loss; the next boot
// replays the same call on whatever the card holds and must reach the same final state:
//   - a journal (migration.txt, one fixed-size record with a CRC-32, rewritten in place) in the data folder
//     says where the work stands;
//   - SdFat renames a directory by creating the new entry first (a real mkdir), copying the
//     old entry into it and only then marking the old entry deleted. A cut can leave
//       1. an empty, real new folder beside the intact old one (different first cluster),
//       2. two entries sharing one first cluster (removeEntryOnly() erases the stale one,
//          never rmdir/remove, which would free the clusters the surviving entry uses),
//       3. a leaked temporary cluster (no data lost; reported, fsck reclaims it);
//   - SdFat's mkdir writes a zero-length file entry before it becomes a folder, and the
//     folder's entry can reach the card before its "." and ".." entries: a cut can leave
//     either at the target name (both hold nothing and are replaced);
//   - nothing is ever deleted except an EMPTY folder, a zero-length file and a stale
//     duplicate entry, always entry first. Data that cannot be placed stays where it is and
//     is reported.
//
// Wired by src/util/DataFolderMigration: migrate() right after the card is mounted, before
// any writer; revert() before an older firmware image is made the boot image.

namespace storage_migration {

// The file operations the migration needs, implemented over HalStorage on the device and
// over a fake or the real SdFat in tests. Paths are absolute.
class Fs {
 public:
  virtual ~Fs() = default;
  virtual bool exists(const char* path) = 0;
  virtual bool isDirectory(const char* path) = 0;
  // A directory that holds no entry besides "." and "..".
  virtual bool isEmptyDirectory(const char* path) = 0;
  // A directory that owns a cluster and, on FAT, whose own "." and ".." entries are in
  // place (exFAT has none). SdFat's mkdir can reach the card with the folder's entry written but its
  // cluster not yet initialised: such a folder must not receive data.
  virtual bool isSoundDirectory(const char* path) = 0;
  // First data cluster of the entry, 0 when it has none (empty file) or does not exist.
  virtual uint32_t firstCluster(const char* path) = 0;
  // Byte size of a file, 0 for a directory or a missing entry.
  virtual uint64_t fileSize(const char* path) = 0;
  // Fails when `to` exists, like SdFat.
  virtual bool rename(const char* from, const char* to) = 0;
  // Both remove the entry FIRST, then free its clusters (SdFat patch 0004-0008,
  // removeEntryFirst()), so a cut can only leak clusters. Fails on a non-empty directory;
  // a directory that is not sound is removed whatever its cluster holds.
  virtual bool removeEmptyDirectory(const char* path) = 0;
  virtual bool removeFile(const char* path) = 0;
  // Marks the entry deleted without freeing its clusters (SdFat patch 0004-0006).
  virtual bool removeEntryOnly(const char* path) = 0;
  // Fails when the path exists, like SdFat.
  virtual bool mkdir(const char* path) = 0;
  // Bytes read (at most `capacity`), -1 when the file cannot be read.
  virtual int readFile(const char* path, char* buffer, size_t capacity) = 0;
  // Writes `length` bytes at offset 0 and syncs, creating the file when missing. Never
  // truncates (that frees clusters): the file must be missing, empty or `length` long.
  virtual bool writeFileInPlace(const char* path, const char* data, size_t length) = 0;
};

enum class Outcome : uint8_t {
  AlreadyDone,  // /.orbitink/ was already in place (the normal boot)
  Fresh,        // no data folder: /.orbitink/ created
  Migrated,     // the old layout was moved (or a cut migration finished)
  Reverted,     // revert(): the old layout is back
  NothingToRevert,
  Failed,  // the card refused a step; see `failedStep`. Nothing was lost.
};

// What a run did, for the Diagnostics journal (the caller logs it).
struct Report {
  Outcome outcome = Outcome::Failed;
  const char* failedStep = nullptr;  // fixed text, null unless Failed
  bool resumed = false;              // a journal from a cut run was found
  bool staleEntryErased = false;     // cut state 2: duplicate entry erased
  bool emptyFolderRemoved = false;   // cut state 1: empty new folder removed
  bool adoptedWithoutJournal = false;
  bool legacyArchived = false;  // an independent old folder moved to /.orbitink/legacy/
  bool legacyLimitReached = false;
  bool partialSetAside = false;  // an incomplete /.orbitink without journal moved aside
  uint8_t conflicts = 0;         // items left in place because the target already exists
  char conflictNames[96] = {};   // comma-separated, truncated
};

// Brings the card to the /.orbitink/ layout. `version` is written in the journal.
Report migrate(Fs& fs, const char* version);

// Puts the card back in the old layout before an older firmware image is installed.
// Items that came from /.crossink return there (fixed list), the statistics backups return
// to /.crossink-stats-backup, and /.orbitink becomes /.crosspoint with a "reverted" journal.
// A later migrate() moves everything again.
Report revert(Fs& fs, const char* version);

// The /.crossink items moved by the migration and moved back by revert (MIG-L3).
extern const char* const kExtraItems[];
extern const size_t kExtraItemCount;

}  // namespace storage_migration
