#include "BookOrbitStatsQueue.h"

#include <HalClock.h>
#include <HalStorage.h>
#include <Logging.h>
#include <OwnedFileSwap.h>
#include <WallClock.h>

#include <algorithm>
#include <cstring>

#include "DaysFromCivil.h"

namespace {
constexpr char QUEUE_FILENAME[] = "/bookorbit_stats.bin";
// 4-byte header: magic + format version. Bump the version if the record layout changes
// and document it in docs/file-formats.md; queues whose header does not match are
// discarded on read and replaced on append, so a bump costs at most the events that
// were still waiting to be uploaded.
constexpr char QUEUE_MAGIC[4] = {'B', 'O', 'Q', '1'};

std::string queuePath(const std::string& bookCachePath) { return bookCachePath + QUEUE_FILENAME; }

// The RTC chip (DS3231 on the X3, PCF8563 on the EEGO A4) is kept in UTC (see HalClock).
// Read uncached and to the second: getDateTime() only has minutes and a 10 s cache, which
// stamped every page of a minute with the same start, up to 69 s early (field log J1).
bool rtcUtcEpoch(uint32_t& outEpochSeconds) {
  if (!halClock.isAvailable()) {
    return false;  // no chip: the caller falls back to the (correctable) system clock
  }
  uint16_t year = 0;
  uint8_t month = 0;
  uint8_t day = 0;
  uint8_t hour = 0;
  uint8_t minute = 0;
  uint8_t second = 0;
#ifdef SIMULATOR
  // The simulator package's HalClock has no getReadingDateTime().
  if (!halClock.getDateTime(year, month, day, hour, minute)) {
    return false;
  }
#else
  if (!halClock.getReadingDateTime(year, month, day, hour, minute, second)) {
    return false;
  }
#endif
  if (year < 2020 || year > 2100 || month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59 ||
      second > 59) {
    return false;
  }
  const int32_t days = daysFromCivil(year, month, day);
  outEpochSeconds = static_cast<uint32_t>(days) * 86400u + hour * 3600u + minute * 60u + second;
  return true;
}
}  // namespace

namespace {
enum class Header : uint8_t {
  Ok,
  Foreign,  // a whole header from another format, or none at all: no record of ours to keep
  Unread,   // the card did not answer: the queue may be intact, so it is kept
};

// Reads the header of an open queue. Only a header that was read whole and is not ours
// lets the caller discard the file; a failed read never does.
Header readHeader(FsFile& file) {
  if (file.fileSize() < sizeof(QUEUE_MAGIC)) return Header::Foreign;
  char magic[sizeof(QUEUE_MAGIC)] = {};
  if (file.read(magic, sizeof(magic)) != static_cast<int>(sizeof(magic))) return Header::Unread;
  return memcmp(magic, QUEUE_MAGIC, sizeof(QUEUE_MAGIC)) == 0 ? Header::Ok : Header::Foreign;
}

size_t recordCount(FsFile& file) { return (file.fileSize() - sizeof(QUEUE_MAGIC)) / sizeof(BookOrbitStatEvent); }

// A trim cut short by a power loss leaves the previous queue in its .bak: put it back before
// the queue is read or written again.
bool recoverQueue(const std::string& path) {
  if (OwnedFileSwap::recover(path)) return true;
  LOG_ERR("BOQ", "Cannot restore the stats queue left by an interrupted trim: %s", path.c_str());
  return false;
}

// Rebuilds the queue in <path>.tmp from the whole records it keeps (from `firstKept` of the
// `existingCount` it holds) followed by `events` from `firstEvent`, then swaps it in: the
// previous queue stays whole (as <path>.bak during the swap) until the new one is, so a
// power cut never costs the events it was keeping. The kept records are copied a block at a
// time instead of being read whole into the heap (32 KB for a full queue).
bool rebuildQueue(const std::string& path, const size_t existingCount, const size_t firstKept,
                  const std::vector<BookOrbitStatEvent>& events, const size_t firstEvent) {
  const std::string stage = path + ".tmp";
  FsFile source;
  if (existingCount > firstKept) {
    if (!Storage.openFileForRead("BOQ", path.c_str(), source) ||
        !source.seek(sizeof(QUEUE_MAGIC) + firstKept * sizeof(BookOrbitStatEvent))) {
      LOG_ERR("BOQ", "Cannot read the stats queue to rebuild it; keeping it: %s", path.c_str());
      if (source.isOpen()) source.close();
      return false;
    }
  }
  FsFile file;
  if (!Storage.openFileForWrite("BOQ", stage.c_str(), file)) {
    LOG_ERR("BOQ", "Failed to open stats queue for rewrite: %s", stage.c_str());
    if (source.isOpen()) source.close();
    return false;
  }
  bool ok = file.write(QUEUE_MAGIC, sizeof(QUEUE_MAGIC)) == sizeof(QUEUE_MAGIC);
  // 32 records, 512 bytes of stack: one SD block per read and write, on the reader's exit
  // path, which holds no other large frame.
  constexpr size_t kBlockRecords = 32;
  BookOrbitStatEvent block[kBlockRecords];
  for (size_t left = existingCount - std::min(existingCount, firstKept); ok && left > 0;) {
    const size_t n = std::min(left, kBlockRecords);
    const int bytes = static_cast<int>(n * sizeof(BookOrbitStatEvent));
    ok = source.read(block, bytes) == bytes && file.write(block, bytes) == static_cast<size_t>(bytes);
    left -= n;
  }
  if (source.isOpen()) source.close();
  for (size_t i = firstEvent; ok && i < events.size(); i++) {
    ok = file.write(&events[i], sizeof(BookOrbitStatEvent)) == sizeof(BookOrbitStatEvent);
  }
  ok = file.sync() && ok;
  ok = file.close() && ok;
  if (ok && OwnedFileSwap::publish(path, stage)) return true;
  LOG_ERR("BOQ", "Failed to rewrite stats queue; keeping the previous one: %s", path.c_str());
  Storage.remove(stage.c_str());
  return false;
}
}  // namespace

