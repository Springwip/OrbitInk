#!/usr/bin/env python3
"""T-STATS: replay a reading session through the EPUB reader's production statistics code.

The reader's statistics methods are compiled against the real statistics modules (book,
global and daily stores, session commit and checkpoint) on an in-memory card,
with a fake clock and fakes for the rest of the reader. A scripted session (pages read
forward and back, short and idle pages, menus, idle checkpoints, tracking switched off
and on, a restart checkpoint, exit, a second session that resets the pace and deletes
the statistics) prints the session state after each step, the BookOrbit events queued,
and every byte the card ends up holding. The output must match
scripts/test_reader_stats_session.expected byte for byte: a refactor of the reader's
statistics must not change one byte a reader writes or one event it sends.

Run with --update to rewrite the expected output after an intended behaviour change.
"""
from pathlib import Path
import argparse
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
READER = ROOT / "src/activities/reader/EpubReaderActivity.cpp"
EXPECTED = Path(__file__).with_suffix(".expected")

# The reader's statistics methods, pasted from production as they are.
METHODS = (
    "void EpubReaderActivity::pauseReadingPaceTimer(",
    "void EpubReaderActivity::commitReadingStatsSession(",
    "void EpubReaderActivity::finalizeReadingStatsOnExit(",
    "void EpubReaderActivity::offerSessionSummary(",
    "void EpubReaderActivity::syncStatsTrackingState(",
    "void EpubReaderActivity::resumeReadingPaceTimer(",
    "void EpubReaderActivity::armReadingPaceWarmup(",
    "bool EpubReaderActivity::forwardPageReadElapsed(",
    "bool EpubReaderActivity::currentPageReadingSecondsForStats(",
    "void EpubReaderActivity::captureCurrentPageStatEvent(",
    "void EpubReaderActivity::capturePageStatEvent(",
    "void EpubReaderActivity::flushBookOrbitReadingEvents(",
    "void EpubReaderActivity::recordCurrentPageReadingTime(",
    "void EpubReaderActivity::checkpointReadingStatsWhenIdle(",
    "void EpubReaderActivity::flushDeferredReadingStats(",
    "void EpubReaderActivity::recordForwardPagePaceSample(",
    "bool EpubReaderActivity::getTimeLeftPaceSeconds(",
    "void EpubReaderActivity::startDailyReadingInterval(",
    "bool EpubReaderActivity::checkpointReadingStatsBeforeRestart(",
    "void EpubReaderActivity::resetReadingPaceData(",
    "void EpubReaderActivity::resetCurrentBookStatsAfterDelete(",
    "void EpubReaderActivity::applyBookStatsEditsFromDisk(",
)


def method(source, signature):
    start = source.index(signature)
    cursor = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[cursor] == "{") - (source[cursor] == "}")
        cursor += 1
    return source[start:cursor] + "\n"


def between(source, first, last):
    start = source.index(first)
    end = source.index(last, start) + len(last)
    return source[start:end]


def production():
    source = READER.read_text()
    constants = ""
    for name in ("MIN_READING_STATS_PAGE_MS", "MIN_READING_PACE_SAMPLE_SECONDS"):
        start = source.index("constexpr", source.index(name) - 40)
        constants += source[start:source.index("\n", start) + 1]
        assert name in constants
    text = constants + "".join(method(source, signature) for signature in METHODS)
    # Book open: what onEnter() sets up for the statistics, in production order.
    opening = between(source, "  // Load reading stats and record session start time.\n",
                      "  statsSession.resetCounters();\n")
    globals_load = "  globalStats = GlobalReadingStats::load();\n"
    assert globals_load in source
    text += "void EpubReaderActivity::openStats() {\n" + opening + globals_load + "}\n"
    # The end of render(): drains the page-turn interval once the page is on the panel.
    render = method(source, "void EpubReaderActivity::render(")
    guard = render[render.index("{") + 1:render.index("  } flushStats{*this};") + len("  } flushStats{*this};")]
    text += ("void EpubReaderActivity::renderPage() { RenderLock renderLock(*this);" + guard +
             "\n  pageShownAtMs = millis(); startDailyReadingInterval();\n}\n")
    # pageTurn() itself is too large to paste; check that the statistics lines the scenario
    # mirrors (turnForward / turnBack below) are still the production ones.
    turn = method(source, "void EpubReaderActivity::pageTurn(")
    for line in ("const bool shouldRecordForwardRead = forwardPageReadElapsed(forwardReadSeconds, source);",
                 "recordCurrentPageReadingTime(source, /*deferStorage=*/true);",
                 "recordForwardPagePaceSample(forwardReadSeconds, source);",
                 "stats.totalPagesTurned++;", "globalStats.totalPagesTurned++;",
                 "armReadingPaceWarmup(\"back_page\");"):
        assert line in turn, line
    return text


