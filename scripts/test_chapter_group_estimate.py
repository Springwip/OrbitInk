#!/usr/bin/env python3
"""T-BAR (group estimate): replay the EPUB reader's chapter-group page estimate on real code.

When a chapter of the contents spans several spine items, the status bar, the reader menu and
the drawer show one page count for the whole chapter. The reader method that computes it
(EpubReaderActivity::resolveChapterGroupPageProgress) and the ChapterGroupEstimate it hands the
arithmetic to are compiled with a fake book (spine item sizes) and a fake section (page units,
page, build state); a table of
scenarios prints each result. The output must match scripts/test_chapter_group_estimate.expected
byte for byte: moving the estimate out of the reader must not change one page it shows.

Run with --update to rewrite the expected output after an intended behaviour change.
"""
from pathlib import Path
import argparse
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
READER = ROOT / "src/activities/reader/EpubReaderActivity.cpp"
ESTIMATE = ROOT / "src/activities/reader/ChapterGroupEstimate.cpp"
EXPECTED = Path(__file__).with_suffix(".expected")


def method(source, signature):
    start = source.index(signature)
    cursor = source.index("{", start) + 1
    depth = 1
    while depth:
        depth += (source[cursor] == "{") - (source[cursor] == "}")
        cursor += 1
    return source[start:cursor] + "\n"


def production():
    estimate = "".join(line + "\n" for line in ESTIMATE.read_text().splitlines() if not line.startswith("#include"))
    text = '#include "ChapterGroupEstimate.h"\n' + estimate
    text += "struct EpubReaderActivity {\n  ChapterGroupEstimate chapterGroupEstimate;\n" + READER_STATE + "};\n"
    text += method(READER.read_text(), "bool EpubReaderActivity::resolveChapterGroupPageProgress(")
    return text


READER_STATE = r'''
  std::shared_ptr<FakeEpub> epub = std::make_shared<FakeEpub>();
  std::unique_ptr<FakeSection> section = std::make_unique<FakeSection>();
  int currentSpineIndex = 0;
  bool resolveChapterGroupPageProgress(int& currentPage, int& pageCount, float& chapterProgress,
                                       bool& pageCountEstimated) const;
'''

FIXTURE = r'''
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

#include "PageCountEstimator.h"

struct FakeEpub {
  std::vector<size_t> cumulative;  // cumulative spine item sizes, as Epub reports them
  size_t getCumulativeSpineItemSize(const int spineIndex) const { return cumulative.at(spineIndex); }
};

struct FakeSection {
  uint64_t imageUnits = 0;
  uint64_t nonImageUnits = 0;
  int currentPage = 0;
  bool building = false;
  bool partial = false;
  uint64_t estimatedProtectedImageUnits() const { return imageUnits; }
  uint64_t estimatedNonImageProjectionUnits() const { return nonImageUnits; }
  bool isBuilding() const { return building; }
  bool isPartial() const { return partial; }
};
'''