bool BookOrbitStatsQueue::appendBatch(const std::string& bookCachePath, const std::vector<BookOrbitStatEvent>& events) {
  size_t persisted = 0;
  return appendBatch(bookCachePath, events, persisted);
}

bool BookOrbitStatsQueue::appendBatch(const std::string& bookCachePath, const std::vector<BookOrbitStatEvent>& events,
                                      size_t& persisted) {
  persisted = 0;
  if (events.empty()) {
    return true;
  }
  if (bookCachePath.empty()) {
    LOG_ERR("BOQ", "No state directory for this book; dropping %u event(s)", (unsigned)events.size());
    return false;
  }
  const std::string path = queuePath(bookCachePath);
  if (!recoverQueue(path)) return false;

  // Never append onto a queue with an old/foreign header: readAll() would discard
  // the whole file — including the records we are about to add. Recreate it instead.
  size_t existingCount = 0;
  bool torn = false;  // a cut append left part of a record at the end
  if (Storage.exists(path.c_str())) {
    FsFile existing;
    if (!Storage.openFileForRead("BOQ", path.c_str(), existing)) {
      LOG_ERR("BOQ", "Cannot open stats queue; keeping it and these %u event(s) unqueued: %s", (unsigned)events.size(),
              path.c_str());
      return false;
    }
    const Header header = readHeader(existing);
    if (header == Header::Ok) {
      existingCount = recordCount(existing);
      torn = (existing.fileSize() - sizeof(QUEUE_MAGIC)) % sizeof(BookOrbitStatEvent) != 0;
    }
    existing.close();
    if (header == Header::Unread) {
      LOG_ERR("BOQ", "Cannot read stats queue header; keeping it: %s", path.c_str());
      return false;
    }
    if (header == Header::Foreign) {
      LOG_INF("BOQ", "Replacing old-format stats queue: %s", path.c_str());
      Storage.remove(path.c_str());
    }
  }

  // Over the cap the OLDEST events go (recent reading beats stale backlog). After a cut
  // append, the queue is rebuilt from its whole records: appending after the partial one
  // would shift every later record off its 16-byte boundary.
  if (torn || existingCount + events.size() > MAX_QUEUED_EVENTS) {
    const size_t total = existingCount + events.size();
    const size_t dropped = total > MAX_QUEUED_EVENTS ? total - MAX_QUEUED_EVENTS : 0;
    const size_t firstKept = std::min(dropped, existingCount);
    const size_t firstEvent = dropped - firstKept;
    if (dropped > 0) LOG_INF("BOQ", "Stats queue over cap; dropping %u oldest events", (unsigned)dropped);
    if (torn)
      LOG_ERR("BOQ", "Stats queue ends inside a record; rebuilding it from its %u whole events",
              (unsigned)existingCount);
    // The rebuilt queue replaces the old one whole or not at all.
    if (!rebuildQueue(path, existingCount, firstKept, events, firstEvent)) return false;
    persisted = events.size();
    return true;
  }

  FsFile file = Storage.open(path.c_str(), O_WRONLY | O_CREAT | O_APPEND);
  if (!file) {
    LOG_ERR("BOQ", "Failed to open stats queue for append: %s", path.c_str());
    return false;
  }

  bool ok = true;
  if (file.fileSize() == 0) {
    ok = file.write(QUEUE_MAGIC, sizeof(QUEUE_MAGIC)) == sizeof(QUEUE_MAGIC);
  }
  for (size_t i = 0; ok && i < events.size(); i++) {
    ok = file.write(&events[i], sizeof(BookOrbitStatEvent)) == sizeof(BookOrbitStatEvent);
  }
  const size_t totalBytes = file.fileSize();
  ok = file.close() && ok;
  if (!ok) {
    // Count what the card kept rather than what write() reported: only whole records
    // after the ones the queue already held are this batch's, and a retry starts after
    // them. A queue whose header did not survive holds none of them.
    FsFile kept;
    if (Storage.openFileForRead("BOQ", path.c_str(), kept)) {
      if (readHeader(kept) == Header::Ok) {
        const size_t now = recordCount(kept);
        persisted = now > existingCount ? std::min(now - existingCount, events.size()) : 0;
      }
      kept.close();
    }
    LOG_ERR("BOQ", "Failed to append stats queue batch; %u of %u event(s) written", (unsigned)persisted,
            (unsigned)events.size());
  } else {
    persisted = events.size();
    // INF so field logs show whether a session's events reached the SD queue (and
    // how many the file holds) — key evidence when sessions go missing at sync.
    LOG_INF("BOQ", "Queued %u events (file now holds %u)", (unsigned)events.size(),
            (unsigned)((totalBytes - sizeof(QUEUE_MAGIC)) / sizeof(BookOrbitStatEvent)));
  }
  return ok;
}