FIXTURE = r'''
#include <algorithm>
#include <cassert>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include <HalStorage.h>
#include <HalClock.h>
#include <CrossPointSettings.h>
#include "BookReadingStats.h"
#include "GlobalReadingStats.h"
#include "DailyReadingStats.h"
#include "ReadingDailyMinutes.h"
#include "ReadingSessionStats.h"
#include "ReadingStatsUtils.h"
#include "harness_support.h"
#include "BookStatsTracking.h"
#include "ReadingPace.h"
#include "ReaderStatsSession.h"
#include <Logging.h>
#include <atomic>

// The reader's clock, in step with the wall clock the date helpers read.
unsigned long nowMs = 100000;
unsigned long millis() { return nowMs; }
void advance(uint32_t seconds) {
  nowMs += seconds * 1000UL;
  uint32_t total = halClock.second + halClock.minute * 60u + halClock.hour * 3600u + seconds;
  while (total >= 86400u) { total -= 86400u; halClock.day++; }
  halClock.hour = total / 3600u; halClock.minute = (total / 60u) % 60u; halClock.second = total % 60u;
}

struct Book {
  std::string path = "/books/Example.epub";
  std::string cachePath = "/.orbitink/epub_1234";
  const std::string& getPath() const { return path; }
  const std::string& getCachePath() const { return cachePath; }
  std::string getTitle() const { return "Example"; }
  void setupCacheDir() const { Storage.mkdir("/.orbitink"); Storage.mkdir("/.orbitink/epub_1234"); }
  float calculateSizeProgress(int spine, float chapter) const { return (spine + chapter) / 4.0f; }
};
struct Section {
  int pageCount = 10; int currentPage = 0; int estimated = 0;
  int estimatedTotalPages() const { return estimated > pageCount ? estimated : pageCount; }
};
struct Input { bool pending = false; bool hasPendingActivity() const { return pending; } };
struct TurnQueue { bool hasPending() const { return false; } };
struct StablePace {};

class EpubReaderActivity;
bool renderLockHeld = false;
struct RenderLock {
  enum class Mode { Try };
  bool owns = false;
  explicit RenderLock(EpubReaderActivity&) { assert(!renderLockHeld); renderLockHeld = owns = true; }
  explicit RenderLock(Mode) { owns = !renderLockHeld; if (owns) renderLockHeld = true; }
  ~RenderLock() { if (owns) renderLockHeld = false; }
  bool ownsLock() const { return owns; }
  static bool heldByCurrentTask() { return renderLockHeld; }
};

class EpubReaderActivity {
 public:
  Book book; Book* epub = &book;
  Section sectionStorage; Section* section = &sectionStorage;
  int currentSpineIndex = 1;
  bool activeFootnotePreview = false;
  unsigned long pageShownAtMs = 0UL;
  Input mappedInput; TurnQueue pendingManualPageTurns;
  StablePace stableReadingPace; uint32_t lastBookTimeLeftSeconds = 0; uint32_t pendingStableReadSeconds = 0;
  bool pendingReadFolderMove = false;
  std::atomic<bool> idleTtfReady{false};
  std::optional<int> idleTtfJob;
  int panelPage = -1;
  // The statistics state, as EpubReaderActivity.h declares it.
  ReaderStatsSession statsSession;
  BookReadingStats stats;
  GlobalReadingStats globalStats;
  bool bookStatsEnabled = true;
  bool statsTrackingActive = true;
  bool paceDirty = false;
  bool pendingStatsCommit = false;

  void pauseReadingPaceTimer(const char* reason);
  void commitReadingStatsSession();
  void finalizeReadingStatsOnExit();
  void offerSessionSummary();
  void syncStatsTrackingState();
  void resumeReadingPaceTimer(const char*);
  void armReadingPaceWarmup(const char*);
  bool forwardPageReadElapsed(uint32_t& seconds, const char*) const;
  bool currentPageReadingSecondsForStats(uint32_t& seconds, const char* source) const;
  void captureCurrentPageStatEvent();
  void capturePageStatEvent(uint32_t dwellSeconds, uint32_t shownSeconds);
  void flushBookOrbitReadingEvents();
  void recordCurrentPageReadingTime(const char* source, bool deferStorage = false);
  void checkpointReadingStatsWhenIdle();
  void flushDeferredReadingStats(bool allowCheckpoint = true);
  void recordForwardPagePaceSample(uint32_t seconds, const char* source);
  bool getTimeLeftPaceSeconds(float& avgSeconds, const char*& source, uint16_t& sampleCount) const;
  void startDailyReadingInterval();
  bool checkpointReadingStatsBeforeRestart();
  void resetReadingPaceData();
  void resetCurrentBookStatsAfterDelete();
  void applyBookStatsEditsFromDisk();
  void openStats();
  void renderPage();

  // Reader parts outside the statistics.
  float getCurrentBookProgressPercent() const { return 25.0f + section->currentPage; }
  void refreshCachedTimeLeftEstimate() { stats.estimatedTimeLeftSeconds = 600u + stats.totalPagesTurned; }
  void initializeCompletionPromptTrigger() {}
};
'''

