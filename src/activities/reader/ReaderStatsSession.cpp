#include "ReaderStatsSession.h"

#include <Logging.h>
#include <WallClock.h>

#include <algorithm>

#include "BookOrbitCredentialStore.h"
#include "reading/ReadingDailyMinutes.h"
#include "reading/ReadingPace.h"
#include "reading/ReadingStatsUtils.h"
#include "reading/SessionSummary.h"
#include "util/BookContentId.h"

void ReaderStatsSession::open(const BookReadingStats& book) {
  summarySecondsTotal = 0;
  summaryStartPageCount = book.totalPagesTurned;
  summaryStartProgressX10 = -1;
  sessionStartPaceMillis = book.averageForwardPageMillis();
  sessionStartPaceSampleCount = book.paceSampleCount;
}

void ReaderStatsSession::resetCounters() {
  sessionReadingSeconds = 0;
  dailyMinutesRecorded = 0;
  statsCheckpointRevision = 0;
  sideStoresRevision = 0;
  dailyReadingSession.reset();
  readingSessionDates.reset();
}

void ReaderStatsSession::recordDailyMinutes(const bool closing) {
  constexpr uint32_t UNIT_SECONDS = 10;
  uint32_t seconds = sessionReadingSeconds - dailyMinutesRecorded;
  if (!closing) seconds -= seconds % UNIT_SECONDS;
  if (seconds < UNIT_SECONDS) return;
  ReadingDailyMinutes::recordSession(seconds);
  dailyMinutesRecorded += seconds;
}

void ReaderStatsSession::commit(BookReadingStats& book, GlobalReadingStats& global) {
  readingSessionJournal.flush();
  commitReadingSession(book, global, sessionReadingSeconds, &readingSessionDates);
  recordDailyMinutes(/*closing=*/true);
  summarySecondsTotal += sessionReadingSeconds;
  sessionReadingSeconds = 0;
  dailyMinutesRecorded = 0;
  readingSessionDates.reset();
  statsCheckpointRevision = 0;
  sideStoresRevision = 0;
}

void ReaderStatsSession::discardAfterDelete() {
  sessionReadingSeconds = 0;
  dailyMinutesRecorded = 0;
  statsCheckpointRevision = 0;
  sideStoresRevision = 0;
  dailyReadingSession.reset();
  resetPaceSamples();
  readingSessionDates.reset();
  pendingBookOrbitEvents.clear();
}

void ReaderStatsSession::startInterval(const ReadingStatsDateTime& local, const uint8_t utcOffset) {
  dailyReadingSession.start(local, utcOffset);
  readingSessionDates.start(local, utcOffset);
  readingSessionJournal.start(local, utcOffset);
}

void ReaderStatsSession::acceptPageInterval(const ReadingStatsDateTime& end, const uint8_t utcOffset,
                                            const uint32_t seconds) {
  sessionReadingSeconds = sessionReadingSeconds > UINT32_MAX - seconds ? UINT32_MAX : sessionReadingSeconds + seconds;
  readingSessionDates.accept(end, utcOffset, seconds);
  deferredReadingStats = {end, seconds, utcOffset};
}

void ReaderStatsSession::flushDeferred(const BookReadingStats& book, const GlobalReadingStats& global,
                                       const char* bookPath, const std::string* cachePath, const bool allowCheckpoint) {
  if (deferredReadingStats.seconds == 0) return;
  const auto interval = deferredReadingStats;
  deferredReadingStats = {};
  if (bookPath &&
      !readingSessionJournal.accept(bookPath, interval.end, interval.utcOffset, interval.seconds, allowCheckpoint)) {
    LOG_ERR("SessionStats", "Reading session checkpoint deferred");
  }
  if (allowCheckpoint) checkpointBook(book, global, cachePath);
  if (!dailyReadingSession.accept(interval.end, interval.utcOffset, interval.seconds, sessionReadingSeconds,
                                  allowCheckpoint)) {
    LOG_ERR("DailyStats", "Cannot record accepted reading interval");
  }
}

void ReaderStatsSession::checkpointBook(const BookReadingStats& book, const GlobalReadingStats& global,
                                        const std::string* cachePath) {
  if (cachePath && readingSessionJournal.revision() != statsCheckpointRevision &&
      saveReadingSessionCheckpoint(book, global, sessionReadingSeconds, &readingSessionDates, *cachePath)) {
    statsCheckpointRevision = readingSessionJournal.revision();
  }
}

void ReaderStatsSession::checkpointJournalWhenDue() {
  if (!readingSessionJournal.checkpointIfDue()) LOG_ERR("SessionStats", "Reading session checkpoint deferred");
}

void ReaderStatsSession::checkpointWhenIdle(const BookReadingStats& book, const GlobalReadingStats& global,
                                            const char* bookPath, const std::string* cachePath) {
  checkpointBook(book, global, cachePath);
  if (statsCheckpointRevision != sideStoresRevision) {
    sideStoresRevision = statsCheckpointRevision;
    recordDailyMinutes(/*closing=*/false);
    if (bookPath) queuePendingEvents(bookPath);
  }
  if (!DailyReadingStats::checkpointIfDue()) LOG_ERR("DailyStats", "Reading counters checkpoint deferred");
}

