#pragma once

#include <BookOrbitStatsQueue.h>

#include <cstdint>
#include <string>
#include <vector>

#include "reading/BookReadingStats.h"
#include "reading/DailyReadingStats.h"
#include "reading/GlobalReadingStats.h"
#include "reading/ReadingSessionJournal.h"
#include "reading/ReadingSessionStats.h"

// What one reading session of a book accumulates before it reaches the book's statistics:
// the reading time, its dated intervals, the session's pace samples, the summary Home
// shows on exit and the BookOrbit page events. The reader keeps the page clock, the render
// lock, the book and its statistics; this object keeps the session counters and the order
// in which they reach the card. Nothing here allocates except the BookOrbit event buffer.
class ReaderStatsSession {
 public:
  // Shorter forward pages are not pace samples (skimming, accidental double turns).
  static constexpr uint32_t MIN_PACE_SAMPLE_SECONDS = 2;

  // Book open: the summary starts from the book's totals, the pace from its stored pace.
  void open(const BookReadingStats& book);
  // Drops the session's uncommitted time and dated intervals (book open, tracking switched).
  void resetCounters();

  // Adds the session to the book and global totals, then starts a new one.
  void commit(BookReadingStats& book, GlobalReadingStats& global);
  bool flushJournal() { return readingSessionJournal.flush(); }
  // The book's statistics were deleted: forget the session's time, pace and events.
  void discardAfterDelete();

  // A page view starts (local time unknown while no page is shown).
  void startInterval(const ReadingStatsDateTime& local, uint8_t utcOffset);
  // A page view of `seconds` ended at `end`: counted now, stored by flushDeferred().
  void acceptPageInterval(const ReadingStatsDateTime& end, uint8_t utcOffset, uint32_t seconds);
  bool hasDeferredInterval() const { return deferredReadingStats.seconds != 0; }
  // Stores the last accepted interval. bookPath and cachePath are null without a book.
  void flushDeferred(const BookReadingStats& book, const GlobalReadingStats& global, const char* bookPath,
                     const std::string* cachePath, bool allowCheckpoint);

  // Idle checkpoints: at most one storage attempt per quiet second.
  void deferSave(const uint32_t now) { statsSaveDelay.defer(now); }
  bool saveDue(const uint32_t now) const { return statsSaveDelay.ready(now); }
  void checkpointJournalWhenDue();
  // After a checkpoint of the book's statistics, also stores the day's minutes and the
  // BookOrbit events read so far: a crash then costs every total the same few minutes.
  void checkpointWhenIdle(const BookReadingStats& book, const GlobalReadingStats& global, const char* bookPath,
                          const std::string* cachePath);
  // Before a restart that skips onExit(); false when a file could not be written.
  bool checkpointBeforeRestart(const BookReadingStats& book, const GlobalReadingStats& global,
                               const std::string* cachePath);

  // Reading pace.
  void armPaceWarmup() { paceSampleWarmupPending = true; }
  bool paceWarmupPending() const { return paceSampleWarmupPending; }
  // True when `seconds` became a pace sample of `book` (the book's pace then needs saving).
  bool recordForwardPageSample(BookReadingStats& book, uint32_t seconds, uint32_t maxSeconds);
  bool timeLeftPace(float& avgSeconds, const char*& source, uint16_t& sampleCount) const;
  void resetPaceSamples();

  // BookOrbit page events, buffered in RAM and queued on the card at each statistics
  // checkpoint and when the session ends, never once per page turn.
  void captureBookOrbitPageEvent(uint32_t dwellSeconds, uint32_t shownSeconds, float overallProgress);
  void queueBookOrbitEvents(const std::string& bookPath, bool trackingActive);

  // Session summary.
  void noteShownProgress(float percent);
  uint32_t sessionSeconds() const { return sessionReadingSeconds; }
  uint32_t summarySeconds() const { return summarySecondsTotal; }
  uint32_t summaryStartPages() const { return summaryStartPageCount; }
  int16_t summaryStartPercentX10() const { return summaryStartProgressX10; }

 private:
  friend struct ReaderStatsSessionProbe;        // T-STATS reads the counters
  friend struct EpubReaderCompletionSmokeTest;  // the pace smoke seeds them

  uint32_t sessionReadingSeconds = 0;
  uint32_t summarySecondsTotal = 0;
  uint32_t summaryStartPageCount = 0;
  uint32_t sessionStartPaceMillis = 0;
  uint32_t sessionPaceSampleSeconds = 0;
  uint32_t statsCheckpointRevision = 0;
  uint32_t sideStoresRevision = 0;    // the checkpoint the day's minutes and events followed
  uint32_t dailyMinutesRecorded = 0;  // part of sessionReadingSeconds the day already holds
  uint16_t sessionStartPaceSampleCount = 0;
  uint16_t sessionPaceSampleCount = 0;
  int16_t summaryStartProgressX10 = -1;
  bool paceSampleWarmupPending = true;
  DailyReadingStats::Session dailyReadingSession;
  ReadingSessionDates readingSessionDates;
  DeferredReadingStatsInterval deferredReadingStats;
  ReadingStatsSaveDelay statsSaveDelay;
  ReadingSessionJournal::Session readingSessionJournal;
  std::vector<BookOrbitStatEvent> pendingBookOrbitEvents;

  // Adds to the day what the session read since the last call. `closing` also hands over the
  // seconds that do not fill one of the file's 10 s units, kept for the next call otherwise.
  void recordDailyMinutes(bool closing);
  void queuePendingEvents(const std::string& bookPath);
  void checkpointBook(const BookReadingStats& book, const GlobalReadingStats& global, const std::string* cachePath);
};
