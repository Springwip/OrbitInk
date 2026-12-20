#!/usr/bin/env python3
"""T-PROG: replay page turns through the EPUB reader's production progress-save code.

The reader's progress methods (render()'s save check, queueProgressSave, saveProgress,
saveReadingProgress, saveDueProgressWhenIdle) are compiled with the real save debouncer and
footnote return state, a fake clock and a fake position file. A scripted session (turns,
re-renders, a relayout, PSRAM idle deferral, input during the quiet window, a footnote
preview, a failed write, the five-minute timer, the last chapter's estimated total, exit)
prints every position written and the save state after each step. The output must match
scripts/test_reader_progress_keeper.expected byte for byte: moving the save policy out of
the reader must not change one position it writes, nor when it writes it.

Run with --update to rewrite the expected output after an intended behaviour change.
"""
from pathlib import Path
import argparse
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
READER = ROOT / "src/activities/reader/EpubReaderActivity.cpp"
RETURN_STATE = ROOT / "src/activities/reader/EpubLinkReturnState.cpp"
EXPECTED = Path(__file__).with_suffix(".expected")

METHODS = (
    "bool EpubReaderActivity::saveProgress(",
    "bool EpubReaderActivity::saveReadingProgress(",
    "bool EpubReaderActivity::queueProgressSave(",
    "void EpubReaderActivity::saveDueProgressWhenIdle(",
)


def method(source, signature):
    start = source.index(signature)
    cursor = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[cursor] == "{") - (source[cursor] == "}")
        cursor += 1
    return source[start:cursor] + "\n"


def production():
    source = READER.read_text()
    text = "".join(method(source, signature) for signature in METHODS)
    # render(): the progress save after a page is shown.
    render = method(source, "void EpubReaderActivity::render(")
    first = "    const int totalPages = section->estimatedTotalPages();\n"
    last = "    noteRecentPage(currentSpineIndex, section->currentPage, totalPages);\n"
    start = render.index(first)
    text += "void EpubReaderActivity::renderSave() {\n" + render[start:render.index(last, start)] + "}\n"
    returns = RETURN_STATE.read_text()
    text += "namespace EpubLinkReturnState {\n"
    text += method(returns, "int resumeDepth(") + method(returns, "std::optional<ReadingProgress> readingProgress(")
    text += "}  // namespace EpubLinkReturnState\n"
    return text