bool ReaderStatsSession::checkpointBeforeRestart(const BookReadingStats& book, const GlobalReadingStats& global,
                                                 const std::string* cachePath) {
  bool saved = readingSessionJournal.checkpoint();
  if (cachePath &&
      !saveReadingSessionCheckpoint(book, global, sessionReadingSeconds, &readingSessionDates, *cachePath)) {
    saved = false;
  }
  // The restart skips commit(), the only other place the day gets the session's minutes.
  recordDailyMinutes(/*closing=*/false);
  return saved;
}

bool ReaderStatsSession::recordForwardPageSample(BookReadingStats& book, const uint32_t seconds,
                                                 const uint32_t maxSeconds) {
  if (paceSampleWarmupPending) {
    paceSampleWarmupPending = false;
    return false;
  }

  if (seconds < MIN_PACE_SAMPLE_SECONDS) {
    return false;
  }

  if (seconds > maxSeconds) {
    return false;
  }

  if (sessionPaceSampleCount < UINT16_MAX && sessionPaceSampleSeconds <= UINT32_MAX - static_cast<uint32_t>(seconds)) {
    sessionPaceSampleSeconds += seconds;
    sessionPaceSampleCount++;
  }

  book.recordForwardPageRead(seconds);
  const uint32_t paceMillis = ReadingPace::estimateMillis(sessionStartPaceMillis, sessionStartPaceSampleCount,
                                                          sessionPaceSampleSeconds, sessionPaceSampleCount);
  // Persist the same gradual estimate the status bar uses, including short sessions.
  if (paceMillis > 0) book.setAverageForwardPageMillis(paceMillis);
  return true;
}

bool ReaderStatsSession::timeLeftPace(float& avgSeconds, const char*& source, uint16_t& sampleCount) const {
  const uint32_t millis = ReadingPace::estimateMillis(sessionStartPaceMillis, sessionStartPaceSampleCount,
                                                      sessionPaceSampleSeconds, sessionPaceSampleCount);
  avgSeconds = static_cast<float>(millis) / 1000.0f;
  sampleCount = sessionPaceSampleCount > 0 ? sessionPaceSampleCount : sessionStartPaceSampleCount;
  source = millis == 0 ? "none" : sessionPaceSampleCount == 0 ? "stored_pace" : "blended_session_pace";
  return millis > 0;
}

void ReaderStatsSession::resetPaceSamples() {
  sessionPaceSampleSeconds = 0;
  sessionPaceSampleCount = 0;
  sessionStartPaceMillis = 0;
  sessionStartPaceSampleCount = 0;
}

void ReaderStatsSession::captureBookOrbitPageEvent(const uint32_t dwellSeconds, const uint32_t shownSeconds,
                                                   const float overallProgress) {
  if (!BOOKORBIT_STORE.hasCredentials()) {
    return;
  }
  // Hard bound on session RAM (16 bytes per event); the SD queue applies the same
  // cap with drop-oldest on flush.
  if (pendingBookOrbitEvents.size() >= BookOrbitStatsQueue::MAX_QUEUED_EVENTS) {
    return;
  }

  uint32_t nowEpoch = 0;
  bool approximate = true;
  BookOrbitStatsQueue::captureNow(nowEpoch, approximate);
  if (nowEpoch == 0) {
    return;  // no usable clock at all; same-era correction has nothing to anchor on
  }

  BookOrbitStatEvent event;
  event.startTime = bookOrbitPageStart(nowEpoch, std::max(shownSeconds, dwellSeconds));
  event.durationSeconds = std::min<uint32_t>(dwellSeconds, BOOKORBIT_PAGE_MAX_SECONDS);
  event.page = static_cast<uint16_t>(overallProgress * BookOrbitStatsQueue::PROGRESS_SCALE + 0.5f);
  event.totalPages = BookOrbitStatsQueue::PROGRESS_SCALE;
  event.era = static_cast<uint16_t>(WallClock::era());
  event.flags = approximate ? BookOrbitStatEvent::FLAG_CLOCK_APPROXIMATE : 0;

  // Reserve in chunks so a long session doesn't realloc on every page turn.
  if (pendingBookOrbitEvents.size() == pendingBookOrbitEvents.capacity()) {
    pendingBookOrbitEvents.reserve(pendingBookOrbitEvents.size() + 64);
  }
  pendingBookOrbitEvents.push_back(event);
}

void ReaderStatsSession::queueBookOrbitEvents(const std::string& bookPath, const bool trackingActive) {
  // What the last checkpoint left (never once per page turn); drained on the next BookOrbit
  // sync of this book.
  if (!pendingBookOrbitEvents.empty()) {
    queuePendingEvents(bookPath);
  } else if (trackingActive && BOOKORBIT_STORE.hasCredentials()) {
    // A "vanished" session often never produced events at all: page turns only
    // qualify with real dwell time, like the reading-pace stats.
    LOG_INF("BookOrbit", "No qualifying page events to queue for this session");
  }
}

void ReaderStatsSession::queuePendingEvents(const std::string& bookPath) {
  if (pendingBookOrbitEvents.empty()) return;
  // What the card refuses is held beyond this reader and retried, never dropped here.
  BookOrbitStatsQueue::queueSession(BookContentId::bookStateDir(bookPath), pendingBookOrbitEvents);
  pendingBookOrbitEvents.clear();
}

void ReaderStatsSession::noteShownProgress(const float percent) {
  if (summaryStartProgressX10 < 0) summaryStartProgressX10 = SessionSummary::percentX10(percent);
}
