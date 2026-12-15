#include "LibrarySeriesOverrides.h"

#include <Logging.h>
#include <Memory.h>
#include <StoragePaths.h>

#include <algorithm>
#include <cstring>

#include "LibraryFormat.h"

namespace library {
namespace {

constexpr char PATH[] = ORBITINK_DATA_DIR "/library_series.bin";
constexpr char TMP_PATH[] = ORBITINK_DATA_DIR "/library_series.tmp";
// "LSO1" (no file identity) and "LSO2" (size only) lists were never released: read as damaged.
constexpr char MAGIC[4] = {'L', 'S', 'O', '3'};
constexpr size_t HEADER_BYTES = sizeof(MAGIC) + sizeof(uint16_t);
constexpr size_t MAX_PATH_BYTES = 1024;  // longer is a damaged file, not a path
constexpr size_t MAX_TEXT_BYTES = 255;

struct Record {
  std::string path;
  uint32_t size = 0;
  uint32_t modified = 0;  // the file's FAT modification time
  std::string series;
  std::string volume;
};

bool readExact(HalFile& file, void* out, const size_t size) {
  return size == 0 || file.read(out, size) == static_cast<int>(size);
}

bool readString(HalFile& file, std::string& out, const size_t length) {
  out.resize(length);
  return readExact(file, out.data(), length);
}

bool readRecord(HalFile& file, Record& record) {
  uint16_t pathLength = 0;
  uint8_t seriesLength = 0;
  uint8_t volumeLength = 0;
  return readExact(file, &pathLength, sizeof(pathLength)) && pathLength > 0 && pathLength <= MAX_PATH_BYTES &&
         readString(file, record.path, pathLength) && readExact(file, &record.size, sizeof(record.size)) &&
         readExact(file, &record.modified, sizeof(record.modified)) &&
         readExact(file, &seriesLength, sizeof(seriesLength)) && readString(file, record.series, seriesLength) &&
         readExact(file, &volumeLength, sizeof(volumeLength)) && readString(file, record.volume, volumeLength);
}

size_t recordBytes(const Record& record) {
  return sizeof(uint16_t) + record.path.size() + 2 * sizeof(uint32_t) + 1 + record.series.size() + 1 +
         record.volume.size();
}

bool writeRecord(HalFile& file, const Record& record) {
  const auto pathLength = static_cast<uint16_t>(record.path.size());
  const auto seriesLength = static_cast<uint8_t>(record.series.size());
  const auto volumeLength = static_cast<uint8_t>(record.volume.size());
  return file.write(&pathLength, sizeof(pathLength)) == sizeof(pathLength) &&
         file.write(record.path.data(), record.path.size()) == record.path.size() &&
         file.write(&record.size, sizeof(record.size)) == sizeof(record.size) &&
         file.write(&record.modified, sizeof(record.modified)) == sizeof(record.modified) &&
         file.write(&seriesLength, sizeof(seriesLength)) == sizeof(seriesLength) &&
         file.write(record.series.data(), record.series.size()) == record.series.size() &&
         file.write(&volumeLength, sizeof(volumeLength)) == sizeof(volumeLength) &&
         file.write(record.volume.data(), record.volume.size()) == record.volume.size();
}

// Opens the list and reads its count; false when there is none or it is damaged.
bool openList(HalFile& file, uint16_t& count) {
  if (!Storage.exists(PATH)) return false;
  file = Storage.open(PATH, O_RDONLY);
  if (!file) return false;
  char magic[sizeof(MAGIC)];
  if (!readExact(file, magic, sizeof(magic)) || memcmp(magic, MAGIC, sizeof(MAGIC)) != 0 ||
      !readExact(file, &count, sizeof(count))) {
    LOG_ERR("LIBSER", "Series list unreadable; ignored");
    file.close();
    return false;
  }
  return true;
}

bool sameEntry(const Record& a, const Record& b) {
  return a.size == b.size && a.modified == b.modified && a.series == b.series && a.volume == b.volume;
}

// What one rewrite of the list does.
struct Change {
  const Record* adds = nullptr;  // recorded books, each replacing an entry at its path
  size_t addCount = 0;
  std::string renameFrom;  // a moved book's entry, given the path renameTo
  std::string renameTo;
  bool dropCleared = false;         // forget the taken-away entries
  const uint64_t* stale = nullptr;  // forget the entries at these path hashes
  size_t staleCount = 0;
};

const Record* addFor(const Change& change, const std::string& path) {
  for (size_t i = 0; i < change.addCount; ++i) {
    if (change.adds[i].path == path) return &change.adds[i];
  }
  return nullptr;
}

bool dropped(const Change& change, const Record& record) {
  if (change.dropCleared && record.series.empty()) return true;
  if (change.staleCount == 0) return false;
  const uint64_t hash = clixPathHash(record.path.data(), record.path.size());
  return std::find(change.stale, change.stale + change.staleCount, hash) != change.stale + change.staleCount;
}

// Rewrites the list once with `change` applied: the old entries less the dropped ones and
// those the adds replace (a move's target path counts as replaced), the moved one renamed,
// then the adds: with their series, or as taken-away entries when their path had a series.
// The oldest entries go past the cap. Writes nothing when the result is the old list.
bool rewrite(const Change& change) {
  // Per add: 1 when its path is listed, 2 when that entry has a series.
  std::unique_ptr<uint8_t[]> listed;
  if (change.addCount > 0) {
    listed = makeUniqueNoThrow<uint8_t[]>(change.addCount);
    if (!listed) {
      LOG_ERR("LIBSER", "No memory to save the series list");
      return false;
    }
    std::fill(listed.get(), listed.get() + change.addCount, 0);
  }
  HalFile in;
  uint16_t count = 0;
  const bool hasList = openList(in, count);
  const auto isRenameTarget = [&change](const Record& record) {
    return !change.renameFrom.empty() && record.path == change.renameTo;
  };

  // First pass: how many old entries stay, and whether anything changes at all.
  uint16_t kept = 0;
  bool changed = false;
  if (hasList) {
    Record record;
    for (uint16_t i = 0; i < count; ++i) {
      if (!readRecord(in, record)) {
        changed = true;  // a torn tail: rewrite what was whole
        break;
      }
      if (dropped(change, record) || isRenameTarget(record)) {
        changed = true;
        continue;
      }
      if (const Record* add = addFor(change, record.path)) {
        listed[add - change.adds] = record.series.empty() ? 1 : 2;
        if (!sameEntry(*add, record)) changed = true;
        continue;
      }
      if (!change.renameFrom.empty() && record.path == change.renameFrom) changed = true;
      ++kept;
    }
    in.seekSet(HEADER_BYTES);
  }
  // An add is written with its series, or empty over an entry that had one.
  size_t addsWritten = 0;
  for (size_t i = 0; i < change.addCount; ++i) {
    const bool withSeries = !change.adds[i].series.empty();
    if (withSeries || listed[i] == 2) ++addsWritten;
    if (withSeries && listed[i] == 0) changed = true;
  }
  if (!changed) {
    if (hasList) in.close();
    return true;
  }

  HalFile out = Storage.open(TMP_PATH, O_WRONLY | O_CREAT | O_TRUNC);
  if (!out) {
    if (hasList) in.close();
    LOG_ERR("LIBSER", "Cannot write the series list");
    return false;
  }
  uint16_t written = 0;
  bool ok = out.write(MAGIC, sizeof(MAGIC)) == sizeof(MAGIC) && out.write(&written, sizeof(written)) == sizeof(written);
  const size_t room = SERIES_OVERRIDES_MAX_ENTRIES > addsWritten ? SERIES_OVERRIDES_MAX_ENTRIES - addsWritten : 0;
  size_t skip = kept > room ? kept - room : 0;
  if (hasList && ok) {
    Record record;
    for (uint16_t i = 0; i < count && ok; ++i) {
      if (!readRecord(in, record)) break;
      if (dropped(change, record) || isRenameTarget(record) || addFor(change, record.path)) continue;
      if (skip > 0) {
        --skip;
        continue;
      }
      if (!change.renameFrom.empty() && record.path == change.renameFrom) record.path = change.renameTo;
      ok = writeRecord(out, record);
      ++written;
    }
  }
  if (hasList) in.close();
  for (size_t i = 0; i < change.addCount && ok; ++i) {
    if (change.adds[i].series.empty() && listed[i] != 2) continue;
    ok = writeRecord(out, change.adds[i]);
    ++written;
  }
  ok = ok && out.seekSet(sizeof(MAGIC)) && out.write(&written, sizeof(written)) == sizeof(written);
  ok = out.close() && ok;
  if (!ok || (Storage.exists(PATH) && !Storage.remove(PATH)) || !Storage.rename(TMP_PATH, PATH)) {
    LOG_ERR("LIBSER", "Cannot save the series list");
    Storage.remove(TMP_PATH);
    return false;
  }
  return true;
}

std::string clip(const std::string& text) {
  return text.size() > MAX_TEXT_BYTES ? text.substr(0, MAX_TEXT_BYTES) : text;
}

// The size and modification time of the book at `path`; false when there is no such file.
bool bookIdentity(const std::string& path, uint32_t& size, uint32_t& modified) {
  HalFile file = Storage.open(path.c_str(), O_RDONLY);
  if (!file) return false;
  const bool isFile = !file.isDirectory();
  size = static_cast<uint32_t>(file.fileSize());
  modified = file.modificationTime();
  file.close();
  return isFile;
}

}  // namespace

bool setSeriesOverrides(const SeriesOverride* overrides, const size_t count) {
  if (count == 0) return true;
  auto records = makeUniqueNoThrow<Record[]>(count);
  if (!records) {
    LOG_ERR("LIBSER", "No memory for %u series entries", static_cast<unsigned>(count));
    return false;
  }
  size_t used = 0;
  bool ok = true;
  for (size_t i = 0; i < count; ++i) {
    const SeriesOverride& entry = overrides[i];
    Record& record = records[used];
    if (entry.path.empty() || entry.path.size() > MAX_PATH_BYTES ||
        !bookIdentity(entry.path, record.size, record.modified)) {
      LOG_ERR("LIBSER", "No book at %s to record its series", entry.path.c_str());
      ok = false;
      continue;
    }
    record.path = entry.path;
    record.series = clip(entry.series);
    record.volume = clip(entry.volume);
    ++used;
  }
  Change change;
  change.adds = records.get();
  change.addCount = used;
  return rewrite(change) && ok;
}

bool setSeriesOverride(const std::string& path, const std::string& series, const std::string& volume) {
  const SeriesOverride entry{path, series, volume};
  return setSeriesOverrides(&entry, 1);
}

void relocateSeriesOverride(const std::string& oldPath, const std::string& newPath) {
  if (oldPath == newPath || newPath.empty() || newPath.size() > MAX_PATH_BYTES || !Storage.exists(PATH)) return;
  Change change;
  change.renameFrom = oldPath;
  change.renameTo = newPath;
  rewrite(change);
}

void pruneSeriesOverrides(const bool dropCleared, const uint64_t* stale, const size_t staleCount) {
  if (!Storage.exists(PATH)) return;
  Change change;
  change.dropCleared = dropCleared;
  change.stale = stale;
  change.staleCount = staleCount;
  rewrite(change);
}

bool SeriesOverrides::load() {
  close();
  uint16_t count = 0;
  if (!openList(file_, count) || count == 0) return false;
  count = std::min(count, SERIES_OVERRIDES_MAX_ENTRIES);
  // 16 bytes a book, 32 KiB at the cap: the list's size, not the library's.
  slots_ = makeUniqueNoThrow<Slot[]>(count);
  if (!slots_) {
    LOG_ERR("LIBSER", "No memory for %u series entries", static_cast<unsigned>(count));
    file_.close();
    return false;
  }
  Record record;
  uint32_t offset = HEADER_BYTES;
  for (uint16_t i = 0; i < count; ++i) {
    if (!readRecord(file_, record)) break;
    slots_[count_++] = {clixPathHash(record.path.data(), record.path.size()), offset};
    if (record.series.empty()) hasCleared_ = true;
    offset += static_cast<uint32_t>(recordBytes(record));
  }
  // A path listed twice keeps its last entry: stable sort, then find() takes the last match.
  std::stable_sort(slots_.get(), slots_.get() + count_, [](const Slot& a, const Slot& b) { return a.hash < b.hash; });
  return count_ > 0;
}

bool SeriesOverrides::find(const std::string& path, const uint32_t fileSize, const uint32_t modified,
                           std::string& series, std::string& volume) {
  if (count_ == 0) return false;
  const uint64_t hash = clixPathHash(path.data(), path.size());
  const Slot* end = slots_.get() + count_;
  const Slot* begin = slots_.get();
  const Slot* first = std::lower_bound(begin, end, hash, [](const Slot& s, uint64_t h) { return s.hash < h; });
  const Slot* last = std::upper_bound(first, end, hash, [](uint64_t h, const Slot& s) { return h < s.hash; });
  for (const Slot* slot = last; slot != first;) {
    --slot;
    Record record;
    if (!file_.seekSet(slot->offset) || !readRecord(file_, record) || record.path != path) continue;
    if (record.size != fileSize || record.modified != modified) {
      // Another file than the one recorded (deleted, then another book put there).
      LOG_DBG("LIBSER", "Series entry for %s is for another file; ignored", path.c_str());
      if (staleCount_ < MAX_STALE) stale_[staleCount_++] = hash;
      return false;
    }
    series = std::move(record.series);
    volume = std::move(record.volume);
    return true;
  }
  return false;
}

void SeriesOverrides::close() {
  if (file_) file_.close();
  slots_.reset();
  count_ = 0;
  hasCleared_ = false;
}

}  // namespace library