FIXTURE = r'''
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>

unsigned long nowMs = 1000;
unsigned long millis() { return nowMs; }
#define LOG_ERR(tag, ...) (std::printf("  log %s: ", tag), std::printf(__VA_ARGS__), std::printf("\n"))

#include "EpubLinkReturnState.h"
#include "ProgressRecord.h"

namespace ProgressMapper { constexpr int MAX_TRAILING_EMPTY_ITEMS = 3; }
bool psram = false;
bool psramHeapAvailable() { return psram; }
bool failWrites = false;

struct Epub {
  int getSpineItemsCount() const { return 12; }
};
namespace EpubReaderUtils {
bool saveProgress(const Epub&, int spine, int page, int count, const std::optional<uint32_t>& offset) {
  std::printf("  write progress spine=%d page=%d count=%d offset=%s%s\n", spine, page, count,
              offset ? std::to_string(*offset).c_str() : "none", failWrites ? " FAILED" : "");
  return !failWrites;
}
}  // namespace EpubReaderUtils
namespace RecentBookProgress {
void saveCachedEpubPercent(const Epub&, int spine, int page, int count) {
  std::printf("  write home percent spine=%d page=%d count=%d\n", spine, page, count);
}
}  // namespace RecentBookProgress

struct Section {
  int pageCount = 30, currentPage = 0, estimated = 30;
  bool building = false;
  bool isBuilding() const { return building; }
  int estimatedTotalPages() const { return estimated; }
  void releaseBuildFile() { std::printf("  release build file\n"); }
};
struct Input { bool pending = false; bool hasPendingActivity() const { return pending; } };
struct TurnQueue { bool pending = false; bool hasPending() const { return pending; } };
bool renderLockHeld = false;
struct RenderLock {
  enum class Mode { Try };
  bool owns = false;
  explicit RenderLock(Mode) { owns = !renderLockHeld; if (owns) renderLockHeld = true; }
  ~RenderLock() { if (owns) renderLockHeld = false; }
  bool ownsLock() const { return owns; }
};

class EpubReaderActivity {
 public:
  Epub book; Epub* epub = &book;
  Section sectionStorage; Section* section = &sectionStorage;
  int currentSpineIndex = 2;
  bool activeFootnotePreview = false;
  std::string pendingFootnotePreviewAnchor;
  EpubLinkReturnState::Position savedPositions[EpubLinkReturnState::MAX_DEPTH] = {};
  std::atomic<int> footnoteDepth{0};
  Input mappedInput; TurnQueue pendingManualPageTurns;
  unsigned long lastRenderCompleteMs = 0UL;
  bool pendingSyncSaveError = false;
  std::atomic<bool> pendingSyncDue{false};
  bool exactTotal = true;
  // The progress state, as EpubReaderActivity.h declares it.
  int lastSavedSpineIndex = -1;
  int lastSavedPage = -1;
  int lastSavedPageCount = -1;
  ReaderProgressSaveDebouncer progressSaveDebouncer;
  std::atomic<bool> idleProgressSaveDue{false};
  uint8_t progressSaveDeferredRenders = 0;
@CONSTANTS@  bool progressSaveRequiredAfterRelayout = false;

  bool saveProgress(int spineIndex, int currentPage, int pageCount, bool allowDuringFootnotePreview = false);
  bool queueProgressSave(int spineIndex, int currentPage, int pageCount, bool forceSave = false);
  bool saveReadingProgress();
  void saveDueProgressWhenIdle();
  void renderSave();

  // Reader parts outside the progress save.
  bool sectionTotalIsExact() const { return exactTotal; }
  std::optional<uint32_t> visibleTextOffsetForPage(uint16_t page) const { return 1000u + page * 250u; }
  void flushDeferredEntryStorage() { std::printf("  entry storage flushed\n"); }
};
'''

