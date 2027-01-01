#include "ImageFolderIndex.h"

#include <Arduino.h>
#include <Bitmap.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <OwnedFileSwap.h>
#include <StoragePaths.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string_view>

#include "CrossPointState.h"
#include "SleepImageDeck.h"

namespace ImageFolderIndex {
namespace {

// Shared by sleep-image and boot-screen folders: both are small, infrequently
// rebuilt rotations, so one cache directory (keyed by a hash of each indexed
// folder's path) is simpler than splitting per subsystem. The name predates
// the boot-screen use and is kept to avoid orphaning existing sleep caches.
constexpr char INDEX_DIR[] = ORBITINK_DATA_DIR "/sleep-image-index";
constexpr char INDEX_MAGIC[] = {'C', 'S', 'I', 'X'};
constexpr uint8_t INDEX_VERSION = 2;
constexpr uint8_t FLAG_INCLUDE_PNG = 1 << 0;
constexpr uint8_t FLAG_VALIDATED = 1 << 1;
constexpr uint8_t FLAG_INCLUDE_JPEG = 1 << 2;
constexpr size_t MAX_FILENAME_LENGTH = 255;
constexpr size_t NAME_BUFFER_SIZE = MAX_FILENAME_LENGTH + 1;
constexpr size_t MAX_CACHE_PATH = 128;
constexpr uint16_t MAX_RECORDS = UINT16_MAX;
// Upper bound for a caller's recent-history window; callers pass their own
// buffer/capacity, this only sizes chooseIndex()'s scratch array.
constexpr uint8_t MAX_RECENT_WINDOW = 32;

#pragma pack(push, 1)
struct IndexHeader {
  char magic[sizeof(INDEX_MAGIC)];
  uint8_t version;
  uint8_t flags;
  uint16_t pathLength;
  uint16_t recordCount;
  uint16_t recordSize;
  uint32_t recordsOffset;
  uint64_t fingerprint;
};

// A fixed-size record keeps the cache seekable without retaining a directory
// vector in RAM. The build path holds one record on the heap and reuses it.
struct IndexRecord {
  uint16_t nameLength;
  uint8_t flags;
  uint8_t reserved;
  char name[NAME_BUFFER_SIZE];
};
#pragma pack(pop)

// An open index, where it is stored and its header.
struct IndexFile {
  HalFile file;
  IndexHeader header{};
  char path[MAX_CACHE_PATH] = {};
};

static_assert(sizeof(IndexRecord) == sizeof(uint16_t) + 2 + NAME_BUFFER_SIZE, "image index record packing");

uint64_t fnv1a64(std::string_view value) {
  uint64_t hash = 1469598103934665603ULL;
  for (const unsigned char byte : value) {
    hash ^= byte;
    hash *= 1099511628211ULL;
  }
  return hash;
}

constexpr uint8_t formatFlags(const Formats formats) {
  return formats == Formats::Bmp      ? 0
         : formats == Formats::BmpPng ? FLAG_INCLUDE_PNG
                                      : FLAG_INCLUDE_PNG | FLAG_INCLUDE_JPEG;
}

bool isCandidate(const FsFile& file, const std::string_view name, const Formats formats) {
  return !file.isDirectory() && !name.empty() && name.front() != '.' &&
         (FsHelpers::hasBmpExtension(name) || (formats != Formats::Bmp && FsHelpers::hasPngExtension(name)) ||
          (formats == Formats::All && FsHelpers::hasJpgExtension(name)));
}

void fingerprintEntry(uint64_t& fingerprint, FsFile& file, const std::string_view name) {
  // Order matters: deck bits refer to positions in the index. Include metadata
  // so replacing a previously invalid image also refreshes a validated index.
  fingerprint ^= fnv1a64(name);
  fingerprint *= 1099511628211ULL;
  fingerprint ^= file.fileSize64();
  fingerprint *= 1099511628211ULL;
  fingerprint ^= file.modificationTime();
  fingerprint *= 1099511628211ULL;
}

bool folderFingerprint(const std::string& directory, const Formats formats, uint64_t& fingerprint) {
  FsFile dir = Storage.open(directory.c_str());
  if (!dir || !dir.isDirectory()) {
    dir.close();
    LOG_ERR("IMGIDX", "Cannot scan sleep folder: %s", directory.c_str());
    return false;
  }
  char name[NAME_BUFFER_SIZE];
  fingerprint = 1469598103934665603ULL;
  uint32_t scanned = 0;
  for (auto file = dir.openNextFile(); file; file = dir.openNextFile()) {
    const size_t length = file.getName(name, sizeof(name));
    if (length > 0 && length <= MAX_FILENAME_LENGTH && isCandidate(file, std::string_view(name, length), formats)) {
      fingerprintEntry(fingerprint, file, std::string_view(name, length));
    }
    file.close();
    if ((++scanned & 0xFF) == 0) delay(1);
  }
  const bool failed = FsHelpers::directoryIterationFailed(dir);
  dir.close();
  if (failed) LOG_ERR("IMGIDX", "Sleep folder scan failed before EOF: %s", directory.c_str());
  return !failed;
}

bool pathHasPrefix(std::string_view path, std::string_view folder, const bool ignoreCase = false) {
  if (folder.empty()) return false;
  if (path.size() < folder.size()) return false;
  for (size_t i = 0; i < folder.size(); ++i) {
    const char pathChar = path[i];
    const char folderChar = folder[i];
    if (ignoreCase ? tolower(static_cast<unsigned char>(pathChar)) != tolower(static_cast<unsigned char>(folderChar))
                   : pathChar != folderChar) {
      return false;
    }
  }
  return path.size() == folder.size() || path[folder.size()] == '/';
}

bool pathsIntersect(std::string_view a, std::string_view b) { return pathHasPrefix(a, b) || pathHasPrefix(b, a); }

// Folders this module indexes: the configurable sleep-image folder plus the
// two fixed-name folders (sleep and boot-screen). Boot-screen has no
// configurable folder, unlike sleep's preferredSleepFolderPath.
bool isTrackedImageFolderPath(std::string_view path) {
  if (path.empty()) return false;
  const auto& preferredSleep = APP_STATE.preferredSleepFolderPath;
  return pathsIntersect(path, preferredSleep) || pathHasPrefix(path, "/.sleep", true) ||
         pathHasPrefix("/.sleep", path, true) || pathHasPrefix(path, "/sleep", true) ||
         pathHasPrefix("/sleep", path, true) || pathHasPrefix(path, "/.bootscreen", true) ||
         pathHasPrefix("/.bootscreen", path, true) || pathHasPrefix(path, "/bootscreen", true) ||
         pathHasPrefix("/bootscreen", path, true);
}

bool makeCachePath(const std::string& directory, const Formats formats, char* output, const size_t outputSize) {
  const uint64_t hash = fnv1a64(directory);
  const int written =
      snprintf(output, outputSize, "%s/%016llx-%s.idx", INDEX_DIR, static_cast<unsigned long long>(hash),
               formats == Formats::Bmp      ? "bmp"
               : formats == Formats::BmpPng ? "all"
                                            : "pictures");
  return written > 0 && static_cast<size_t>(written) < outputSize;
}

bool readExact(HalFile& file, void* buffer, const size_t size) {
  return file.read(buffer, size) == static_cast<int>(size);
}

bool writeExact(HalFile& file, const void* buffer, const size_t size) { return file.write(buffer, size) == size; }

bool headerMatches(const IndexHeader& header, const std::string& directory, const Formats formats,
                   const bool requireValidated) {
  return memcmp(header.magic, INDEX_MAGIC, sizeof(INDEX_MAGIC)) == 0 && header.version == INDEX_VERSION &&
         (header.flags & (FLAG_INCLUDE_PNG | FLAG_INCLUDE_JPEG)) == formatFlags(formats) &&
         (!requireValidated || (header.flags & FLAG_VALIDATED) != 0) && header.pathLength == directory.size() &&
         header.recordSize == sizeof(IndexRecord) && header.recordsOffset == sizeof(IndexHeader) + header.pathLength &&
         header.recordCount <= MAX_RECORDS;
}

bool openValidIndex(const std::string& directory, const Formats formats, const bool requireValidated,
                    IndexFile& index) {
  if (!makeCachePath(directory, formats, index.path, sizeof(index.path))) return false;
  if (!OwnedFileSwap::recover(index.path)) return false;
  index.file = Storage.open(index.path);
  if (!index.file) return false;

  HalFile& file = index.file;
  IndexHeader& header = index.header;
  if (!readExact(file, &header, sizeof(header)) || !headerMatches(header, directory, formats, requireValidated)) {
    file.close();
    return false;
  }

  char pathBuffer[NAME_BUFFER_SIZE] = {};
  if (header.pathLength >= sizeof(pathBuffer) || !readExact(file, pathBuffer, header.pathLength) ||
      memcmp(pathBuffer, directory.data(), header.pathLength) != 0) {
    file.close();
    return false;
  }

  const uint64_t expectedSize =
      static_cast<uint64_t>(header.recordsOffset) + static_cast<uint64_t>(header.recordCount) * sizeof(IndexRecord);
  if (file.fileSize64() != expectedSize) {
    file.close();
    return false;
  }
  return true;
}

bool readRecordName(HalFile& file, const IndexHeader& header, const uint16_t index, std::string& name, bool& isPng) {
  if (index >= header.recordCount) return false;
  const uint64_t offset =
      static_cast<uint64_t>(header.recordsOffset) + static_cast<uint64_t>(index) * sizeof(IndexRecord);
  if (!file.seek64(offset)) return false;

  uint16_t nameLength = 0;
  uint8_t flags = 0;
  uint8_t reserved = 0;
  if (!readExact(file, &nameLength, sizeof(nameLength)) || !readExact(file, &flags, sizeof(flags)) ||
      !readExact(file, &reserved, sizeof(reserved)) || nameLength == 0 || nameLength > MAX_FILENAME_LENGTH) {
    return false;
  }

  name.assign(NAME_BUFFER_SIZE, '\0');
  if (!readExact(file, name.data(), NAME_BUFFER_SIZE) || name[nameLength] != '\0') return false;
  name.resize(nameLength);
  isPng = (flags & 1) != 0;
  return isPng ? FsHelpers::hasPngExtension(name)
               : FsHelpers::hasBmpExtension(name) || FsHelpers::hasJpgExtension(name);
}

bool cacheRecordExists(const std::string& directory, const std::string& name) {
  std::string path = directory;
  if (path.back() != '/') path += '/';
  path += name;
  return Storage.exists(path.c_str());
}

uint16_t chooseIndex(const uint16_t recordCount, const uint16_t* recentIndices, const uint8_t recentCapacity,
                     const uint8_t recentPos, const uint8_t recentFill, const uint8_t recentWindow) {
  if (recordCount == 0) return 0;

  std::array<uint16_t, MAX_RECENT_WINDOW> recent{};
  uint8_t recentCount = 0;
  const uint8_t effectiveWindow =
      static_cast<uint8_t>(std::min({recentWindow, recentFill, recentCapacity, MAX_RECENT_WINDOW}));
  for (uint8_t i = 0; i < effectiveWindow; ++i) {
    const uint8_t slot = static_cast<uint8_t>((recentPos + recentCapacity - 1 - i) % recentCapacity);
    const uint16_t index = recentIndices[slot];
    if (index >= recordCount ||
        std::find(recent.begin(), recent.begin() + recentCount, index) != recent.begin() + recentCount) {
      continue;
    }
    recent[recentCount++] = index;
  }

  std::sort(recent.begin(), recent.begin() + recentCount);
  if (recentCount >= recordCount) return static_cast<uint16_t>(random(recordCount));

  const uint16_t nonRecentCount = static_cast<uint16_t>(recordCount - recentCount);
  uint16_t rank = static_cast<uint16_t>(random(nonRecentCount));
  for (uint8_t i = 0; i < recentCount; ++i) {
    if (recent[i] <= rank) {
      ++rank;
    } else {
      break;
    }
  }
  return rank;
}

// Adds the image to the index after its predecessors. A file that is not one, or a BMP whose
// requested check fails, is passed over; false is only for a card that cannot be written.
bool indexEntry(FsFile& file, const Formats formats, IndexRecord& record, HalFile& output, IndexHeader& header) {
  memset(&record, 0, sizeof(record));
  const size_t nameLength = file.getName(record.name, sizeof(record.name));
  if (nameLength == 0 || nameLength > MAX_FILENAME_LENGTH) return true;
  const std::string_view name(record.name, nameLength);
  if (!isCandidate(file, name, formats)) return true;
  fingerprintEntry(header.fingerprint, file, name);

  if ((header.flags & FLAG_VALIDATED) != 0 && FsHelpers::hasBmpExtension(name)) {
    Bitmap bitmap(file);
    if (bitmap.parseHeaders() != BmpReaderError::Ok) return true;
  }
  if (header.recordCount >= MAX_RECORDS) return true;
  record.nameLength = static_cast<uint16_t>(nameLength);
  record.flags = FsHelpers::hasPngExtension(name) ? 1 : 0;
  if (!writeExact(output, &record, sizeof(record))) return false;
  ++header.recordCount;
  return true;
}

// The whole index of a folder: the header is written again at the end, with the record count.
bool writeIndex(const std::string& directory, const Formats formats, IndexHeader& header, HalFile& output) {
  auto record = makeUniqueNoThrow<IndexRecord>();
  if (!record) {
    LOG_ERR("IMGIDX", "Index scratch allocation failed");
    return false;
  }
  if (!writeExact(output, &header, sizeof(header)) || !writeExact(output, directory.data(), directory.size())) {
    return false;
  }

  FsFile folder = Storage.open(directory.c_str());
  if (!folder || !folder.isDirectory()) return false;
  bool written = true;
  uint32_t scanned = 0;
  for (auto file = folder.openNextFile(); file && written; file = folder.openNextFile()) {
    written = indexEntry(file, formats, *record, output, header);
    file.close();
    if ((++scanned & 0xFF) == 0) delay(1);
  }
  const bool iterationFailed = FsHelpers::directoryIterationFailed(folder);
  folder.close();
  if (!written) return false;
  if (iterationFailed) {
    LOG_ERR("IMGIDX", "Directory index build failed before EOF: %s", directory.c_str());
    return false;
  }
  return output.seek(0) && writeExact(output, &header, sizeof(header)) && output.sync();
}

bool buildIndex(const std::string& directory, const Formats formats, const bool validateBmpHeaders) {
  if (!Storage.ensureDirectoryExists(ORBITINK_DATA_DIR) || !Storage.ensureDirectoryExists(INDEX_DIR)) {
    LOG_ERR("IMGIDX", "Cannot create image index directory");
    return false;
  }
  char cachePath[MAX_CACHE_PATH] = {};
  char tempPath[MAX_CACHE_PATH] = {};
  if (directory.size() > MAX_FILENAME_LENGTH || !makeCachePath(directory, formats, cachePath, sizeof(cachePath))) {
    return false;
  }
  const int tempWritten = snprintf(tempPath, sizeof(tempPath), "%s.tmp", cachePath);
  if (tempWritten <= 0 || static_cast<size_t>(tempWritten) >= sizeof(tempPath)) return false;

  IndexHeader header{};
  memcpy(header.magic, INDEX_MAGIC, sizeof(INDEX_MAGIC));
  header.version = INDEX_VERSION;
  header.flags = formatFlags(formats);
  header.flags |= validateBmpHeaders ? FLAG_VALIDATED : 0;
  header.pathLength = static_cast<uint16_t>(directory.size());
  header.recordSize = sizeof(IndexRecord);
  header.recordsOffset = sizeof(IndexHeader) + header.pathLength;
  header.fingerprint = 1469598103934665603ULL;

  HalFile output;
  if (!Storage.openFileForWrite("IMGIDX", tempPath, output)) {
    LOG_ERR("IMGIDX", "Cannot open cache temp file: %s", tempPath);
    return false;
  }
  const bool written = writeIndex(directory, formats, header, output);
  // Close before removing: deleting a still-open file is not safe on SdFat.
  if (!output.close() || !written || !OwnedFileSwap::publish(cachePath, tempPath)) {
    Storage.remove(tempPath);
    return false;
  }
  return true;
}

bool selectFromCache(const std::string& directory, const bool includePng, const bool validateBmpHeaders,
                     const uint16_t* recentIndices, const uint8_t recentCapacity, const uint8_t recentPos,
                     const uint8_t recentFill, const uint8_t recentWindow, Selection& selection,
                     const bool allowRebuild) {
  const Formats formats = includePng ? Formats::BmpPng : Formats::Bmp;
  IndexFile index;
  HalFile& cache = index.file;
  const IndexHeader& header = index.header;
  if (!openValidIndex(directory, formats, validateBmpHeaders, index)) {
    if (!allowRebuild || !buildIndex(directory, formats, validateBmpHeaders)) return false;
    if (!openValidIndex(directory, formats, validateBmpHeaders, index)) return false;
  }

  const uint16_t selectedIndex =
      chooseIndex(header.recordCount, recentIndices, recentCapacity, recentPos, recentFill, recentWindow);
  std::string filename;
  bool isPng = false;
  if (!readRecordName(cache, header, selectedIndex, filename, isPng)) {
    cache.close();
    if (!allowRebuild || !buildIndex(directory, formats, validateBmpHeaders) ||
        !openValidIndex(directory, formats, validateBmpHeaders, index)) {
      return false;
    }
    const uint16_t rebuiltIndex =
        chooseIndex(header.recordCount, recentIndices, recentCapacity, recentPos, recentFill, recentWindow);
    if (!readRecordName(cache, header, rebuiltIndex, filename, isPng)) {
      cache.close();
      return false;
    }
    selection.index = rebuiltIndex;
  } else {
    selection.index = selectedIndex;
  }
  cache.close();

  selection.path = directory;
  if (selection.path.back() != '/') selection.path += '/';
  selection.path += filename;
  selection.isPng = isPng;
  if (cacheRecordExists(directory, filename)) return true;

  // The card can be changed outside the firmware, so an otherwise valid index
  // may point at a deleted or renamed entry. Rebuild once before giving the
  // caller a chance to use its safe legacy fallback.
  if (!allowRebuild || !buildIndex(directory, formats, validateBmpHeaders) ||
      !openValidIndex(directory, formats, validateBmpHeaders, index)) {
    return false;
  }

  const uint16_t rebuiltIndex =
      chooseIndex(header.recordCount, recentIndices, recentCapacity, recentPos, recentFill, recentWindow);
  if (!readRecordName(cache, header, rebuiltIndex, filename, isPng)) {
    cache.close();
    return false;
  }
  cache.close();
  selection.index = rebuiltIndex;
  selection.path = directory;
  if (selection.path.back() != '/') selection.path += '/';
  selection.path += filename;
  selection.isPng = isPng;
  return cacheRecordExists(directory, filename);
}

// The index of the folder as it is now.
bool openCurrentIndex(const std::string& directory, const Formats formats, IndexFile& index) {
  uint64_t fingerprint = 0;
  // There is no reliable FAT notification for external writes. Walk metadata
  // on each sleep so direct card copies are visible on the very next pick;
  // image contents/headers are still read only on rebuild or render failure.
  if (!folderFingerprint(directory, formats, fingerprint)) return false;
  // Sleep retries filter the same stable collection instead of rebuilding a
  // smaller validated/BMP-only index and forgetting already displayed cards.
  if (openValidIndex(directory, formats, false, index)) {
    if (index.header.fingerprint == fingerprint && (index.header.flags & FLAG_VALIDATED) == 0) return true;
    index.file.close();
  }
  if (buildIndex(directory, formats, false) && openValidIndex(directory, formats, false, index)) return true;
  LOG_ERR("IMGIDX", "Cannot refresh sleep image index: %s", directory.c_str());
  return false;
}

bool bmpHeadersAreValid(const std::string& path) {
  FsFile image = Storage.open(path.c_str());
  if (!image) return false;
  Bitmap bitmap(image);
  const bool valid = bitmap.parseHeaders() == BmpReaderError::Ok;
  image.close();
  return valid;
}

// Error-path filter only, one extra bit per image (max 8192 bytes), rather
// than a filename vector or a large task-stack buffer. Reused for the draw.
bool retryCandidates(const std::string& directory, IndexFile& index, const bool validateBmpHeaders, const bool bmpOnly,
                     std::unique_ptr<uint8_t[]>& eligible) {
  const uint16_t count = index.header.recordCount;
  const size_t bytes = (static_cast<size_t>(count) + 7) / 8;
  eligible = makeUniqueNoThrow<uint8_t[]>(bytes);
  if (!eligible) {
    LOG_ERR("IMGIDX", "Cannot allocate %u bytes for sleep retry filter", static_cast<unsigned>(bytes));
    return false;
  }
  std::string filename;
  filename.reserve(NAME_BUFFER_SIZE);
  // First the BMPs with valid headers, then without the PNGs. In between, skip only
  // known-malformed BMPs: a BMP-only retry must leave untried PNGs available for
  // subsequent draws in the normal overlay collection.
  for (const bool checkHeaders : {true, false}) {
    if (checkHeaders ? !validateBmpHeaders : !bmpOnly) continue;
    for (uint32_t i = 0; i < count; ++i) {
      bool isPng = false;
      if (!readRecordName(index.file, index.header, static_cast<uint16_t>(i), filename, isPng)) {
        LOG_ERR("IMGIDX", "Cannot read sleep retry candidate");
        invalidate();
        return false;
      }
      const uint8_t bit = 1u << (i % 8);
      if (!checkHeaders) {
        if (isPng) eligible[i / 8] &= ~bit;
        if (!isPng && !validateBmpHeaders) eligible[i / 8] |= bit;
      } else if (!FsHelpers::hasBmpExtension(filename) || bmpHeadersAreValid(directory + '/' + filename)) {
        eligible[i / 8] |= bit;
      }
    }
    if (checkHeaders && !SleepImageDeck::skipInvalid(index.path, index.header.fingerprint, count, eligible.get())) {
      return false;
    }
  }
  return true;
}

}  // namespace

bool resolveBootScreenDirectory(std::string& directory) {
  char resolvedPath[256] = {};  // FAT long filenames are at most 255 bytes.
  if (!FsHelpers::resolveRootDirectoryIgnoreCase("/.bootscreen", resolvedPath, sizeof(resolvedPath)) &&
      !FsHelpers::resolveRootDirectoryIgnoreCase("/bootscreen", resolvedPath, sizeof(resolvedPath))) {
    return false;
  }

  directory = resolvedPath;
  return true;
}

bool select(const std::string& directory, const bool includePng, const bool validateBmpHeaders,
            const uint16_t* recentIndices, const uint8_t recentCapacity, const uint8_t recentPos,
            const uint8_t recentFill, const uint8_t recentWindow, Selection& selection) {
  selection = Selection{};
  if (directory.empty() || directory.size() > MAX_FILENAME_LENGTH) return false;

  // A normal selection may use an existing index. A missing entry triggers one
  // rebuild, which catches deletions and renames without a directory walk on
  // every selection. A second miss falls back to the caller's legacy scan.
  if (selectFromCache(directory, includePng, validateBmpHeaders, recentIndices, recentCapacity, recentPos, recentFill,
                      recentWindow, selection, true))
    return true;

  invalidate();
  return false;
}

bool selectShuffled(const std::string& directory, const Formats formats, const bool validateBmpHeaders,
                    Selection& selection, const bool bmpOnly) {
  selection = Selection{};
  if (directory.empty() || directory.size() > MAX_FILENAME_LENGTH) return false;

  IndexFile index;
  if (!openCurrentIndex(directory, formats, index)) return false;
  if (index.header.recordCount == 0) {
    index.file.close();
    selection.noEligibleRemaining = true;
    return false;
  }
  std::unique_ptr<uint8_t[]> eligible;
  if ((validateBmpHeaders || bmpOnly) && !retryCandidates(directory, index, validateBmpHeaders, bmpOnly, eligible)) {
    index.file.close();
    return false;
  }
  const auto result = SleepImageDeck::select(index.path, index.header.fingerprint, index.header.recordCount,
                                             selection.index, eligible.get());
  if (result != SleepImageDeck::Result::Selected) {
    index.file.close();
    selection.noEligibleRemaining = result == SleepImageDeck::Result::NoEligible;
    return false;
  }
  std::string filename;
  const bool read = readRecordName(index.file, index.header, selection.index, filename, selection.isPng);
  index.file.close();
  if (!read || !cacheRecordExists(directory, filename)) {
    LOG_ERR("IMGIDX", "Sleep image index entry is unavailable: %s", directory.c_str());
    invalidate();
    return false;
  }
  selection.path = directory;
  if (selection.path.back() != '/') selection.path += '/';
  selection.path += filename;
  selection.indexPath = index.path;
  selection.fingerprint = index.header.fingerprint;
  selection.count = index.header.recordCount;
  return true;
}

bool recordSleepAttempt(const Selection& selection, const bool displayed) {
  if (selection.indexPath.empty()) return true;
  return SleepImageDeck::recordAttempt(selection.indexPath.c_str(), selection.fingerprint, selection.count,
                                       selection.index, displayed);
}

void invalidate() {
  FsFile dir = Storage.open(INDEX_DIR);
  if (!dir) return;
  char name[NAME_BUFFER_SIZE];
  for (auto file = dir.openNextFile(); file; file = dir.openNextFile()) {
    const size_t length = file.getName(name, sizeof(name));
    const bool remove = !file.isDirectory() && length > 0 && length <= MAX_FILENAME_LENGTH &&
                        FsHelpers::checkFileExtension(std::string_view(name, length), ".idx");
    file.close();
    // Keep deck checkpoints: an unchanged folder resumes its rotation after
    // USB Drive, and a changed folder is rejected by the deck fingerprint.
    if (remove) {
      const std::string path = std::string(INDEX_DIR) + '/' + name;
      if (!Storage.remove(path.c_str())) LOG_ERR("IMGIDX", "Failed to remove image index: %s", path.c_str());
    }
  }
  if (FsHelpers::directoryIterationFailed(dir)) LOG_ERR("IMGIDX", "Image index invalidation failed before EOF");
  dir.close();
}

void invalidateForPath(const char* path) {
  if (path && isTrackedImageFolderPath(path)) invalidate();
}

}  // namespace ImageFolderIndex
