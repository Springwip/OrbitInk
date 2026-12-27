#pragma once
#include <cstdint>
#include <string>
#include <vector>

/**
 * One per-page reading event queued for upload to BookOrbit's page-stats endpoint,
 * matching what BookOrbit's own KOReader plugin sends (the server clusters raw page
 * events into reading sessions, which power its time/streak/pace/reading-DNA stats).
 *
 * CrossPoint page numbers are per-chapter and layout-dependent, so events store the
 * overall book position in basis points instead: page N of totalPages=10000, so
 * page/totalPages reproduces the exact reading fraction on any device.
 *
 * `era`/`flags` exist because the X4 has no battery-backed RTC: events recorded
 * before the clock was NTP-confirmed carry CLOCK_APPROXIMATE and the WallClock power
 * era they were stamped in. Same-era events are corrected to exact time at upload
 * (see BookOrbitStatsUpload::uploadQueued); older-era events upload with their
 * checkpoint-approximate stamps.
 */
struct BookOrbitStatEvent {
  uint32_t startTime = 0;        // Page-read start, UTC epoch seconds (possibly approximate)
  uint32_t durationSeconds = 0;  // Dwell time on the page in seconds
  uint16_t page = 0;             // Overall book position in basis points (0-10000)
  uint16_t totalPages = 0;       // BookOrbitStatsQueue::PROGRESS_SCALE (self-describing per event)
  uint16_t era = 0;              // WallClock power era the timestamp was taken in (truncated)
  uint8_t flags = 0;             // FLAG_* bitmask
  uint8_t reserved = 0;

  static constexpr uint8_t FLAG_CLOCK_APPROXIMATE = 0x01;
};
static_assert(sizeof(BookOrbitStatEvent) == 16, "queue file records are raw 16-byte structs");

/**
 * On-SD queue of per-page reading events, one file per book in the book's cache
 * directory (see docs/file-formats.md). The reader buffers events in RAM during a
 * session and appends them as one batch when it closes (never once per page turn),
 * and BookOrbitSyncActivity drains the file on the next successful sync.
 */
class BookOrbitStatsQueue {
 public:
  // Fixed denominator reported to the server as `totalPages`: positions are basis
  // points, so page/totalPages reproduces the exact reading fraction.
  static constexpr uint16_t PROGRESS_SCALE = 10000;

  // Bounds the queue file so a never-synced device cannot grow it unbounded
  // (8000 events = 128KB on SD, some 8000 pages of one book read without a sync). On
  // overflow the OLDEST events are dropped: recent reading is worth more than old backlog.
  static constexpr size_t MAX_QUEUED_EVENTS = 8000;
  // Bounds what stays in RAM (32KB): a session's events before they are queued, and the
  // batches the card refused (see queueSession()).
  static constexpr size_t MAX_HELD_EVENTS = 2000;

  // Appends a batch of events to <bookCachePath>/bookorbit_stats.bin, dropping the
  // oldest queued events if the cap would be exceeded. Returns false on storage
  // failure. An empty batch is a no-op success.
  static bool appendBatch(const std::string& bookCachePath, const std::vector<BookOrbitStatEvent>& events);
  // Same, and reports in `persisted` how many events of the batch, from its start, are in
  // the queue as whole records once the call returns: all of them on success, and on a
  // failure the ones a cut append did write (counted from the file the card kept), so a
  // retry of the rest never queues an event twice. A batch that went over the cap counts
  // the events it dropped as handled.
  static bool appendBatch(const std::string& bookCachePath, const std::vector<BookOrbitStatEvent>& events,
                          size_t& persisted);

  // Queues a reading session's events for upload, and keeps whatever the card refused for a
  // later attempt instead of dropping it: the events outlive the reader that recorded them,
  // in a process-wide hold of at most MAX_HELD_EVENTS events (oldest dropped first). The
  // hold is retried first by every later call, by flushDeferred() and therefore before an
  // upload, a deep sleep or a silent restart. RAM only: a power loss, or a card that still
  // refuses at deep sleep or restart, loses them; each loss is logged and counted
  // (lostEventCount()). Main task only. Returns true when nothing is left held.
  static bool queueSession(const std::string& bookCachePath, const std::vector<BookOrbitStatEvent>& events);

  // Retries every held batch, oldest first. Returns true when nothing is left held.
  static bool flushDeferred();
  // Same, for one book only (before its queue is uploaded).
  static bool flushDeferred(const std::string& bookCachePath);
  // Events held in RAM after a refused append, waiting for a retry.
  static size_t deferredCount();
  // Held events dropped since boot: over the hold's cap, or given up on (dropDeferred()).
  static size_t lostEventCount();
  // Gives up on every held event (counted as lost); for the last moment before power-off
  // when flushDeferred() still failed, so the loss is in the log rather than silent.
  static void dropDeferred(const char* reason);

  // Reads every queued event. Returns false, and keeps the file, when the card fails to
  // open it or to return every record it holds; an absent file (or a discarded queue of
  // another format) yields true with an empty vector.
  // Costs 16 bytes of heap per queued event, so a full queue is 128KB: prefer
  // readRange() for anything that runs beside a TLS session.
  static bool readAll(const std::string& bookCachePath, std::vector<BookOrbitStatEvent>& outEvents);

  // Reads at most maxEvents events starting at firstIndex, in queue order, so a long
  // backlog can be drained a batch at a time instead of held whole (see
  // BookOrbitStatsUpload::uploadQueued). Returns false, and keeps the file, when the card
  // fails to return every event of the range; a range that starts past the end of the
  // queue yields true with no events, one that runs past it the events up to the end.
  static bool readRange(const std::string& bookCachePath, size_t firstIndex, size_t maxEvents,
                        std::vector<BookOrbitStatEvent>& outEvents);

  // Removes the queue file (call after a fully successful upload).
  static void clear(const std::string& bookCachePath);

  // Number of events currently queued for the book (0 for absent/foreign files).
  // Cheap size probe for diagnostics; does not load the events.
  static size_t queuedCount(const std::string& bookCachePath);

  // Captures the current UTC epoch for stamping a session. Prefers the DS3231 RTC
  // (X3; exact), then the system clock kept by WallClock (X4; may be approximate).
  // Sets `outApproximate` when the value may be offset from real time and should be
  // corrected/qualified at upload. Returns false only when no usable clock exists
  // at all (first-ever boot before any checkpoint or NTP) — the timestamp is still
  // written and remains correctable within the same power era.
  static bool captureNow(uint32_t& outEpochSeconds, bool& outApproximate);
};
