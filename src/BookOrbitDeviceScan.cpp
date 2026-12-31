#include "BookOrbitDeviceScan.h"

#include <Arduino.h>
#include <AtomicFile.h>
#include <BookOrbitCredentialStore.h>
#include <BookOrbitSyncClient.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <KOReaderDocumentId.h>
#include <LibraryBuilder.h>
#include <LibraryIndexFile.h>
#include <Logging.h>
#include <Memory.h>
#include <StoragePaths.h>
#include <strings.h>
#include <uzlib.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>

#include "BookOrbitDownloadIndex.h"
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "RecentBooksStore.h"
#include "network/BookOrbitCatalogClient.h"
#include "util/BookMoveUtils.h"
#include "util/BookOrbitDevicePath.h"

namespace {

// prepare() -> run(): the books to ask about (see docs/file-formats.md).
constexpr char WORK_PATH[] = ORBITINK_DATA_DIR "/bookorbit_scan.bin";
// Between passes: the last Library arrival handled, the server's library token, and the
// files the server did not recognise.
constexpr char STATE_PATH[] = ORBITINK_DATA_DIR "/bookorbit_recognition.bin";
constexpr char STATE_TMP_PATH[] = ORBITINK_DATA_DIR "/bookorbit_recognition.tmp";
// The previous state while a new one is published (atomic_file): restored if a pass stops there.
constexpr char STATE_BAK_PATH[] = ORBITINK_DATA_DIR "/bookorbit_recognition.bin.bak";
constexpr char WORK_MAGIC[4] = {'B', 'O', 'S', '2'};
constexpr char STATE_MAGIC[4] = {'B', 'O', 'R', '1'};
constexpr char READ_FOLDER[] = "/Read";
constexpr uint16_t PATH_MAX_LEN = 256;
constexpr size_t HASH_LEN = 32;
// Books per match check: the batch and its request stay within a few KB beside the TLS
// session on an X3/X4, and a wake press waits for at most one batch.
constexpr size_t BATCH = 12;
// Library books looking for new ones are checked against the download index this many at a
// time, one pass over it each (see BookOrbitDownloadIndex).
constexpr size_t CANDIDATES = 32;
constexpr uint16_t FIRST_SEEN_SATURATED = 0xFFFE;  // the Library's arrival counter stops there
// A book that could not be read (index record, path, hash, title) holds the watermark at its
// arrival so the next pass tries it again; after this many passes held at the same arrival it
// is taken as unreadable for good and the watermark moves on (logged), so one damaged file
// cannot make every pass read the card again.
constexpr uint16_t MAX_HELD_PASSES = 3;

// Books hashed per pass, which bounds the time a sync spends on a card full of new books;
// the next pass carries on. Files remembered as unrecognised, at 8 bytes of RAM each while
// prepare() runs.
size_t maxNewPerPass() { return psramHeapAvailable() ? 1000 : 200; }
size_t maxRemembered() { return psramHeapAvailable() ? 8192 : 1024; }

#pragma pack(push, 1)
struct WorkHeader {
  char magic[4];
  uint16_t watermark;      // the state's watermark once every record has been handled
  uint16_t heldByFailure;  // 1: the watermark stays on a book that could not be read (was reserved, 0)
  uint32_t count;
};
struct StateHeader {
  char magic[4];
  uint32_t serverCrc;
  uint16_t watermark;             // Library arrival number below which every book has been handled
  uint16_t heldPasses;            // passes the watermark stayed here for an unreadable book (was reserved, 0)
  char libraryVersion[HASH_LEN];  // the server's token when the remembered files were last asked about
  uint32_t count;
};
// One file, in both files, followed by its path, title and author bytes (the state keeps no
// title or author).
struct Record {
  char hash[HASH_LEN];  // KOReader partial MD5, lowercase hex
  uint32_t size;
  uint32_t pathHash;  // BookOrbitDownloadIndex::pathHash()
  uint16_t pathLen;
  uint8_t titleLen;
  uint8_t authorLen;
};
#pragma pack(pop)

uint32_t serverCrc() {
  const std::string& url = BOOKORBIT_STORE.getServerUrl();
  return uzlib_crc32(url.data(), static_cast<unsigned int>(url.size()), 0);
}

// How a read of the state or the work file went. A file that is shorter than its records say,
// or holds an impossible record, is Damaged: what was read before stays usable. A read that
// fails while the bytes are there is an I/O error: the card may answer on the next pass, so
// nothing read from that file may replace it now.
enum class ReadResult : uint8_t { Ok, Damaged, IoError };

ReadResult readExact(FsFile& file, void* data, const size_t size) {
  if (size == 0) return ReadResult::Ok;
  const size_t at = file.position();
  const size_t total = file.fileSize();
  if (file.read(data, size) == static_cast<int>(size)) return ReadResult::Ok;
  return at + size > total ? ReadResult::Damaged : ReadResult::IoError;
}

const atomic_file::Operations STATE_FILE_OPS{
    nullptr,
    [](void*, const char* path) { return Storage.exists(path); },
    [](void*, const char* path) { return Storage.remove(path); },
    [](void*, const char* from, const char* to) { return Storage.rename(from, to); },
};

// Finishes or undoes a publication a pass did not complete (power cut, reset): the backup of
// the previous state is restored, and a temporary state never published is dropped.
bool recoverState() {
  if (!atomic_file::recover(STATE_FILE_OPS, STATE_PATH, STATE_BAK_PATH)) {
    LOG_ERR("BookOrbit", "Device scan cannot restore %s", STATE_BAK_PATH);
    return false;
  }
  if (Storage.exists(STATE_TMP_PATH) && !Storage.remove(STATE_TMP_PATH)) {
    LOG_ERR("BookOrbit", "Device scan cannot remove %s", STATE_TMP_PATH);
  }
  return true;
}

// Opens the state and leaves it positioned on its first record. A missing or damaged file, or
// one written for another server, reads as a fresh state (Ok with a zero header and no file).
// IoError: the state is there but could not be read; the caller must not replace it.
ReadResult openState(FsFile& file, StateHeader& header) {
  header = StateHeader{};
  if (!Storage.exists(STATE_PATH)) return ReadResult::Ok;
  if (!Storage.openFileForRead("BookOrbit", STATE_PATH, file)) {
    LOG_ERR("BookOrbit", "Device scan cannot open %s", STATE_PATH);
    return ReadResult::IoError;
  }
  const ReadResult read = readExact(file, &header, sizeof(header));
  if (read == ReadResult::Ok && memcmp(header.magic, STATE_MAGIC, sizeof(STATE_MAGIC)) == 0 &&
      header.serverCrc == serverCrc()) {
    return ReadResult::Ok;
  }
  file.close();
  header = StateHeader{};
  if (read == ReadResult::IoError) LOG_ERR("BookOrbit", "Device scan cannot read %s", STATE_PATH);
  return read == ReadResult::IoError ? ReadResult::IoError : ReadResult::Ok;
}

ReadResult readRecord(FsFile& file, Record& record, std::string& path, std::string* title, std::string* author) {
  ReadResult read = readExact(file, &record, sizeof(record));
  if (read != ReadResult::Ok) return read;
  if (record.pathLen == 0 || record.pathLen > PATH_MAX_LEN) return ReadResult::Damaged;
  path.resize(record.pathLen);
  if ((read = readExact(file, &path[0], record.pathLen)) != ReadResult::Ok) return read;
  std::string ignored;
  std::string& t = title != nullptr ? *title : ignored;
  std::string& a = author != nullptr ? *author : ignored;
  t.resize(record.titleLen);
  a.resize(record.authorLen);
  if ((read = readExact(file, record.titleLen == 0 ? nullptr : &t[0], record.titleLen)) != ReadResult::Ok) return read;
  return readExact(file, record.authorLen == 0 ? nullptr : &a[0], record.authorLen);
}

// Up to 255 bytes, cut on a UTF-8 character boundary.
uint8_t fieldLength(const std::string& text) {
  size_t len = std::min<size_t>(text.size(), 255);
  if (len < text.size()) {
    while (len > 0 && (static_cast<uint8_t>(text[len]) & 0xC0) == 0x80) len--;
  }
  return static_cast<uint8_t>(len);
}

bool writeRecord(FsFile& file, Record record, const std::string& path, const std::string& title,
                 const std::string& author) {
  record.pathLen = static_cast<uint16_t>(path.size());
  record.titleLen = fieldLength(title);
  record.authorLen = fieldLength(author);
  return file.write(&record, sizeof(record)) == sizeof(record) &&
         file.write(path.data(), record.pathLen) == record.pathLen &&
         file.write(title.data(), record.titleLen) == record.titleLen &&
         file.write(author.data(), record.authorLen) == record.authorLen;
}

enum class FileCheck : uint8_t { Same, ChangedOrGone, Unknown };

// Whether a remembered file is still the one asked about. A file that is there but cannot be
// opened now is Unknown, not gone: it stays remembered.
FileCheck checkRememberedFile(const std::string& path, const uint32_t size) {
  FsFile f;
  if (!Storage.openFileForRead("BookOrbit", path, f)) {
    return Storage.exists(path.c_str()) ? FileCheck::Unknown : FileCheck::ChangedOrGone;
  }
  const uint32_t actual = static_cast<uint32_t>(f.fileSize());
  f.close();
  return actual == size ? FileCheck::Same : FileCheck::ChangedOrGone;
}

bool (*buildCancelledBy)() = nullptr;
bool buildCancelled(void*) { return buildCancelledBy != nullptr && buildCancelledBy(); }

void report(const BookOrbitDeviceScan::Progress* progress, const BookOrbitDeviceScan::Step step, const size_t done,
            const size_t total) {
  if (progress != nullptr && progress->report != nullptr) progress->report(progress->context, step, done, total);
}

void reportBuild(void* context, const library::BuildProgress& build) {
  report(static_cast<const BookOrbitDeviceScan::Progress*>(context),
         build.phase == library::BuildPhase::Organizing ? BookOrbitDeviceScan::Step::SortingCard
                                                        : BookOrbitDeviceScan::Step::ReadingCard,
         build.books, 0);
}

// --- prepare() ---------------------------------------------------------------------------

struct Known {
  uint32_t pathHash;
  uint32_t size;
};

// Rebuilds the Library index when the card may have changed since it was built, as the
// Library itself would on its next visit; a cancelled or failed build leaves the previous one.
bool openLibraryIndex(library::LibraryIndexFile& index, bool (*cancelled)(),
                      const BookOrbitDeviceScan::Progress* progress) {
  const bool metadata = SETTINGS.libraryUseMetadata != 0;
  if (!library::libraryIndexNeedsRefresh() && index.open(library::libraryIndexPath()) &&
      index.header().metadataEnabled == static_cast<uint8_t>(metadata)) {
    return true;
  }
  index.close();
  const unsigned long startMs = millis();
  library::BuildStats stats;
  library::BuildCallbacks callbacks;
  callbacks.context = const_cast<BookOrbitDeviceScan::Progress*>(progress);
  callbacks.cancelRequested = buildCancelled;
  callbacks.progress = reportBuild;
  report(progress, BookOrbitDeviceScan::Step::ReadingCard, 0, 0);
  buildCancelledBy = cancelled;
  const bool built = library::buildLibraryIndex("/", stats, metadata, &callbacks);
  buildCancelledBy = nullptr;
  LOG_INF("BookOrbit", "Device scan: Library index rebuilt (ok=%d, %u books, %lu ms)", built,
          static_cast<unsigned>(stats.books), millis() - startMs);
  return built && index.open(library::libraryIndexPath());
}

}  // namespace

