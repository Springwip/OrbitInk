#pragma once

#include <cstddef>
#include <cstdint>

// Sync Data Check (OrbitInk Next lot 5f): reads every BookOrbit sync file and says
// whether it is intact, running on its backup, or unreadable, then repairs what can be
// repaired without losing anything that is still readable. Main task only.
//
// The check goes through the same readers the sync uses, so it applies the same
// automatic recovery they do (a complete ".tmp" left by a power cut is put back in
// place). It never sends anything and never touches reading progress.
namespace SyncCheck {
enum class FileState : uint8_t {
  Absent,      // never created (no account, nothing synced yet)
  Intact,      // the file passes its checksum
  Backup,      // the file is damaged; its previous copy is used until the next write
  Unreadable,  // neither copy passes its checksum: the sync starts that part over
};

struct Report {
  FileState state = FileState::Absent;    // sync_state.bin: catch-up and walk progress
  FileState pending = FileState::Absent;  // sync_pending.bin: books with unsent changes
  uint32_t pendingBooks = 0;
  FileState ids = FileState::Absent;  // sync_ids.bin: document id -> book path
  uint32_t idsEntries = 0;
  uint32_t idsStale = 0;    // books no longer on the card
  uint32_t idsDamaged = 0;  // entries that fail their CRC or were cut short
  uint32_t parked = 0;      // sync_parked.bin: remote positions waiting for their book
  uint32_t parkedDamaged = 0;
  uint32_t bookRecords = 0;  // <cache>/sync.bin of each book
  uint32_t bookRecordsUnreadable = 0;

  // Things the repair can fix: stale or damaged index entries, an unusable index,
  // damaged parked slots, unreadable book records.
  uint32_t repairable() const;
  // Repairable items plus unreadable sync files, which only a new sync rebuilds.
  uint32_t problems() const;
};

bool run(Report& out);
// Compacts the book index, zeroes damaged parked slots and removes unreadable book
// records (they already read as missing), then checks again into `out`.
bool repair(Report& out);

const char* stateName(FileState state);
}  // namespace SyncCheck