bool BookOrbitStatsQueue::readAll(const std::string& bookCachePath, std::vector<BookOrbitStatEvent>& outEvents) {
  outEvents.clear();
  const std::string path = queuePath(bookCachePath);
  if (!recoverQueue(path)) return false;
  if (!Storage.exists(path.c_str())) {
    return true;
  }

  FsFile file;
  if (!Storage.openFileForRead("BOQ", path.c_str(), file)) {
    return false;
  }

  const Header header = readHeader(file);
  if (header != Header::Ok) {
    file.close();
    if (header == Header::Unread) {
      LOG_ERR("BOQ", "Cannot read stats queue header; keeping it: %s", path.c_str());
      return false;
    }
    LOG_ERR("BOQ", "Old or bad stats queue header, discarding queue: %s", path.c_str());
    Storage.remove(path.c_str());
    return true;
  }

  // Every whole record the file holds must come back: a read that stops early is a card
  // error, never the end of the queue.
  const size_t expected = std::min(recordCount(file), MAX_QUEUED_EVENTS);
  outEvents.reserve(expected);
  BookOrbitStatEvent event;
  while (outEvents.size() < expected && file.read(&event, sizeof(event)) == static_cast<int>(sizeof(event))) {
    outEvents.push_back(event);
  }
  file.close();
  if (outEvents.size() != expected) {
    LOG_ERR("BOQ", "Stats queue read stopped at %u of %u events: %s", (unsigned)outEvents.size(), (unsigned)expected,
            path.c_str());
    outEvents.clear();
    return false;
  }
  return true;
}