void BookOrbitDeviceScan::prepare(bool (*cancelled)(), const Progress* progress) {
  Storage.remove(WORK_PATH);
  if (!BOOKORBIT_STORE.hasCredentials()) return;
  if (!recoverState()) return;
  const unsigned long startMs = millis();
  library::LibraryIndexFile index;
  if (!openLibraryIndex(index, cancelled, progress)) return;

  FsFile stateFile;
  StateHeader state;
  if (openState(stateFile, state) == ReadResult::IoError) return;  // the next pass tries again
  const bool haveState = static_cast<bool>(stateFile);
  const uint16_t next = index.header().nextFirstSeen;
  if (state.watermark == next && next < FIRST_SEEN_SATURATED) {
    if (haveState) stateFile.close();
    return;  // nothing arrived since the last pass
  }
  if (state.watermark > next) state.watermark = 0;  // the Library index started over

  // The files the server did not recognise, so that a pass cut short does not ask again.
  const size_t knownCap = std::min<size_t>(state.count, maxRemembered());
  auto known = makeUniqueNoThrow<Known[]>(knownCap > 0 ? knownCap : 1);
  size_t knownCount = 0;
  if (haveState) {
    Record record;
    std::string path;
    ReadResult read = ReadResult::Ok;
    while (known && knownCount < knownCap &&
           (read = readRecord(stateFile, record, path, nullptr, nullptr)) == ReadResult::Ok) {
      known[knownCount++] = Known{record.pathHash, record.size};
    }
    stateFile.close();
    // Without the whole list, files already asked about would be hashed and asked again.
    if (read == ReadResult::IoError) return;
  }

  FsFile work;
  WorkHeader header{};
  memcpy(header.magic, WORK_MAGIC, sizeof(WORK_MAGIC));
  if (!Storage.openFileForWrite("BookOrbit", WORK_PATH, work) ||
      work.write(&header, sizeof(header)) != sizeof(header)) {
    LOG_ERR("BookOrbit", "Device scan cannot write %s", WORK_PATH);
    work.close();
    return;
  }
  // Bounds each path lookup's walk through the folder list; without it, lookups start at
  // the first folder.
  auto checkpoints = makeUniqueNoThrow<uint32_t[]>(library::LibraryIndexFile::FOLDER_CHECKPOINT_COUNT);
  uint16_t stride = 0;
  if (checkpoints) index.buildFolderCheckpoints(checkpoints.get(), stride);

  // A Library book that may be new: arrived since the last pass, an EPUB, not one the server
  // already did not recognise. Its record is read again for the title once it is hashed.
  struct Candidate {
    uint16_t ordinal;
    uint16_t firstSeen;
    uint32_t fileSize;
    uint32_t pathHash;
  };
  struct Candidates {
    Candidate items[CANDIDATES];
    std::string paths[CANDIDATES];
    bool claimed[CANDIDATES];
    size_t count;
  };
  // A batch of paths: heap, not the loop task's 8 KB stack.
  auto batch = makeUniqueNoThrow<Candidates>();
  bool ok = static_cast<bool>(batch);
  if (!ok) LOG_ERR("BookOrbit", "Device scan out of memory");

  uint16_t watermark = next;  // lowered to the first arrival left for the next pass
  // A book that could not be read is left for the next pass, unless the watermark already
  // stayed on it for MAX_HELD_PASSES passes: then it is skipped for good.
  const bool giveUpHeld = state.heldPasses >= MAX_HELD_PASSES;
  bool held = false;
  const auto holdFor = [&](const uint16_t firstSeen, const char* what) {
    if (giveUpHeld && firstSeen <= state.watermark) {
      LOG_ERR("BookOrbit", "Device scan gives up on arrival %u (%s) after %u passes", static_cast<unsigned>(firstSeen),
              what, static_cast<unsigned>(state.heldPasses));
      return;
    }
    LOG_ERR("BookOrbit", "Device scan could not read arrival %u (%s); kept for the next pass",
            static_cast<unsigned>(firstSeen), what);
    if (firstSeen < watermark) watermark = firstSeen;
    held = true;
  };
  std::string title;
  std::string author;
  library::ClixRecord entry;
  const uint16_t books = index.bookCount();
  report(progress, Step::Hashing, 0, books);
  for (uint16_t i = 0; i < books && ok;) {
    batch->count = 0;
    for (; i < books && batch->count < CANDIDATES; i++) {
      if (cancelled != nullptr && cancelled()) {
        ok = false;
        break;
      }
      std::string& path = batch->paths[batch->count];
      if (!index.readRecord(i, entry)) {
        // Its arrival is unknown: everything since the last pass is gone through again (the
        // books already filed or remembered are skipped without being hashed).
        holdFor(state.watermark, "index record");
        continue;
      }
      if (entry.firstSeen < state.watermark) continue;
      if (!index.readPath(entry, path, checkpoints.get(), stride)) {
        holdFor(entry.firstSeen, "path");
        continue;
      }
      if (path.size() > PATH_MAX_LEN || !FsHelpers::hasEpubExtension(path)) continue;
      const uint32_t pathHash = BookOrbitDownloadIndex::pathHash(path);
      bool asked = false;
      for (size_t k = 0; k < knownCount && !asked; k++) {
        asked = known[k].pathHash == pathHash && known[k].size == entry.fileSize;
      }
      if (asked) continue;
      batch->items[batch->count++] = Candidate{i, entry.firstSeen, entry.fileSize, pathHash};
    }
    if (!ok) break;
    // A file the download index holds is a catalog book already in place: not hashed.
    if (!BookOrbitDownloadIndex::findPaths(batch->paths, batch->count, batch->claimed)) {
      // Unknown is not "not a download": hashing them would redo the server's work on books
      // it already filed. The pass stops and the next one starts over.
      LOG_ERR("BookOrbit", "Device scan could not read the download index; stopping this pass");
      ok = false;
      break;
    }
    for (size_t k = 0; k < batch->count && ok; k++) {
      const Candidate& candidate = batch->items[k];
      if (batch->claimed[k]) continue;
      if (header.count >= maxNewPerPass()) {
        if (candidate.firstSeen < watermark) watermark = candidate.firstSeen;
        continue;
      }
      if (cancelled != nullptr && cancelled()) {
        ok = false;
        break;
      }
      const std::string& path = batch->paths[k];
      const std::string hash = KOReaderDocumentId::calculate(path);
      if (hash.size() != HASH_LEN || !index.readRecord(candidate.ordinal, entry) ||
          !index.readDisplayText(entry, title, author)) {
        holdFor(candidate.firstSeen, path.c_str());
        continue;
      }
      Record record{};
      memcpy(record.hash, hash.data(), HASH_LEN);
      record.size = candidate.fileSize;
      record.pathHash = candidate.pathHash;
      ok = writeRecord(work, record, path, title, author);
      header.count++;
      report(progress, Step::Hashing, candidate.ordinal + 1u, books);
    }
  }
  header.watermark = watermark;
  header.heldByFailure = held ? 1 : 0;
  ok = ok && work.seek(0) && work.write(&header, sizeof(header)) == sizeof(header);
  work.close();
  if (!ok) {
    Storage.remove(WORK_PATH);  // cancelled or failed: the next pass starts over
    return;
  }
  LOG_INF("BookOrbit", "Device scan: %u new books of %u in the Library (arrivals %u..%u, %lu ms)",
          static_cast<unsigned>(header.count), static_cast<unsigned>(books), static_cast<unsigned>(state.watermark),
          static_cast<unsigned>(next), millis() - startMs);
}

