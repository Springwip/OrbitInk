#include "BookOrbitLibrarySync.h"

#include <BookOrbitStatsQueue.h>
#include <BookOrbitSyncClient.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <ProgressMapper.h>
#include <StoragePaths.h>

#include <cmath>
#include <cstring>
#include <ctime>
#include <memory>
#include <vector>

#include "BookOrbitDownloadIndex.h"
#include "BookOrbitStatusSync.h"
#include "CrossPointSettings.h"
#include "RecentBooksStore.h"
#include "activities/reader/EpubReaderUtils.h"
#include "activities/reader/bookorbit/BookOrbitStatsUpload.h"
#include "activities/reader/bookorbit/BookOrbitSyncMarkerFile.h"
#include "activities/reader/bookorbit/BookOrbitSyncReporter.h"
#include "activities/reader/bookorbit/ReadingResetFile.h"
#include "util/BookContentId.h"
#include "util/BookOrbitLibraryRules.h"

namespace {

constexpr size_t HASH_LEN = 32;
constexpr char STATE_PREFIX[] = "book_";

struct Book {
  std::string hash;  // KOReader partial MD5, the book's content id
  bool stats = false;
  bool position = false;
  BookOrbitSmartSync::Position local;  // the saved position the XPointer was mapped from
  std::string xpath;
  float percentage = 0.0f;
};

// Between the two halves, which run in the same boot. Small: a hash per book with queued
// sessions, and at most MAX_PROGRESS_BOOKS XPointers.
std::vector<Book> work;

bool isHexHash(const char* text) {
  if (strlen(text) != HASH_LEN) return false;
  for (size_t i = 0; i < HASH_LEN; i++) {
    const char c = text[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  }
  return true;
}

Book* findBook(const std::string& hash) {
  for (Book& book : work) {
    if (book.hash == hash) return &book;
  }
  return nullptr;
}

void report(const BookOrbitLibrarySync::Progress* progress, const BookOrbitLibrarySync::Step step, const size_t done,
            const size_t total) {
  if (progress != nullptr && progress->report != nullptr) progress->report(progress->context, step, done, total);
}

// Every content-keyed state folder with reading sessions waiting: the queue lives there, so
// no book has to be found or hashed for it.
void findQueuedStats(bool (*cancelled)()) {
  auto root = Storage.open(ORBITINK_DATA_DIR);
  if (!root || !root.isDirectory()) {
    if (root) root.close();
    LOG_ERR("BookOrbit", "Library sync cannot open %s", ORBITINK_DATA_DIR);
    return;
  }
  char name[64];
  size_t found = 0;
  for (auto entry = root.openNextFile(); entry; entry = root.openNextFile()) {
    entry.getName(name, sizeof(name));
    const bool candidate = entry.isDirectory() && strncmp(name, STATE_PREFIX, sizeof(STATE_PREFIX) - 1) == 0 &&
                           isHexHash(name + sizeof(STATE_PREFIX) - 1);
    entry.close();
    if (!candidate) continue;
    if (cancelled != nullptr && cancelled()) break;
    const std::string hash(name + sizeof(STATE_PREFIX) - 1);
    if (BookOrbitStatsQueue::queuedCount(BookContentId::stateDirNameForHash(hash)) == 0) continue;
    Book book;
    book.hash = hash;
    book.stats = true;
    work.push_back(std::move(book));
    if (++found >= BookOrbitLibraryRules::MAX_STATS_BOOKS) {
      LOG_INF("BookOrbit", "Library sync: more books have queued sessions; the next pass sends them");
      break;
    }
  }
  root.close();
}

// Maps the saved position of a recent book into the XPointer the server takes, when it moved
// since the book's last sync. False when the book has nothing to send.
bool preparePosition(const std::string& path, Book& out) {
  const std::string hash = BookContentId::contentHash(path);
  if (hash.empty()) return false;
  const std::string stateDir = BookContentId::stateDirNameForHash(hash);
  if (!Storage.exists(stateDir.c_str())) return false;
  const BookOrbitSmartSync::Marker marker = BookOrbitSyncMarkerFile::read(stateDir);
  // A book this reader never synced and the catalog did not bring is not known to be the
  // server's: its own sync asks first.
  if (marker.timestamp <= 0 && !BookOrbitDownloadIndex::hasPath(path)) return false;
  if (ReadingResetFile::read(stateDir).present) return false;

  std::shared_ptr<Epub> epub = makeUniqueNoThrow<Epub>(path, ORBITINK_DATA_DIR);
  if (!epub) {
    LOG_ERR("BookOrbit", "Library sync: no memory for %s", path.c_str());
    return false;
  }
  EpubReaderUtils::Progress saved;
  if (!EpubReaderUtils::loadProgress(*epub, saved, "BookOrbit") || !saved.hasPageCount || saved.pageCount < 1 ||
      saved.pageNumber < 0 || saved.pageNumber >= saved.pageCount || saved.spineIndex < 0) {
    return false;
  }
  const BookOrbitSmartSync::Position local{saved.spineIndex, saved.pageNumber, saved.pageCount};
  if (!BookOrbitLibraryRules::movedSinceSync(local, marker)) return false;
  if (!epub->load(true, true, Epub::XLocationLoadMode::Immediate, true) ||
      saved.spineIndex >= epub->getSpineItemsCount()) {
    LOG_ERR("BookOrbit", "Library sync: cannot load %s", path.c_str());
    return false;
  }
  CrossPointPosition position{saved.spineIndex, saved.pageNumber, saved.pageCount};
  position.totalPagesExact = true;  // a saved total is exact at the end of the book
  position.visibleTextOffset = saved.visibleTextOffset;
  position.hasVisibleTextOffset = saved.hasVisibleTextOffset;
  const KOReaderPosition mapped = ProgressMapper::toKOReader(epub, position);
  if (!mapped.valid || mapped.xpath.empty() || !std::isfinite(mapped.percentage) || mapped.percentage < 0.0f ||
      mapped.percentage > 1.0f) {
    LOG_ERR("BookOrbit", "Library sync: no position to send for %s", path.c_str());
    return false;
  }
  out.hash = hash;
  out.position = true;
  out.local = local;
  out.xpath = mapped.xpath;
  out.percentage = mapped.percentage;
  return true;
}

void findMovedPositions(bool (*cancelled)(), const BookOrbitLibrarySync::Progress* progress,
                        const std::string& skipPath) {
  const auto& recents = RECENT_BOOKS.getBooks();
  size_t prepared = 0;
  for (size_t i = 0; i < recents.size() && prepared < BookOrbitLibraryRules::MAX_PROGRESS_BOOKS; i++) {
    if (cancelled != nullptr && cancelled()) return;
    report(progress, BookOrbitLibrarySync::Step::Preparing, i, recents.size());
    const std::string& path = recents[i].path;
    if (path == skipPath || !FsHelpers::hasEpubExtension(path) || !Storage.exists(path.c_str())) continue;
    Book candidate;
    if (!preparePosition(path, candidate)) continue;
    LOG_INF("BookOrbit", "Library sync: position of %s moved since its last sync (%.4f)", path.c_str(),
            candidate.percentage);
    if (Book* known = findBook(candidate.hash)) {
      candidate.stats = known->stats;
      *known = std::move(candidate);
    } else {
      work.push_back(std::move(candidate));
    }
    prepared++;
  }
}

// The stats upload reports to a sync screen; this one has a step counter instead.
class Reporter final : public BookOrbitSyncReporter {
 public:
  explicit Reporter(bool (*cancelled)()) : cancelled(cancelled) {}
  void beginPhase(const char*, size_t) override {}
  void reportProgress(size_t, size_t) override {}
  void endPhase() override {}
  bool wakeRequested() const override { return cancelled != nullptr && cancelled(); }

 private:
  bool (*cancelled)();
};

// A transport failure or a refused login ends the pass: every later request would fail too.
bool serverUnreachable(const BookOrbitSyncClient::Error error) {
  return error == BookOrbitSyncClient::NETWORK_ERROR || error == BookOrbitSyncClient::AUTH_FAILED ||
         error == BookOrbitSyncClient::NO_CREDENTIALS || error == BookOrbitSyncClient::LOW_MEMORY;
}

// Sends one book's position when the server holds nothing newer, then reads it back: only a
// position the server kept is recorded as synced. False when the server cannot be reached.
bool sendPosition(const Book& book, BookOrbitLibrarySync::Summary& summary) {
  const std::string stateDir = BookContentId::stateDirNameForHash(book.hash);
  // The book's own sync may have run since prepare() (the sleep sync's open book).
  const BookOrbitSmartSync::Marker marker = BookOrbitSyncMarkerFile::read(stateDir);
  if (!BookOrbitLibraryRules::movedSinceSync(book.local, marker)) return true;

  KOReaderProgress remote{};
  BookOrbitSyncClient::Error error = BookOrbitSyncClient::getProgress(book.hash, remote);
  if (error != BookOrbitSyncClient::OK && error != BookOrbitSyncClient::NOT_FOUND) {
    LOG_ERR("BookOrbit", "Library sync: position of %s not read (error %d, http %d)", book.hash.c_str(),
            static_cast<int>(error), BookOrbitSyncClient::lastHttpCode);
    return !serverUnreachable(error);
  }
  BookOrbitLibraryRules::Remote rule;
  rule.found = error == BookOrbitSyncClient::OK;
  rule.timestamp = remote.timestamp;
  rule.deviceId = remote.deviceId;
  rule.progress = remote.progress;
  rule.percentage = remote.percentage;
  if (BookOrbitLibraryRules::decide(rule, marker, BookOrbitSyncClient::deviceId(),
                                    ReadingResetFile::read(stateDir).present) ==
      BookOrbitLibraryRules::ProgressStep::Leave) {
    LOG_INF("BookOrbit", "Library sync: %s left to its own sync (server %.4f from %s, ts %lld, last sync ts %lld)",
            book.hash.c_str(), remote.percentage, remote.device.c_str(), static_cast<long long>(remote.timestamp),
            static_cast<long long>(marker.timestamp));
    summary.positionsLeft++;
    return true;
  }

  KOReaderProgress local;
  local.document = book.hash;
  local.progress = book.xpath;
  local.percentage = book.percentage;
  local.device = SETTINGS.getEffectiveDeviceName();
  local.timestamp = time(nullptr);
  error = BookOrbitSyncClient::updateProgress(local);
  if (error != BookOrbitSyncClient::OK) {
    LOG_ERR("BookOrbit", "Library sync: position of %s not sent (error %d, http %d)", book.hash.c_str(),
            static_cast<int>(error), BookOrbitSyncClient::lastHttpCode);
    return !serverUnreachable(error);
  }
  // The server answers 200 to a push it keeps to itself (an older date, a reset waiting for
  // this device): only its own answer says the position is shared.
  KOReaderProgress kept{};
  error = BookOrbitSyncClient::getProgress(book.hash, kept);
  if (BookOrbitSmartSync::checkPush(error == BookOrbitSyncClient::OK, kept.deviceId, kept.progress,
                                    BookOrbitSyncClient::deviceId(),
                                    book.xpath) != BookOrbitSmartSync::PushCheck::Kept) {
    LOG_ERR("BookOrbit", "Library sync: the server did not keep the position of %s (now %.4f from %s)",
            book.hash.c_str(), kept.percentage, kept.device.c_str());
    summary.positionsLeft++;
    return error == BookOrbitSyncClient::OK || !serverUnreachable(error);
  }
  // The server's own date of the position: the next comparison is against what it holds.
  BookOrbitSyncMarkerFile::write(stateDir, kept.timestamp, book.local);
  LOG_INF("BookOrbit", "Library sync: position of %s sent (%.4f)", book.hash.c_str(), book.percentage);
  summary.positionsSent++;
  return true;
}

}  // namespace

void BookOrbitLibrarySync::prepare(bool (*cancelled)(), const Progress* progress, const std::string& skipPath) {
  const unsigned long startMs = millis();
  std::vector<Book>().swap(work);
  findQueuedStats(cancelled);
  findMovedPositions(cancelled, progress, skipPath);
  BookOrbitStatusSync::prepare(cancelled);
  size_t positions = 0;
  for (const Book& book : work) positions += book.position ? 1 : 0;
  LOG_INF("BookOrbit", "Library sync prepared: %u books, %u positions (%lu ms)", static_cast<unsigned>(work.size()),
          static_cast<unsigned>(positions), millis() - startMs);
}

BookOrbitLibrarySync::Summary BookOrbitLibrarySync::run(bool (*cancelled)(), const Progress* progress) {
  Summary summary;
  std::vector<Book> books;
  books.swap(work);
  const unsigned long startMs = millis();
  Reporter reporter(cancelled);
  BookOrbitSyncClient::Session session;
  // Statuses first: one request for up to 40 books, and what the shelves and filters show.
  const BookOrbitStatusSync::Summary states = BookOrbitStatusSync::run(cancelled);
  summary.statesChanged = states.applied + states.sent;
  if (states.failed) {
    summary.failed = true;
    return summary;
  }
  if (books.empty()) return summary;
  size_t done = 0;
  for (const Book& book : books) {
    if (cancelled != nullptr && cancelled()) break;
    report(progress, Step::Sending, done, books.size());
    if (book.stats) {
      const std::string stateDir = BookContentId::stateDirNameForHash(book.hash);
      const size_t sent = BookOrbitStatsUpload::uploadQueuedFrom(stateDir, book.hash, reporter);
      if (sent > 0) {
        summary.statsBooks++;
        summary.statsEvents += sent;
      }
      // A queue that stayed with nothing accepted: the server may be gone for this pass.
      if (sent == 0 && BookOrbitStatsQueue::queuedCount(stateDir) > 0 &&
          (BookOrbitSyncClient::lastHttpCode <= 0 || BookOrbitSyncClient::lastHttpCode == 401)) {
        LOG_ERR("BookOrbit", "Library sync stopped: the server did not take the reading sessions (http %d)",
                BookOrbitSyncClient::lastHttpCode);
        summary.failed = true;
        break;
      }
    }
    if (book.position && !sendPosition(book, summary)) {
      summary.failed = true;
      break;
    }
    done++;
  }
  report(progress, Step::Sending, done, books.size());
  if (summary.statsEvents > 0 || summary.positionsSent > 0) {
    // As the book's own sync does: the sweep record tells the server this reader sends its
    // own reading sessions. A failure is retried by the next sync.
    const auto result = BookOrbitSyncClient::completeSweep(
        SETTINGS.getEffectiveDeviceName(), static_cast<uint32_t>(summary.statsBooks + summary.positionsSent),
        static_cast<uint32_t>(summary.statsEvents), 0);
    if (result != BookOrbitSyncClient::OK) {
      LOG_ERR("BookOrbit", "Library sync: sweep not recorded (http %d)", BookOrbitSyncClient::lastHttpCode);
    }
  }
  LOG_INF("BookOrbit", "Library sync: %u/%u books, sessions %u books %u events, positions sent %u left %u%s (%lu ms)",
          static_cast<unsigned>(done), static_cast<unsigned>(books.size()), static_cast<unsigned>(summary.statsBooks),
          static_cast<unsigned>(summary.statsEvents), static_cast<unsigned>(summary.positionsSent),
          static_cast<unsigned>(summary.positionsLeft), summary.failed ? " failed" : "", millis() - startMs);
  return summary;
}