SCENARIO = r'''
void state(const char* step, EpubReaderActivity& r) {
  std::printf("[%s] at=%d/%d lastSaved=%d/%d/%d pending=%d observed=%u/%u idleDue=%d deferred=%u relayout=%d"
              " syncDue=%d saveError=%d\n",
              step, r.currentSpineIndex, r.section ? r.section->currentPage : -1, r.lastSavedSpineIndex,
              r.lastSavedPage, r.lastSavedPageCount, r.progressSaveDebouncer.hasPending(),
              static_cast<unsigned>(r.progressSaveDebouncer.lastObservedPosition()),
              static_cast<unsigned>(r.progressSaveDebouncer.lastObservedMetadata()),
              r.idleProgressSaveDue.load(), static_cast<unsigned>(r.progressSaveDeferredRenders),
              r.progressSaveRequiredAfterRelayout, r.pendingSyncDue.exchange(false), r.pendingSyncSaveError);
  r.pendingSyncSaveError = false;
}
void show(EpubReaderActivity& r, const char* step) {
  nowMs += 1500;
  r.renderSave();
  r.lastRenderCompleteMs = nowMs;
  state(step, r);
}
void turn(EpubReaderActivity& r, const char* step) {
  if (r.section->currentPage + 1 < r.section->pageCount) {
    r.section->currentPage++;
  } else {
    r.currentSpineIndex++;
    r.section->currentPage = 0;
  }
  show(r, step);
}
void idle(EpubReaderActivity& r, unsigned long ms, const char* step) {
  nowMs += ms;
  r.saveDueProgressWhenIdle();
  state(step, r);
}

void session(bool withPsram) {
  std::printf("=== session psram=%d\n", withPsram);
  psram = withPsram;
  nowMs = 1000;
  EpubReaderActivity r;
  show(r, "open");
  show(r, "re-render same page");
  for (int i = 0; i < 11; ++i) turn(r, "turn");
  idle(r, 399, "idle inside the quiet window");
  r.mappedInput.pending = true;
  idle(r, 1000, "idle with input pending");
  r.mappedInput.pending = false;
  r.pendingManualPageTurns.pending = true;
  idle(r, 10, "idle with a queued turn");
  r.pendingManualPageTurns.pending = false;
  renderLockHeld = true;
  idle(r, 10, "idle while rendering");
  renderLockHeld = false;
  idle(r, 10, "idle");
  show(r, "re-render after save");
  r.section->estimated = 32;
  show(r, "estimated total grows");
  r.progressSaveRequiredAfterRelayout = true;
  r.section->estimated = 34;
  show(r, "relayout");
  for (int i = 0; i < 3; ++i) turn(r, "turn");
  nowMs += 5UL * 60UL * 1000UL;
  turn(r, "turn after five minutes");
  idle(r, 1000, "idle");
  // A footnote preview saves the reading origin, never the note.
  r.savedPositions[0] = {r.currentSpineIndex, r.section->currentPage};
  r.footnoteDepth = 1;
  r.activeFootnotePreview = true;
  r.currentSpineIndex = 9;
  r.section->currentPage = 4;
  show(r, "preview shown");
  std::printf("  saveReadingProgress=%d\n", r.saveReadingProgress());
  state("flush during preview", r);
  r.activeFootnotePreview = false;
  r.footnoteDepth = 0;
  r.currentSpineIndex = r.savedPositions[0].spineIndex;
  r.section->currentPage = r.savedPositions[0].pageNumber;
  show(r, "back from preview");
  failWrites = true;
  for (int i = 0; i < 10; ++i) turn(r, "turn, writes fail");
  idle(r, 1000, "idle, write fails");
  failWrites = false;
  for (int i = 0; i < 2; ++i) turn(r, "turn");
  // The last chapters: an estimated total is saved one page past the current page.
  r.currentSpineIndex = 10;
  r.section->currentPage = 20;
  r.section->pageCount = 60;
  r.section->estimated = 22;
  r.section->building = true;
  r.exactTotal = false;
  for (int i = 0; i < 10; ++i) turn(r, "last chapter turn");
  idle(r, 1000, "idle");
  r.section->building = false;
  r.exactTotal = true;
  turn(r, "turn");
  std::printf("  saveReadingProgress=%d\n", r.saveReadingProgress());
  state("exit", r);
  std::printf("  saveReadingProgress=%d\n", r.saveReadingProgress());
  state("exit again", r);
  // A section reset (chapter exit) between two saves.
  r.section = nullptr;
  std::printf("  saveProgress=%d\n", r.saveProgress(11, 0, 0));
  state("save without section", r);
  r.epub = nullptr;
  std::printf("  saveProgress=%d\n", r.saveProgress(11, 1, 5));
  state("save without book", r);
}

int main() {
  session(false);
  session(true);
}
'''


def fixture():
    # The save policy's limits, as EpubReaderActivity.h declares them.
    header = (ROOT / "src/activities/reader/EpubReaderActivity.h").read_text()
    constants = ""
    for name in ("MAX_DEFERRED_PROGRESS_SAVE_RENDERS", "IDLE_PROGRESS_SAVE_QUIET_MS"):
        start = header.rindex("\n", 0, header.index(name)) + 1
        constants += header[start:header.index("\n", start) + 1]
        assert "static constexpr" in constants
    return FIXTURE.replace("@CONSTANTS@", constants)


def build_and_run(work):
    cpp = work / "progress_keeper.cpp"
    cpp.write_text(fixture() + production() + SCENARIO)
    binary = work / "progress_keeper"
    includes = [ROOT / "test/reader_progress_keeper/stubs", ROOT / "src/activities/reader"]
    subprocess.run(["c++", "-std=c++20", "-Wall", "-Wextra", "-Wno-unused-parameter",
                    *[f"-I{path}" for path in includes], str(cpp), "-o", str(binary)], check=True)
    return subprocess.run([str(binary)], check=True, capture_output=True, text=True).stdout


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--update", action="store_true")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="reader-progress-keeper-") as directory:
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
        sys.exit("Reader progress output changed")
    print("Reader progress saves: positions written and save state unchanged")


if __name__ == "__main__":
    main()