// --- run() -------------------------------------------------------------------------------

namespace {

struct Item {
  Record record;
  char hash[HASH_LEN + 1];
  std::string path;
  std::string title;  // empty for a remembered file, asked about with its bare hash
  std::string author;
  int64_t bookId;
  int64_t fileId;
  // Where the download index holds the book, asked for the whole batch before filing it.
  bool indexed;
  std::string indexedPath;
};

struct Run {
  bool (*cancelled)();
  const BookOrbitDeviceScan::Progress* progress = nullptr;
  size_t progressDone = 0;
  size_t progressTotal = 0;
  Item items[BATCH];
  size_t count = 0;
  // The batch's books the download index gains, recorded together once it is filed.
  int64_t filedIds[BATCH] = {};
  std::string filedPaths[BATCH];
  size_t filedCount = 0;
  FsFile state;  // STATE_TMP_PATH
  uint32_t remembered = 0;
  char version[BookOrbitSyncClient::LIBRARY_VERSION_SIZE] = {};
  bool failed = false;  // cancelled, the server could not be asked, or a file could not be written
  // The new state must not be published: a record of it was not written, or the old state
  // could not be read to the end (its remaining records would be lost).
  bool incomplete = false;
  size_t asked = 0;
  size_t matched = 0;
  size_t moved = 0;
  size_t duplicates = 0;