SCENARIO = r'''
static void show(const char* name, EpubReaderActivity& reader) {
  int currentPage = 7;
  int pageCount = 9;
  float chapterProgress = 0.25f;
  bool estimated = false;
  const bool resolved = reader.resolveChapterGroupPageProgress(currentPage, pageCount, chapterProgress, estimated);
  std::printf("%-34s resolved=%d page=%d/%d progress=%.6f estimated=%d\n", name, resolved ? 1 : 0, currentPage,
              pageCount, static_cast<double>(chapterProgress), estimated ? 1 : 0);
}

static constexpr uint64_t U = PageCountEstimator::kUnitsPerPage;

int main() {
  EpubReaderActivity r;
  // Spine items 0..5: 1000, 4000, 6000, 2000, 8000, 3000 bytes.
  r.epub->cumulative = {1000, 5000, 11000, 13000, 21000, 24000};
  r.currentSpineIndex = 2;
  r.section->nonImageUnits = 20 * U;
  r.section->currentPage = 4;
  show("cache not valid", r);

  auto& g = r.chapterGroupEstimate;
  g.valid = true;
  g.currentSpineIndex = 3;
  show("cache for another spine item", r);
  g.currentSpineIndex = 2;
  g.firstSpineIndex = 1;
  g.lastSpineIndex = 4;
  show("no sibling known", r);

  g.knownSiblingNonImageUnits = 14 * U;
  g.knownSiblingBytes = 4000;
  g.precedingKnownNonImageUnits = 14 * U;
  show("preceding sibling known", r);

  g.unknownSiblingBytes = 10000;
  g.unknownSiblingCount = 2;
  show("following siblings unknown", r);

  g.precedingUnknownBytes = 1000;
  g.precedingUnknownCount = 1;
  show("tiny unknown sibling before", r);

  r.section->imageUnits = 3 * U;
  g.knownSiblingImageUnits = 5 * U;
  g.precedingKnownImageUnits = 2 * U;
  show("image pages", r);

  r.section->currentPage = 0;
  show("first page", r);
  r.section->currentPage = 500;
  show("past the estimate", r);
  r.section->currentPage = 4;

  g.unknownSiblingBytes = 0;
  g.unknownSiblingCount = 0;
  g.precedingUnknownBytes = 0;
  g.precedingUnknownCount = 0;
  show("all siblings known", r);
  g.siblingEstimateUsed = true;
  show("sibling estimate used", r);
  g.siblingEstimateUsed = false;
  r.section->building = true;
  show("current section building", r);
  r.section->building = false;
  r.section->partial = true;
  show("current section partial", r);
  r.section->partial = false;

  g.unknownSiblingCount = 3;
  g.unknownSiblingBytes = 0;
  show("unknown count without bytes", r);
  g.unknownSiblingCount = 1;
  show("one unknown sibling", r);
  g.unknownSiblingCount = 0;

  g.unknownSiblingBytes = 5000;
  g.unknownSiblingCount = 0;
  show("unknown bytes without a count", r);
  g.unknownSiblingBytes = 0;

  {
    EpubReaderActivity tiny;
    tiny.epub->cumulative = {1000, 5000, 11000};
    tiny.currentSpineIndex = 1;
    tiny.section->nonImageUnits = U / 2;
    tiny.section->currentPage = 0;
    tiny.chapterGroupEstimate.valid = true;
    tiny.chapterGroupEstimate.currentSpineIndex = 1;
    tiny.chapterGroupEstimate.knownSiblingNonImageUnits = U / 4;
    tiny.chapterGroupEstimate.knownSiblingBytes = 100;
    show("less than one page in all", tiny);
    tiny.section->nonImageUnits = 10 * U;
    show("first page, nothing before", tiny);
  }

  r.section->nonImageUnits = 0;
  r.section->imageUnits = 0;
  g.knownSiblingNonImageUnits = 0;
  g.knownSiblingImageUnits = 0;
  show("no units at all", r);

  r.section->nonImageUnits = 20 * U;
  g.knownSiblingNonImageUnits = 14 * U;
  r.epub->cumulative = {1000, 5000, 5000, 13000, 21000, 24000};
  g.knownSiblingBytes = 0;
  show("empty current item, no known bytes", r);
  r.epub->cumulative = {1000, 5000, 11000, 13000, 21000, 24000};
  g.knownSiblingBytes = 4000;

  r.currentSpineIndex = 0;
  g.currentSpineIndex = 0;
  show("first spine item", r);
  r.currentSpineIndex = 2;
  g.currentSpineIndex = 2;

  g.unknownSiblingBytes = 4000000000u;
  g.unknownSiblingCount = 60000;
  show("huge unknown group (clamped)", r);

  r.section = nullptr;
  show("no section", r);
}
'''


def build_and_run(work):
    cpp = work / "chapter_group_estimate.cpp"
    cpp.write_text(FIXTURE + production() + SCENARIO)
    binary = work / "chapter_group_estimate"
    includes = [ROOT / "lib/Epub/Epub", ROOT / "src/activities/reader", ROOT / "src/reading"]
    subprocess.run(["c++", "-std=c++20", "-Wall", "-Wextra", "-Wno-unused-parameter",
                    *[f"-I{path}" for path in includes], str(cpp), "-o", str(binary)], check=True)
    return subprocess.run([str(binary)], check=True, capture_output=True, text=True).stdout


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--update", action="store_true")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="chapter-group-estimate-") as directory:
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
        sys.exit("Chapter group estimate changed")
    print("Chapter group estimate: pages shown unchanged")


if __name__ == "__main__":
    main()
