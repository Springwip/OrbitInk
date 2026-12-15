#include "SyncCheck.h"

#include <HalStorage.h>
#include <Logging.h>
#include <StoragePaths.h>

#include <cstring>
#include <string>

#include "BookSyncFile.h"
#include "SyncFiles.h"
#include "SyncIds.h"
#include "SyncParked.h"
#include "SyncPending.h"
#include "SyncState.h"

namespace SyncCheck {
namespace {
constexpr char CACHE_ROOT[] = ORBITINK_DATA_DIR;
constexpr char BOOK_RECORD[] = "/sync.bin";

FileState inspectFile(const char* path) {
  SyncFiles::Reader reader(path);
  bool missing = false;
  const auto source = reader.open(&missing);
  reader.close();
  switch (source) {
    case SyncFiles::Reader::Source::Main:
      return FileState::Intact;
    case SyncFiles::Reader::Source::Backup:
      return FileState::Backup;
    case SyncFiles::Reader::Source::None:
      break;
  }
  return missing ? FileState::Absent : FileState::Unreadable;
}

bool hasBookRecord(const std::string& cachePath) {
  const std::string path = cachePath + BOOK_RECORD;
  return Storage.exists(path.c_str()) || Storage.exists((path + ".bak").c_str());
}

// Walks the book caches (epub_*, xtc_*) and counts their sync records. With `remove`,
// unreadable ones are deleted: BookSyncFile::read() already treats them as missing.
bool walkBookRecords(Report& out, const bool remove) {
  out.bookRecords = out.bookRecordsUnreadable = 0;
  auto root = Storage.open(CACHE_ROOT);
  if (!root || !root.isDirectory()) {
    if (root) root.close();
    return !Storage.exists(CACHE_ROOT);  // no cache folder yet: nothing to check
  }
  char name[128];
  std::string cachePath;
  BookSyncFile record;
  for (auto entry = root.openNextFile(); entry; entry = root.openNextFile()) {
    entry.getName(name, sizeof(name));
    const bool cache = entry.isDirectory() && (strncmp(name, "epub_", 5) == 0 || strncmp(name, "xtc_", 4) == 0);
    entry.close();
    if (!cache) continue;
    cachePath = std::string(CACHE_ROOT) + "/" + name;
    if (!hasBookRecord(cachePath)) continue;
    ++out.bookRecords;
    if (BookSyncFile::read(cachePath, record)) continue;
    ++out.bookRecordsUnreadable;
    if (remove) SyncFiles::removeAll((cachePath + BOOK_RECORD).c_str());
  }
  root.close();
  return true;
}
}  // namespace

uint32_t Report::repairable() const {
  return idsStale + idsDamaged + (ids == FileState::Unreadable ? 1u : 0u) + parkedDamaged + bookRecordsUnreadable;
}

uint32_t Report::problems() const {
  return repairable() + (state == FileState::Unreadable ? 1u : 0u) + (pending == FileState::Unreadable ? 1u : 0u);
}

bool run(Report& out) {
  out = {};
  if (!Storage.ready()) {
    LOG_ERR("SYNCCHK", "Card not ready");
    return false;
  }
  out.state = inspectFile(SyncState::PATH);
  out.pending = inspectFile(SyncPending::PATH);
  if (out.pending == FileState::Intact || out.pending == FileState::Backup) out.pendingBooks = SyncPending::count();

  const SyncIds::Health ids = SyncIds::inspect();
  out.ids = !ids.present ? FileState::Absent : ids.readable ? FileState::Intact : FileState::Unreadable;
  out.idsEntries = ids.entries;
  out.idsStale = ids.stale;
  out.idsDamaged = ids.damaged;

  out.parked = SyncParked::count();
  out.parkedDamaged = SyncParked::damaged();

  const bool walked = walkBookRecords(out, false);
  LOG_INF("SYNCCHK",
          "state=%s pending=%s(%lu) ids=%s(%lu, %lu stale, %lu damaged) parked=%lu(%lu damaged) books=%lu(%lu bad)",
          stateName(out.state), stateName(out.pending), static_cast<unsigned long>(out.pendingBooks),
          stateName(out.ids), static_cast<unsigned long>(out.idsEntries), static_cast<unsigned long>(out.idsStale),
          static_cast<unsigned long>(out.idsDamaged), static_cast<unsigned long>(out.parked),
          static_cast<unsigned long>(out.parkedDamaged), static_cast<unsigned long>(out.bookRecords),
          static_cast<unsigned long>(out.bookRecordsUnreadable));
  if (!walked) LOG_ERR("SYNCCHK", "Cannot list the book caches");
  return walked;
}

bool repair(Report& out) {
  Report before;
  if (!run(before)) return false;
  bool ok = true;
  // An unusable index is rebuilt empty; books record themselves again at their next sync.
  if (before.idsStale || before.idsDamaged || before.ids == FileState::Unreadable) ok &= SyncIds::compact();
  if (before.parkedDamaged) ok &= SyncParked::clearDamaged();
  if (before.bookRecordsUnreadable) ok &= walkBookRecords(before, true);
  if (!ok) LOG_ERR("SYNCCHK", "Repair incomplete");
  return run(out) && ok;
}

const char* stateName(const FileState state) {
  switch (state) {
    case FileState::Absent:
      return "absent";
    case FileState::Intact:
      return "intact";
    case FileState::Backup:
      return "backup";
    case FileState::Unreadable:
      return "unreadable";
  }
  return "?";
}
}  // namespace SyncCheck