  bool stopped() {
    if (!failed && cancelled != nullptr && cancelled()) {
      LOG_INF("BookOrbit", "Device scan cancelled");
      failed = true;
    }
    return failed;
  }
};

void remember(Run& run, const Item& item) {
  if (run.remembered >= maxRemembered()) return;
  if (!writeRecord(run.state, item.record, item.path, std::string(), std::string())) {
    LOG_ERR("BookOrbit", "Device scan cannot write %s", STATE_TMP_PATH);
    run.failed = true;
    run.incomplete = true;
    return;
  }
  run.remembered++;
}

bool inReadFolder(const std::string& path) {
  const size_t len = sizeof(READ_FOLDER) - 1;
  return path.compare(0, len, READ_FOLDER) == 0 && (path.size() == len || path[len] == '/');
}

// Moves the book along with everything kept under its path (cache, bookmarks, Recent Books
// entry, open-book state), as the file browser's moves do.
bool moveBook(const std::string& from, const std::string& to) {
  const size_t slash = to.find_last_of('/');
  const std::string folder = slash > 0 ? to.substr(0, slash) : std::string();
  if (!folder.empty() && !Storage.exists(folder.c_str()) && !Storage.mkdir(folder.c_str())) {
    LOG_ERR("BookOrbit", "Failed to create the folder of %s", to.c_str());
    return false;
  }
  const auto result = BookMoveUtils::renameFilePreservingBookState(from, to);
  if (result != BookMoveUtils::RenameMigrationResult::Success &&
      result != BookMoveUtils::RenameMigrationResult::KeepRenamed) {
    LOG_ERR("BookOrbit", "Failed to move %s -> %s (%d)", from.c_str(), to.c_str(), static_cast<int>(result));
    return false;
  }
  LOG_INF("BookOrbit", "Moved %s -> %s", from.c_str(), to.c_str());
  return true;
}

// Deletes a misplaced copy of a book already at its catalog location. Only what is keyed by
// this path goes with it (the file, its layout cache, its Recent Books entry): bookmarks,
// highlights and the reading position are kept by content, so they are the other copy's too
// and must stay. The reader takes the position from there when it opens the other copy.
bool removeCopy(const std::string& path, const std::string& kept) {
  if (!Storage.remove(path.c_str())) {
    LOG_ERR("BookOrbit", "Failed to remove duplicate %s", path.c_str());
    return false;
  }
  const std::string cachePath = Epub::cachePathForFilePath(path, ORBITINK_DATA_DIR);
  if (Storage.exists(cachePath.c_str())) Storage.removeDir(cachePath.c_str());
  RECENT_BOOKS.removeByPath(path);
  if (APP_STATE.openEpubPath == path) {
    APP_STATE.openEpubPath = kept;
    APP_STATE.saveToFile();
  }
  LOG_INF("BookOrbit", "Removed duplicate %s (kept %s)", path.c_str(), kept.c_str());
  return true;
}

// Whether two paths can name the same file: FAT ignores the case of a name. How it folds letters
// outside ASCII is not known here, so those are left out of the comparison: at worst a copy stays.
bool mayBeSameFile(const std::string& a, const std::string& b) {
  size_t i = 0;
  size_t j = 0;
  while (true) {
    while (i < a.size() && static_cast<uint8_t>(a[i]) >= 0x80) i++;
    while (j < b.size() && static_cast<uint8_t>(b[j]) >= 0x80) j++;
    if (i == a.size() || j == b.size()) return i == a.size() && j == b.size();
    if (tolower(static_cast<uint8_t>(a[i++])) != tolower(static_cast<uint8_t>(b[j++]))) return false;
  }
}

// Whether both files hold the same bytes, read to the end: the server also recognises a book by
// its title or a link made by hand, and the KOReader hash only samples a few KB, neither of which
// is enough to delete a file. False when a file cannot be read or the pass is cancelled.
bool sameContent(Run& run, const std::string& a, const std::string& b) {
  constexpr size_t CHUNK = 4096;
  FsFile first;
  FsFile second;
  if (!Storage.openFileForRead("BookOrbit", a, first) || !Storage.openFileForRead("BookOrbit", b, second)) return false;
  const size_t size = first.fileSize();
  if (size == 0 || second.fileSize() != size) return false;
  const auto buffer = makeHeapByteBufferNoThrow(2 * CHUNK);
  if (!buffer) {
    LOG_ERR("BookOrbit", "OOM: comparing two copies");
    return false;
  }
  for (size_t done = 0; done < size;) {
    if (run.stopped()) return false;
    const size_t length = std::min(CHUNK, size - done);
    if (first.read(buffer.get(), length) != static_cast<int>(length) ||
        second.read(buffer.get() + CHUNK, length) != static_cast<int>(length)) {
      LOG_ERR("BookOrbit", "Cannot compare %s with %s: both stay", a.c_str(), b.c_str());
      return false;
    }
    if (memcmp(buffer.get(), buffer.get() + CHUNK, length) != 0) return false;
    done += length;
  }
  return true;
}

// Deletes the book when `kept` is another, identical copy of it. Anything else at that path (an
// edition of its own, an annotated or converted file) is the reader's: both stay.
bool dropDuplicate(Run& run, const std::string& path, const std::string& kept) {
  if (mayBeSameFile(path, kept) || !sameContent(run, path, kept) || !removeCopy(path, kept)) return false;
  run.duplicates++;
  return true;
}

// Puts a recognised book where the catalog would have downloaded it, and returns where it
// now is. An identical copy the download index already holds, or one already at that place, is the
// one kept.
std::string place(Run& run, const Item& item, const BookOrbitBookDetail& detail, const BookOrbitCatalogFile& file) {
  if (item.indexed) return dropDuplicate(run, item.path, item.indexedPath) ? item.indexedPath : item.path;
  const std::string target = BookOrbitDevicePath::catalogDestination(BOOKORBIT_STORE.getDownloadFolder(),
                                                                     file.devicePath, detail.title, detail.author);
  // Paths differing only by case name the same file on FAT: already in place.
  if (target.size() > PATH_MAX_LEN || strcasecmp(target.c_str(), item.path.c_str()) == 0) return item.path;
  if (Storage.exists(target.c_str())) return dropDuplicate(run, item.path, target) ? target : item.path;
  if (!moveBook(item.path, target)) return item.path;
  run.moved++;
  return target;
}

// Files a recognised book and adds it to the download index where it ends up. The naming
// template is only resolved in the book's catalog detail: a book the catalog hides, or a
// failed request, leaves it indexed where it is, as does /Read.
void file(Run& run, Item& item) {
  std::string where = item.path;
  BookOrbitBookDetail detail;
  if (!inReadFolder(item.path) && BookOrbitCatalogClient::fetchBookDetail(item.bookId, detail)) {
    for (const BookOrbitCatalogFile& candidate : detail.files) {
      if (item.fileId != 0 ? candidate.id != item.fileId : candidate.format != "epub") continue;
      where = place(run, item, detail, candidate);
      break;
    }
  }
  // A copy the index already holds stays the book's entry (the batch's lookup dropped an
  // entry whose file is gone). Another copy of the same book later in the batch now finds
  // this one, as it would in the index.
  if (item.indexed || run.filedCount >= BATCH) return;
  run.filedIds[run.filedCount] = item.bookId;
  run.filedPaths[run.filedCount++] = where;
  for (size_t i = 0; i < run.count; i++) {
    Item& other = run.items[i];
    if (other.bookId != item.bookId || other.indexed) continue;
    other.indexed = true;
    other.indexedPath = where;
  }
}

// Where the download index holds the batch's recognised books, in one pass over it.
void lookUpIndexed(Run& run) {
  int64_t ids[BATCH];
  uint8_t at[BATCH];
  size_t count = 0;
  for (size_t i = 0; i < run.count; i++) {
    Item& item = run.items[i];
    item.indexed = false;
    std::string().swap(item.indexedPath);
    if (item.bookId == 0) continue;
    ids[count] = item.bookId;
    at[count++] = static_cast<uint8_t>(i);
  }
  struct Answer {
    Run* run;
    const uint8_t* at;
  } answer{&run, at};
  BookOrbitDownloadIndex::lookupAll(
      ids, count,
      [](const size_t i, const std::string& path, void* context) {
        const auto& to = *static_cast<Answer*>(context);
        Item& item = to.run->items[to.at[i]];
        item.indexed = true;
        item.indexedPath = path;
      },
      &answer);
}

// Records where the batch's books were filed, in one rewrite of the download index.
void recordFiled(Run& run) {
  BookOrbitDownloadIndex::Download downloads[BATCH];
  for (size_t i = 0; i < run.filedCount; i++) downloads[i] = {run.filedIds[i], &run.filedPaths[i]};
  BookOrbitDownloadIndex::recordAll(downloads, run.filedCount);
  run.filedCount = 0;
}

void onMatch(const char* hash, const int64_t bookId, const int64_t bookFileId, void* context) {
  auto& run = *static_cast<Run*>(context);
  for (size_t i = 0; i < run.count; i++) {
    if (strcasecmp(run.items[i].hash, hash) != 0) continue;
    run.items[i].bookId = bookId;
    run.items[i].fileId = bookFileId;
  }
}

bool ask(Run& run) {
  BookOrbitSyncClient::MatchQuery queries[BATCH];
  for (size_t i = 0; i < run.count; i++) {
    const Item& item = run.items[i];
    queries[i] = {item.hash, item.title.empty() ? nullptr : item.title.c_str(), item.author.c_str()};
  }
  const auto error = BookOrbitSyncClient::matchCheck(SETTINGS.getEffectiveDeviceName(), queries, run.count, onMatch,
                                                     &run, run.version);
  if (error == BookOrbitSyncClient::OK) return true;
  LOG_ERR("BookOrbit", "Match check failed (error=%d, http=%d)", static_cast<int>(error),
          BookOrbitSyncClient::lastHttpCode);
  return false;
}

// Asks the server about the batch, remembers what it does not recognise and files the rest.
// False when the server could not be asked or a file could not be written.
bool checkBatch(Run& run) {
  if (!ask(run)) {
    run.failed = true;
    return false;
  }
  run.asked += run.count;
  lookUpIndexed(run);
  for (size_t i = 0; i < run.count; i++) {
    Item& item = run.items[i];
    if (item.bookId == 0) {
      remember(run, item);
    } else {
      run.matched++;
      file(run, item);
    }
    report(run.progress, BookOrbitDeviceScan::Step::Filing, ++run.progressDone, run.progressTotal);
  }
  recordFiled(run);
  return !run.failed;
}

// Reads the next batch of records. A remembered file about to be asked about again is
// skipped, and so forgotten, when it changed or went away: prepare() finds it again if it
// is still in the Library.
bool readBatch(Run& run, FsFile& file, uint32_t& left, const bool fresh, const bool asking) {
  run.count = 0;
  while (run.count < BATCH && left > 0) {
    Item& item = run.items[run.count];
    const ReadResult read = readRecord(file, item.record, item.path, &item.title, &item.author);
    if (read != ReadResult::Ok) {
      LOG_ERR("BookOrbit", "Device scan record unreadable (%s)", read == ReadResult::IoError ? "I/O" : "damaged");
      // A damaged file ends here, as before; an I/O error keeps the old state as it is.
      if (read == ReadResult::IoError) run.incomplete = true;
      return false;
    }
    left--;
    if (!fresh && asking && checkRememberedFile(item.path, item.record.size) == FileCheck::ChangedOrGone) continue;
    memcpy(item.hash, item.record.hash, HASH_LEN);
    item.hash[HASH_LEN] = '\0';
    item.bookId = 0;
    item.fileId = 0;
    run.count++;
  }
  return true;
}

// Goes through a file's records in batches, asking the server about each when `asking`.
// A record left unasked (not asking, cancelled, server unreachable) is kept when
// remembered and dropped when fresh, for prepare() to find again. True when every record
// was asked about.
bool checkFile(Run& run, FsFile& file, uint32_t left, const bool fresh, bool asking) {
  bool complete = true;
  while (left > 0) {
    if (!readBatch(run, file, left, fresh, asking)) return false;
    if (asking && run.count > 0 && !run.stopped() && checkBatch(run)) continue;
    if (asking && run.count > 0) complete = asking = false;
    for (size_t i = 0; i < run.count && !fresh; i++) remember(run, run.items[i]);
  }
  return complete;
}

// With no new book to learn the server's token from: asks about the first remembered files
// only, and says whether the rest is worth asking about (the token moved since they were
// last asked about, or one of these now resolves).
bool rememberedMayResolve(Run& run, FsFile& file, const StateHeader& state) {
  uint32_t left = state.count;
  if (!readBatch(run, file, left, false, true) || run.count == 0 || !ask(run)) return false;
  run.incomplete = false;  // a probe only: nothing of it is written
  for (size_t i = 0; i < run.count; i++) {
    if (run.items[i].bookId != 0) return true;
  }
  return strncmp(run.version, state.libraryVersion, HASH_LEN) != 0;
}

}  // namespace