bool BookOrbitStatsQueue::readRange(const std::string& bookCachePath, const size_t firstIndex, const size_t maxEvents,
                                    std::vector<BookOrbitStatEvent>& outEvents) {
  outEvents.clear();
  if (maxEvents == 0 || firstIndex >= MAX_QUEUED_EVENTS) {
    return true;
  }
  const std::string path = queuePath(bookCachePath);
  if (!recoverQueue(path)) return false;
  if (!Storage.exists(path.c_str())) {
    return true;
  }

  FsFile file;
  if (!Storage.openFileForRead("BOQ", path.c_str(), file)) {
    return false;
  }

  const Header header = readHeader(file);
  if (header != Header::Ok) {
    file.close();
    if (header == Header::Unread) {
      LOG_ERR("BOQ", "Cannot read stats queue header; keeping it: %s", path.c_str());
      return false;
    }
    LOG_ERR("BOQ", "Old or bad stats queue header, discarding queue: %s", path.c_str());
    Storage.remove(path.c_str());
    return true;
  }

  const size_t available = std::min(recordCount(file), MAX_QUEUED_EVENTS);
  if (firstIndex >= available) {
    file.close();
    return true;  // past the end of the queue
  }
  if (!file.seek(sizeof(QUEUE_MAGIC) + firstIndex * sizeof(BookOrbitStatEvent))) {
    LOG_ERR("BOQ", "Failed to seek stats queue to event %u: %s", (unsigned)firstIndex, path.c_str());
    file.close();
    return false;
  }

  // Never read past the cap readAll() enforces, so both paths agree on what the queue
  // contains even if a file from a future format grew beyond it. Every event of the range
  // must come back: a short read is a card error, and the upload that would follow it
  // clears the queue as if the missing events had been sent.
  const size_t expected = std::min(maxEvents, available - firstIndex);
  outEvents.reserve(expected);
  BookOrbitStatEvent event;
  while (outEvents.size() < expected && file.read(&event, sizeof(event)) == static_cast<int>(sizeof(event))) {
    outEvents.push_back(event);
  }
  file.close();
  if (outEvents.size() != expected) {
    LOG_ERR("BOQ", "Stats queue read stopped at event %u of %u: %s", (unsigned)(firstIndex + outEvents.size()),
            (unsigned)(firstIndex + expected), path.c_str());
    outEvents.clear();
    return false;
  }
  return true;
}

size_t BookOrbitStatsQueue::queuedCount(const std::string& bookCachePath) {
  const std::string path = queuePath(bookCachePath);
  if (!recoverQueue(path)) return 0;
  if (!Storage.exists(path.c_str())) return 0;
  FsFile file;
  if (!Storage.openFileForRead("BOQ", path.c_str(), file)) return 0;
  const size_t count = readHeader(file) == Header::Ok ? recordCount(file) : 0;
  file.close();
  return count;
}

void BookOrbitStatsQueue::clear(const std::string& bookCachePath) {
  const std::string path = queuePath(bookCachePath);
  recoverQueue(path);  // a leftover .bak would otherwise come back as the queue
  if (Storage.exists(path.c_str())) {
    Storage.remove(path.c_str());
  }
}

bool BookOrbitStatsQueue::captureNow(uint32_t& outEpochSeconds, bool& outApproximate) {
  if (rtcUtcEpoch(outEpochSeconds)) {
    outApproximate = false;  // battery-backed RTC chip: genuinely absolute time
    return true;
  }

  const bool plausible = WallClock::now(outEpochSeconds);
  // The system clock runs on the internal RC oscillator and drifts by minutes across
  // long deep sleeps, so even an NTP-confirmed clock goes stale. Every system-clock
  // stamp is therefore marked correctable and re-resolved against fresh NTP at
  // upload time (see BookOrbitStatsUpload::uploadQueued).
  outApproximate = true;
  return plausible || outEpochSeconds != 0;
}

