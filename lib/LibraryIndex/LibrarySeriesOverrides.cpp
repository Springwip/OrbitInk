#include "LibrarySeriesOverrides.h"

#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstring>

#include "LibraryFormat.h"

namespace library {
namespace {

constexpr char PATH[] = "/.crosspoint/library_series.bin";
constexpr char TMP_PATH[] = "/.crosspoint/library_series.tmp";
constexpr char MAGIC[4] = {'L', 'S', 'O', '1'};
constexpr size_t HEADER_BYTES = sizeof(MAGIC) + sizeof(uint16_t);
constexpr size_t MAX_PATH_BYTES = 1024;  // longer is a damaged file, not a path
constexpr size_t MAX_TEXT_BYTES = 255;

struct Record {
  std::string path;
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
         readString(file, record.path, pathLength) && readExact(file, &seriesLength, sizeof(seriesLength)) &&
         readString(file, record.series, seriesLength) && readExact(file, &volumeLength, sizeof(volumeLength)) &&
         readString(file, record.volume, volumeLength);
}

bool writeRecord(HalFile& file, const std::string& path, const std::string& series, const std::string& volume) {
  const auto pathLength = static_cast<uint16_t>(path.size());
  const auto seriesLength = static_cast<uint8_t>(series.size());
  const auto volumeLength = static_cast<uint8_t>(volume.size());
  return file.write(&pathLength, sizeof(pathLength)) == sizeof(pathLength) &&
         file.write(path.data(), path.size()) == path.size() &&
         file.write(&seriesLength, sizeof(seriesLength)) == sizeof(seriesLength) &&
         file.write(series.data(), series.size()) == series.size() &&
         file.write(&volumeLength, sizeof(volumeLength)) == sizeof(volumeLength) &&
         file.write(volume.data(), volume.size()) == volume.size();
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

// Copies the list without `dropPath` (empty: drop nothing) and, with `dropCleared`, without
// the entries whose series was taken away, renamed `renameFrom` -> `renameTo` when given, then
// appends `add`: with its series, or as a taken-away entry when the dropped path had a series.
// The oldest entries go past the cap.
bool rewrite(const std::string& dropPath, const std::string& renameFrom, const std::string& renameTo, const Record* add,
             const bool dropCleared = false) {
  HalFile in;
  uint16_t count = 0;
  const bool hasList = openList(in, count);
  HalFile out = Storage.open(TMP_PATH, O_WRONLY | O_CREAT | O_TRUNC);
  if (!out) {
    if (hasList) in.close();
    LOG_ERR("LIBSER", "Cannot write the series list");
    return false;
  }
  uint16_t written = 0;
  bool ok = out.write(MAGIC, sizeof(MAGIC)) == sizeof(MAGIC) && out.write(&written, sizeof(written)) == sizeof(written);
  const uint16_t room = SERIES_OVERRIDES_MAX_ENTRIES - (add ? 1 : 0);
  // Records kept from the old list: all but the dropped one, then only the newest `room`.
  uint16_t kept = 0;
  bool hadSeries = false;
  if (hasList && ok) {
    Record record;
    for (uint16_t i = 0; i < count && ok; ++i) {
      if (!readRecord(in, record)) break;  // a torn tail: keep what was whole
      if (record.path != dropPath && !(dropCleared && record.series.empty())) ++kept;
    }
    in.seekSet(HEADER_BYTES);
    uint16_t skip = kept > room ? kept - room : 0;
    for (uint16_t i = 0; i < count && ok; ++i) {
      if (!readRecord(in, record)) break;
      if (record.path == dropPath) {
        hadSeries = !record.series.empty();
        continue;
      }
      if (dropCleared && record.series.empty()) continue;
      if (skip > 0) {
        --skip;
        continue;
      }
      if (!renameFrom.empty() && record.path == renameFrom) record.path = renameTo;
      ok = writeRecord(out, record.path, record.series, record.volume);
      ++written;
    }
  }
  if (hasList) in.close();
  if (ok && add && (!add->series.empty() || hadSeries)) {
    ok = writeRecord(out, add->path, add->series, add->volume);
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

}  // namespace

bool setSeriesOverride(const std::string& path, const std::string& series, const std::string& volume) {
  if (path.empty() || path.size() > MAX_PATH_BYTES) return false;
  const Record record{path, clip(series), clip(volume)};
  return rewrite(path, std::string(), std::string(), &record);
}

void relocateSeriesOverride(const std::string& oldPath, const std::string& newPath) {
  if (oldPath == newPath || newPath.empty() || newPath.size() > MAX_PATH_BYTES || !Storage.exists(PATH)) return;
  rewrite(newPath, oldPath, newPath, nullptr);
}

void removeSeriesOverride(const std::string& path) {
  if (!Storage.exists(PATH)) return;
  const Record cleared{path, std::string(), std::string()};
  rewrite(path, std::string(), std::string(), &cleared);
}

void dropClearedSeriesOverrides() {
  if (!Storage.exists(PATH)) return;
  rewrite(std::string(), std::string(), std::string(), nullptr, /*dropCleared=*/true);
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
    offset += static_cast<uint32_t>(sizeof(uint16_t) + record.path.size() + 1 + record.series.size() + 1 +
                                    record.volume.size());
  }
  // A path listed twice keeps its last entry: stable sort, then find() takes the last match.
  std::stable_sort(slots_.get(), slots_.get() + count_, [](const Slot& a, const Slot& b) { return a.hash < b.hash; });
  return count_ > 0;
}

bool SeriesOverrides::find(const std::string& path, std::string& series, std::string& volume) {
  if (count_ == 0) return false;
  const uint64_t hash = clixPathHash(path.data(), path.size());
  const Slot* end = slots_.get() + count_;
  const Slot* begin = slots_.get();
  const Slot* first = std::lower_bound(begin, end, hash, [](const Slot& s, uint64_t h) { return s.hash < h; });
  const Slot* last = std::upper_bound(first, end, hash, [](uint64_t h, const Slot& s) { return h < s.hash; });
  for (const Slot* slot = last; slot != first;) {
    --slot;
    Record record;
    if (file_.seekSet(slot->offset) && readRecord(file_, record) && record.path == path) {
      series = std::move(record.series);
      volume = std::move(record.volume);
      return true;
    }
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