BookOrbitDeviceScan::Summary BookOrbitDeviceScan::run(bool (*cancelled)(), const Progress* progress) {
  const unsigned long startMs = millis();
  if (!recoverState()) return {};
  StateHeader state;
  {
    FsFile header;  // only the header for now: each phase below opens the file it reads
    if (openState(header, state) == ReadResult::IoError) return {};  // kept for the next pass
    if (header) header.close();
  }
  FsFile work;
  WorkHeader workHeader{};
  const bool haveWork = Storage.openFileForRead("BookOrbit", WORK_PATH, work) &&
                        work.read(&workHeader, sizeof(workHeader)) == static_cast<int>(sizeof(workHeader)) &&
                        memcmp(workHeader.magic, WORK_MAGIC, sizeof(WORK_MAGIC)) == 0;
  if (!haveWork && work) work.close();
  if (!haveWork && state.count == 0) return {};

  // A dozen paths and titles: heap, not the loop task's 8 KB stack.
  auto run = makeUniqueNoThrow<Run>();
  if (!run) {
    LOG_ERR("BookOrbit", "Device scan out of memory");
    if (haveWork) work.close();
    return {};
  }
  run->cancelled = cancelled;
  run->progress = progress;
  if (!haveWork) {
    // The usual case once the card is known: nothing new, so nothing is written.
    FsFile remembered;
    const bool worthIt =
        openState(remembered, state) == ReadResult::Ok && remembered && rememberedMayResolve(*run, remembered, state);
    if (remembered) remembered.close();
    if (!worthIt) return {};
  }

  StateHeader next = state;
  memcpy(next.magic, STATE_MAGIC, sizeof(STATE_MAGIC));
  next.serverCrc = serverCrc();
  next.count = 0;
  if (!Storage.openFileForWrite("BookOrbit", STATE_TMP_PATH, run->state) ||
      run->state.write(&next, sizeof(next)) != sizeof(next)) {
    LOG_ERR("BookOrbit", "Device scan cannot write %s", STATE_TMP_PATH);
    run->state.close();
    if (haveWork) work.close();
    return {};
  }

  // New books first: their answers carry the server's token, which tells whether the
  // remembered files are worth asking about again.
  if (haveWork) {
    run->progressTotal = workHeader.count;
    report(progress, Step::Filing, 0, run->progressTotal);
  }
  const bool workDone = haveWork && checkFile(*run, work, workHeader.count, true, true);
  if (haveWork) work.close();
  const bool reask =
      !haveWork || (run->version[0] != '\0' && strncmp(run->version, state.libraryVersion, HASH_LEN) != 0);
  bool rememberedDone = true;
  if (state.count > 0) {
    FsFile remembered;
    const ReadResult opened = openState(remembered, state);
    if (opened == ReadResult::IoError || (opened == ReadResult::Ok && !remembered)) {
      run->incomplete = true;  // the remembered files could not be read again: keep them
    } else {
      if (reask) {
        run->progressDone = 0;
        run->progressTotal = state.count;
        report(progress, Step::Filing, 0, run->progressTotal);
      }
      rememberedDone = checkFile(*run, remembered, state.count, false, reask);
      remembered.close();
    }
  }

  if (run->moved > 0 || run->duplicates > 0) library::invalidateLibraryIndex();

  if (workDone) {
    next.watermark = workHeader.watermark;
    next.heldPasses = workHeader.heldByFailure == 0 ? 0
                      : workHeader.watermark != state.watermark
                          ? 1
                          : static_cast<uint16_t>(std::min<uint32_t>(state.heldPasses + 1u, 0xFFFF));
  }
  // A cut-short re-ask keeps the old token, so the next pass asks again.
  if (run->version[0] != '\0' && (!reask || rememberedDone)) memcpy(next.libraryVersion, run->version, HASH_LEN);
  next.count = run->remembered;
  const bool written = !run->incomplete && run->state.seek(0) &&
                       run->state.write(&next, sizeof(next)) == sizeof(next) && run->state.sync();
  const bool closed = run->state.close();
  // The previous state stays (as the backup) until the new one is in place.
  const bool saved =
      written && closed && atomic_file::publish(STATE_FILE_OPS, STATE_PATH, STATE_TMP_PATH, STATE_BAK_PATH);
  if (!saved) {
    LOG_ERR("BookOrbit", "Device scan kept the previous %s (%s)", STATE_PATH,
            run->incomplete ? "incomplete pass" : "write failed");
    Storage.remove(STATE_TMP_PATH);
    recoverState();
  }
  Storage.remove(WORK_PATH);
  LOG_INF("BookOrbit", "Device scan: asked=%u matched=%u moved=%u duplicates=%u remembered=%u%s (%lu ms)",
          static_cast<unsigned>(run->asked), static_cast<unsigned>(run->matched), static_cast<unsigned>(run->moved),
          static_cast<unsigned>(run->duplicates), static_cast<unsigned>(run->remembered),
          workDone || !haveWork ? "" : " incomplete", millis() - startMs);
  return Summary{run->matched, run->moved, run->duplicates};
}