namespace {
// Batches the card refused, oldest first, waiting for a retry. Process-wide so they
// outlive the reader that recorded them; bounded by MAX_QUEUED_EVENTS events in all.
struct HeldBatch {
  std::string bookCachePath;
  std::vector<BookOrbitStatEvent> events;
};
std::vector<HeldBatch> held;
size_t heldEvents = 0;
size_t lostEvents = 0;

void hold(const std::string& bookCachePath, const std::vector<BookOrbitStatEvent>& events, const size_t first) {
  if (first >= events.size()) return;
  // Merge into the book's own held batch so one book never has two, out of order.
  HeldBatch* batch = nullptr;
  for (auto& h : held) {
    if (h.bookCachePath == bookCachePath) batch = &h;
  }
  if (!batch) {
    held.push_back(HeldBatch{bookCachePath, {}});
    batch = &held.back();
  }
  batch->events.insert(batch->events.end(), events.begin() + static_cast<std::ptrdiff_t>(first), events.end());
  heldEvents += events.size() - first;
  // Over the cap the oldest go, as in the queue itself.
  while (heldEvents > BookOrbitStatsQueue::MAX_QUEUED_EVENTS && !held.empty()) {
    auto& oldest = held.front().events;
    const size_t drop = std::min(oldest.size(), heldEvents - BookOrbitStatsQueue::MAX_QUEUED_EVENTS);
    oldest.erase(oldest.begin(), oldest.begin() + static_cast<std::ptrdiff_t>(drop));
    heldEvents -= drop;
    lostEvents += drop;
    LOG_ERR("BOQ", "Held stats over cap; dropped %u oldest event(s)", (unsigned)drop);
    if (oldest.empty()) held.erase(held.begin());
  }
}

bool isHeld(const std::string& bookCachePath) {
  for (const auto& h : held) {
    if (h.bookCachePath == bookCachePath) return true;
  }
  return false;
}

// Retries held batches (all, or one book's). Each keeps only what the card did not take.
bool retryHeld(const std::string* onlyBook) {
  for (size_t i = 0; i < held.size();) {
    HeldBatch& h = held[i];
    if (onlyBook && h.bookCachePath != *onlyBook) {
      i++;
      continue;
    }
    size_t persisted = 0;
    const bool ok = BookOrbitStatsQueue::appendBatch(h.bookCachePath, h.events, persisted);
    heldEvents -= persisted;
    if (ok) {
      LOG_INF("BOQ", "Queued %u held event(s) for %s", (unsigned)persisted, h.bookCachePath.c_str());
      held.erase(held.begin() + static_cast<std::ptrdiff_t>(i));
      continue;
    }
    h.events.erase(h.events.begin(), h.events.begin() + static_cast<std::ptrdiff_t>(persisted));
    i++;
  }
  if (held.empty()) {
    held.shrink_to_fit();
    return true;
  }
  return onlyBook && !isHeld(*onlyBook);
}
}  // namespace

bool BookOrbitStatsQueue::queueSession(const std::string& bookCachePath,
                                       const std::vector<BookOrbitStatEvent>& events) {
  // Older held events first, so a book's queue stays in reading order.
  const bool heldQueued = retryHeld(nullptr);
  if (events.empty()) return heldQueued;
  if (isHeld(bookCachePath)) {
    // The book's earlier events are still refused: keep the new ones behind them.
    hold(bookCachePath, events, 0);
    return false;
  }
  size_t persisted = 0;
  if (appendBatch(bookCachePath, events, persisted)) return heldQueued;
  hold(bookCachePath, events, persisted);
  LOG_ERR("BOQ", "Holding %u unqueued event(s) for a later attempt (%u held in all)",
          (unsigned)(events.size() - persisted), (unsigned)heldEvents);
  return false;
}

bool BookOrbitStatsQueue::flushDeferred() { return retryHeld(nullptr); }

bool BookOrbitStatsQueue::flushDeferred(const std::string& bookCachePath) { return retryHeld(&bookCachePath); }

size_t BookOrbitStatsQueue::deferredCount() { return heldEvents; }

size_t BookOrbitStatsQueue::lostEventCount() { return lostEvents; }

void BookOrbitStatsQueue::dropDeferred(const char* reason) {
  if (heldEvents == 0) return;
  LOG_ERR("BOQ", "Dropping %u held reading event(s): %s", (unsigned)heldEvents, reason ? reason : "");
  lostEvents += heldEvents;
  heldEvents = 0;
  held.clear();
  held.shrink_to_fit();
}