SCENARIO = r'''
struct ReaderStatsSessionProbe {
  static const ReaderStatsSession& of(const EpubReaderActivity& r) { return r.statsSession; }
  static uint32_t deferred(const EpubReaderActivity& r) { return of(r).deferredReadingStats.seconds; }
  static uint32_t checkpointed(const EpubReaderActivity& r) { return of(r).checkpointedSeconds; }
  static size_t events(const EpubReaderActivity& r) { return of(r).pendingBookOrbitEvents.size(); }
  static unsigned eventPage(const EpubReaderActivity& r, size_t i) { return of(r).pendingBookOrbitEvents[i].page; }
  static uint32_t sessionPaceSeconds(const EpubReaderActivity& r) { return of(r).sessionPaceSampleSeconds; }
  static unsigned sessionPaceCount(const EpubReaderActivity& r) { return of(r).sessionPaceSampleCount; }
  static uint32_t startPaceMillis(const EpubReaderActivity& r) { return of(r).sessionStartPaceMillis; }
  static unsigned startPaceCount(const EpubReaderActivity& r) { return of(r).sessionStartPaceSampleCount; }
};
using Probe = ReaderStatsSessionProbe;

void state(const char* step, EpubReaderActivity& r) {
  std::printf("[%s] tracking=%d session=%" PRIu32 " summary=%" PRIu32 " pages=%" PRIu32 " reading=%" PRIu32
              " avgMs=%" PRIu32 " samples=%u estimate=%" PRIu32 " paceDirty=%d pendingCommit=%d events=%zu"
              " deferred=%" PRIu32 " checkpointed=%" PRIu32 " globalPages=%" PRIu32
              " globalReading=%" PRIu32 " sessionPace=%" PRIu32 "/%u startPace=%" PRIu32 "/%u warmup=%d\n",
              step, r.statsTrackingActive, r.statsSession.sessionSeconds(), r.statsSession.summarySeconds(),
              r.stats.totalPagesTurned, r.stats.totalReadingSeconds, r.stats.averageForwardPageMillis(),
              r.stats.paceSampleCount, r.stats.estimatedTimeLeftSeconds, r.paceDirty, r.pendingStatsCommit,
              Probe::events(r), Probe::deferred(r), Probe::checkpointed(r),
              r.globalStats.totalPagesTurned, r.globalStats.totalReadingSeconds, Probe::sessionPaceSeconds(r),
              Probe::sessionPaceCount(r), Probe::startPaceMillis(r), Probe::startPaceCount(r),
              r.statsSession.paceWarmupPending());
}

// The statistics lines of pageTurn(), in production order (checked above).
void turnForward(EpubReaderActivity& r, const char* source) {
  uint32_t forwardReadSeconds = 0;
  const bool shouldRecordForwardRead = r.forwardPageReadElapsed(forwardReadSeconds, source);
  r.recordCurrentPageReadingTime(source, /*deferStorage=*/true);
  const bool exitingChapter = r.section->currentPage >= r.section->pageCount - 1;
  if (!exitingChapter) r.section->currentPage++;
  if (shouldRecordForwardRead) {
    if (!exitingChapter) r.recordForwardPagePaceSample(forwardReadSeconds, source);
    if (r.statsTrackingActive) {
      r.stats.totalPagesTurned++;
      r.globalStats.totalPagesTurned++;
    }
  }
  r.renderPage();
}
void turnBack(EpubReaderActivity& r, const char* source) {
  r.recordCurrentPageReadingTime(source, /*deferStorage=*/true);
  if (r.section->currentPage > 0) r.section->currentPage--;
  r.armReadingPaceWarmup("back_page");
  r.renderPage();
}

void dumpCard() {
  for (const auto& [path, data] : Storage.files) {
    if (data->directory) { std::printf("dir  %s\n", path.c_str()); continue; }
    std::printf("file %s %zu bytes\n", path.c_str(), data->bytes.size());
    for (size_t i = 0; i < data->bytes.size(); i += 32) {
      std::printf("  ");
      for (size_t j = i; j < std::min(data->bytes.size(), i + 32); ++j) std::printf("%02x", data->bytes[j]);
      std::printf("\n");
    }
  }
}

int main() {
  Storage.reset();
  halClock.year = 2026; halClock.month = 12; halClock.day = 20; halClock.hour = 21; halClock.minute = 50;
  halClock.second = 0;
  SETTINGS.clockUtcOffsetQ = 52;
  {
    EpubReaderActivity r;
    r.book.setupCacheDir();
    r.openStats();
    r.renderPage();
    state("open", r);
    const uint32_t reads[] = {30, 45, 3, 2, 1, 0, 61, 400, 52, 38};
    for (uint32_t seconds : reads) {
      advance(seconds);
      turnForward(r, "touch");
      state("forward", r);
      advance(1);
      r.checkpointReadingStatsWhenIdle();
    }
    advance(20);
    turnBack(r, "side");
    state("back", r);
    advance(25);
    r.pauseReadingPaceTimer("reader_menu");
    advance(90);
    r.resumeReadingPaceTimer("reader_menu_return");
    state("menu", r);
    advance(2);
    r.checkpointReadingStatsWhenIdle();
    advance(40);
    turnForward(r, "touch");
    advance(2);
    r.checkpointReadingStatsWhenIdle();
    state("checkpoint", r);
    float avg = 0; const char* source = nullptr; uint16_t count = 0;
    const bool pace = r.getTimeLeftPaceSeconds(avg, source, count);
    std::printf("pace %d %.3f %s %u\n", pace, avg, source, count);
    SETTINGS.trackReadingStats = 0;
    r.syncStatsTrackingState();
    state("tracking off", r);
    advance(35);
    turnForward(r, "touch");
    state("forward untracked", r);
    SETTINGS.trackReadingStats = 1;
    r.syncStatsTrackingState();
    state("tracking on", r);
    advance(33);
    turnForward(r, "touch");
    advance(10);
    std::printf("restart checkpoint %d\n", r.checkpointReadingStatsBeforeRestart());
    state("restart", r);
    r.resumeReadingPaceTimer("restart_save_failed");
    advance(50);
    turnForward(r, "touch");
    advance(15);
    // onExit(), in production order.
    r.finalizeReadingStatsOnExit();
    r.offerSessionSummary();
    r.flushBookOrbitReadingEvents();
    state("exit", r);
  }
  advance(3600);
  {
    EpubReaderActivity r;
    r.openStats();
    r.renderPage();
    state("reopen", r);
    advance(28); turnForward(r, "touch");
    advance(31); turnForward(r, "touch");
    r.resetReadingPaceData();
    state("pace reset", r);
    advance(29); turnForward(r, "touch");
    r.applyBookStatsEditsFromDisk();
    r.resetCurrentBookStatsAfterDelete();
    state("stats deleted", r);
    advance(44); turnForward(r, "touch");
    advance(5);
    r.finalizeReadingStatsOnExit();
    r.offerSessionSummary();
    r.flushBookOrbitReadingEvents();
    state("exit 2", r);
  }
  dumpCard();
  {
    // A chapter of about 100 pages with its first 10 laid out: page 5 is its 5 %, not its half.
    EpubReaderActivity r;
    r.section->currentPage = 4;
    r.capturePageStatEvent(30, 30);
    r.section->estimated = 100;
    r.capturePageStatEvent(30, 30);
    std::printf("long chapter %u then %u\n", Probe::eventPage(r, 0),
                Probe::eventPage(r, 1));
  }
}
'''


def build_and_run(work):
    cpp = work / "stats_session.cpp"
    cpp.write_text(FIXTURE + production() + SCENARIO)
    binary = work / "stats_session"
    stubs = ROOT / "test/reader_stats_session/stubs"
    includes = [stubs, ROOT / "test/stats_storage/stubs",
                ROOT / "test/book_reading_stats_atomic/stubs", ROOT / "test/daily_reading_stats/stubs",
                ROOT / "test/sync_files/stubs", ROOT / "lib/uzlib/src", ROOT / "lib/Memory", ROOT / "src",
                ROOT / "src/activities/reader", ROOT / "src/reading", ROOT / "lib/StoragePaths", ROOT / "lib/BookOrbitSync", ROOT,
                ROOT / "lib", ROOT / "lib/MemoryBudget"]
    sources = ["src/reading/GlobalReadingStats.cpp", "src/reading/StatsBackup.cpp",
               "src/util/StatsStorage.cpp", "src/reading/StatsCounterId.cpp",
               "src/reading/BookReadingStats.cpp", "src/reading/DailyReadingStats.cpp",
               "src/reading/ReadingStatsUtils.cpp",
               "src/reading/ReadingSessionStats.cpp", "src/sync/SyncFiles.cpp",
               "src/reading/BookStatsTracking.cpp",
               "src/activities/reader/ReaderStatsSession.cpp"]
    objects = []
    checksums = work / "uzlib_checksums.o"
    subprocess.run(["cc", "-c", str(ROOT / "lib/uzlib/src/uzlib_checksums.c"), "-o", str(checksums)], check=True)
    command = ["c++", "-std=c++20", "-Wall", "-Wextra", "-Wno-unused-parameter", "-DSTATS_STORAGE_TEST",
               "-DDAILY_READING_STATS_TEST", *[f"-I{path}" for path in includes], str(cpp),
               *[str(ROOT / s) for s in sources], str(stubs / "harness_support.cpp"), str(checksums),
               "-o", str(binary)]
    subprocess.run(command, check=True)
    return subprocess.run([str(binary)], check=True, capture_output=True, text=True).stdout


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--update", action="store_true")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="reader-stats-session-") as directory:
        output = build_and_run(Path(directory))
    if args.update:
        EXPECTED.write_text(output)
        print(f"wrote {EXPECTED.name}")
        return
    expected = EXPECTED.read_text()
    if output != expected:
        import difflib
        sys.stdout.writelines(difflib.unified_diff(expected.splitlines(True), output.splitlines(True),
                                                   "expected", "actual"))
        sys.exit("Reader statistics output changed")
    print("Reader statistics session: state, BookOrbit events and card bytes unchanged")


if __name__ == "__main__":
    main()
