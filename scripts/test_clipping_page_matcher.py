#!/usr/bin/env python3
"""Run the EPUB clipping matcher with small host page/storage fixtures.

Compile the actual reader helpers, extracted between named function boundaries,
so the regression exercises traversal and neighbor verification without requiring
an entire firmware activity, renderer, or SD card.

It also pins the behaviour the reader relies on before these helpers move out of
the activity: stored and source ranges, the loose matcher, jump-page resolution,
and the writes cacheClippingSourceRangeOnPage() makes to the clipping store
(a recording fake stands in for CLIPPINGS).
"""

from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]

FIXTURES = r'''
#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdio>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>
#include "clippings/ClippingTextMatcher.h"
#include "clippings/ClippingMatchTracker.h"
#include "clippings/ClippingHighlightGeometry.h"
#include "Memory.h"
#define LOG_ERR(...) ((void)0)
#define LOG_DBG(...) ((void)0)
struct { unsigned getMaxAllocHeap() const { return 1U << 20; } } ESP;
struct TableFragmentRow { static constexpr uint8_t MAX_SERIALIZED_CELLS = 8; };
struct TextBlock {
  struct SourceRange {
    uint32_t start = UINT32_MAX;
    uint32_t end = UINT32_MAX;
    bool known() const { return start <= end && end != UINT32_MAX; }
    bool valid() const { return known() && start < end; }
  };
  std::vector<std::string> words;
  std::vector<SourceRange> sources = {};
  uint16_t wordCount() const { return words.size(); }
  const char* wordText(size_t i) const { return words[i].c_str(); }
  uint16_t wordTextLen(size_t i) const { return words[i].size(); }
  bool wordEndsWithInsertedHyphen(size_t i) const { return words[i].back() == '-'; }
  SourceRange wordSourceRange(size_t i) const { return i < sources.size() ? sources[i] : SourceRange{}; }
};
struct PageTextLine { const TextBlock* block; uint16_t tableSelection = UINT16_MAX; };
struct Page {
  TextBlock block;
  uint16_t tableSelection = UINT16_MAX;
  bool forEachTextLine(bool (*fn)(const PageTextLine&, void*), void* context) const {
    return fn(PageTextLine{&block, tableSelection}, context);
  }
};
struct Section {
  std::vector<Page> pages;
  int currentPage = 0;
  int pageCount = 0;
  int reads = 0;
  bool failRead = false;
  std::map<uint16_t, uint16_t> paragraphPages = {};
  Section(std::initializer_list<Page> values) : pages(values), pageCount(pages.size()) {}
  std::unique_ptr<Page> loadPage(int index) {
    ++reads;
    return failRead ? nullptr : std::make_unique<Page>(pages.at(index));
  }
  std::optional<uint16_t> getPageForParagraphIndex(uint16_t index) const {
    const auto it = paragraphPages.find(index);
    if (it == paragraphPages.end()) return std::nullopt;
    return it->second;
  }
};
struct Clipping {
  uint16_t startPage = 0;
  uint16_t endPage = 0;
  uint16_t pageCount = 1;
  uint16_t startWordIndex = 0;
  uint16_t endWordIndex = 0;
  uint16_t wordCount = 0;
  uint16_t paragraphIndex = UINT16_MAX;
  uint32_t sourceStart = UINT32_MAX;
  uint32_t sourceEnd = UINT32_MAX;
  uint16_t tableSelection = UINT16_MAX;
};
// Same definitions as src/ClippingStore.h.
inline bool clippingSourceRangeBlocked(const Clipping& clipping) {
  return clipping.sourceStart == UINT32_MAX && clipping.sourceEnd == 0;
}
inline bool clippingHasSourceRange(const Clipping& clipping) {
  return clipping.sourceStart < clipping.sourceEnd && clipping.sourceEnd != UINT32_MAX;
}
// Records what the reader asks of the clipping store.
struct FakeClippingStore {
  struct CacheCall { size_t index; uint32_t start; uint32_t end; };
  bool edgesReadOk = true;
  bool edgesMatch = true;
  int edgeReads = 0;
  std::string prefix, suffix;
  std::vector<CacheCall> cached;
  bool clippingTextMatchesEdges(const Clipping&, std::string_view p, std::string_view s, bool& matches) {
    ++edgeReads;
    prefix.assign(p.data(), p.size());
    suffix.assign(s.data(), s.size());
    if (!edgesReadOk) return false;
    matches = edgesMatch;
    return true;
  }
  bool cacheSourceRange(size_t index, uint32_t start, uint32_t end) {
    cached.push_back({index, start, end});
    return true;
  }
};
FakeClippingStore CLIPPINGS;
'''

CASES = r'''
int main() {
  ClippingPageMatch match;
  // #720: the final word matches the beginning of a clipping elsewhere.
  Section unrelated{{{{"out,", "grasping", "it", "in", "his", "teeth,", "and"}}},
                    {{{"something", "unrelated"}}}};
  assert(!findClippingTextOnPage(unrelated, unrelated.pages[0], "and then he left", match));
  assert(unrelated.currentPage == 0);

  // A real clipping reflowed into 2+2 words must highlight both halves.
  Section split{{{{"prefix", "one", "two"}}}, {{{"three", "four", "suffix"}}}};
  assert(findClippingTextOnPage(split, split.pages[0], "one two three four", match));
  assert(match.startWord == 1 && match.endWord == 2);
  assert(match.startsAtClipStart && !match.reachesClipEnd);
  split.currentPage = 1;
  assert(findClippingTextOnPage(split, split.pages[1], "one two three four", match));
  assert(match.startWord == 0 && match.endWord == 1);
  assert(!match.startsAtClipStart && match.reachesClipEnd);
  assert(split.currentPage == 1);

  // Also preserve two-word clippings split 1+1, including a split token.
  Section shortSplit{{{{"one"}}}, {{{"two"}}}};
  assert(findClippingTextOnPage(shortSplit, shortSplit.pages[0], "one two", match));
  shortSplit.currentPage = 1;
  assert(findClippingTextOnPage(shortSplit, shortSplit.pages[1], "one two", match));
  Section hyphen{{{{"one", "cor-"}}}, {{{"rectly", "done"}}}};
  assert(findClippingTextOnPage(hyphen, hyphen.pages[0], "one correctly done", match));
  assert(match.startWord == 0 && match.endWord == 1);

  // An unrelated leading clipping suffix must not match either.
  Section tail{{{{"something", "unrelated"}}}, {{{"four", "suffix"}}}};
  tail.currentPage = 1;
  assert(!findClippingTextOnPage(tail, tail.pages[1], "one two three four", match));

  // Complete short clips and pages with no candidates need no neighbor reads.
  Section complete{{{{"prefix", "one", "suffix"}}}, {{{"other"}}}};
  assert(findClippingTextOnPage(complete, complete.pages[0], "one", match));
  assert(match.startWord == 1 && match.endWord == 1 && complete.reads == 0);
  assert(!findClippingTextOnPage(complete, complete.pages[0], "no matching text", match));
  assert(complete.reads == 0);

  // Missing adjacent cache data must not make an unverified fragment visible.
  split.currentPage = 0;
  split.failRead = true;
  assert(!findClippingTextOnPage(split, split.pages[0], "one two three four", match));

  // ---- Stored layout range (words saved with the clipping, same layout).
  {
    Page page{{{"a", "b", "c", "d"}}};
    Clipping clip;
    clip.wordCount = 3; clip.pageCount = 2; clip.startPage = 0; clip.endPage = 1;
    clip.startWordIndex = 2; clip.endWordIndex = 1; clip.tableSelection = 5;
    ClippingPageMatch m;
    assert(findClippingStoredRangeOnPage(page, clip, 0, 2, m));
    assert(m.startWord == 2 && m.endWord == 3 && m.tableSelection == 5);
    assert(findClippingStoredRangeOnPage(page, clip, 1, 2, m));
    assert(m.startWord == 0 && m.endWord == 1);
    assert(!findClippingStoredRangeOnPage(page, clip, 2, 3, m));  // after the clipping
    clip.startWordIndex = 4;                                       // past the page's words
    assert(!findClippingStoredRangeOnPage(page, clip, 0, 2, m));
    clip.wordCount = 0;                                            // no stored range
    assert(!findClippingStoredRangeOnPage(page, clip, 1, 2, m));
  }

  // ---- Source range: any word overlapping the saved byte range locates the clipping.
  {
    Page page{{{"a", "b"}, {{0, 5}, {6, 11}}}};
    Clipping clip;
    clip.sourceStart = 10; clip.sourceEnd = 30;
    ClippingPageMatch m;
    assert(findClippingSourceRangeOnPage(page, clip, m));
    assert(m.sourceStart == 10 && m.sourceEnd == 30);
    clip.sourceStart = 11;
    assert(!findClippingSourceRangeOnPage(page, clip, m));  // end is exclusive
    clip.sourceStart = UINT32_MAX; clip.sourceEnd = UINT32_MAX;
    assert(!findClippingSourceRangeOnPage(page, clip, m));  // no source range saved
  }

  // ---- Loose matcher: hyphens and spaces ignored.
  {
    Page page{{{"well-", "known", "fact"}}};
    ClippingPageMatch m;
    assert(findClippingTextOnPageLoose(page, "wellknown fact", m));
    assert(m.startWord == 0 && m.endWord == 2);
    assert(!findClippingTextOnPageLoose(page, "unknown text", m));
  }

  // ---- cacheClippingSourceRangeOnPage(): the writes to the clipping store.
  auto resetStore = [] { CLIPPINGS = FakeClippingStore{}; };
  const Page sourced{{{"\xE2\x80\x83one", "cor-", "rect", "skip"}, {{0, 5}, {6, 10}, {10, 14}, {5, 5}}}};
  ClippingPageMatch range;
  range.startWord = 0; range.endWord = 3;
  {
    // Whole clipping on this page, edges agree: the start and end bytes are stored.
    resetStore();
    Clipping clip;
    cacheClippingSourceRangeOnPage(sourced, 7, clip, 0, range);
    assert(CLIPPINGS.edgeReads == 1);
    assert(CLIPPINGS.prefix == "one" && CLIPPINGS.suffix == "rect");  // em space and inserted hyphen dropped
    assert(CLIPPINGS.cached.size() == 1);
    assert(CLIPPINGS.cached[0].index == 7 && CLIPPINGS.cached[0].start == 0 && CLIPPINGS.cached[0].end == 14);
  }
  {
    // A clipping ending on a word split by layout: the inserted hyphen is not part of its text.
    resetStore();
    ClippingPageMatch firstTwo;
    firstTwo.startWord = 0; firstTwo.endWord = 1;
    Clipping clip;
    cacheClippingSourceRangeOnPage(sourced, 2, clip, 0, firstTwo);
    assert(CLIPPINGS.suffix == "cor");
    assert(CLIPPINGS.cached.size() == 1 && CLIPPINGS.cached[0].start == 0 && CLIPPINGS.cached[0].end == 10);
  }
  {
    // Edges disagree: the clipping is marked as having no usable source range.
    resetStore();
    CLIPPINGS.edgesMatch = false;
    Clipping clip;
    cacheClippingSourceRangeOnPage(sourced, 3, clip, 0, range);
    assert(CLIPPINGS.cached.size() == 1);
    assert(CLIPPINGS.cached[0].start == UINT32_MAX && CLIPPINGS.cached[0].end == 0);
  }
  {
    // Store text unreadable: nothing is written.
    resetStore();
    CLIPPINGS.edgesReadOk = false;
    Clipping clip;
    cacheClippingSourceRangeOnPage(sourced, 3, clip, 0, range);
    assert(CLIPPINGS.edgeReads == 1 && CLIPPINGS.cached.empty());
  }
  {
    // First page of a two-page clipping: only the start is known here.
    resetStore();
    Clipping clip;
    clip.startPage = 0; clip.endPage = 1; clip.pageCount = 2;
    cacheClippingSourceRangeOnPage(sourced, 1, clip, 0, range);
    assert(CLIPPINGS.prefix == "one" && CLIPPINGS.suffix.empty());
    assert(CLIPPINGS.cached.size() == 1 && CLIPPINGS.cached[0].start == 0 && CLIPPINGS.cached[0].end == UINT32_MAX);
    // Last page of it: only the end.
    resetStore();
    cacheClippingSourceRangeOnPage(sourced, 1, clip, 1, range);
    assert(CLIPPINGS.prefix.empty() && CLIPPINGS.suffix == "rect");
    assert(CLIPPINGS.cached.size() == 1 && CLIPPINGS.cached[0].start == UINT32_MAX && CLIPPINGS.cached[0].end == 14);
    // A middle page writes nothing and reads nothing.
    clip.endPage = 2; clip.pageCount = 3;
    resetStore();
    cacheClippingSourceRangeOnPage(sourced, 1, clip, 1, range);
    assert(CLIPPINGS.edgeReads == 0 && CLIPPINGS.cached.empty());
  }
  {
    // Already resolved, or already blocked: no read, no write.
    resetStore();
    Clipping clip;
    clip.sourceStart = 1; clip.sourceEnd = 2;
    cacheClippingSourceRangeOnPage(sourced, 1, clip, 0, range);
    clip.sourceStart = UINT32_MAX; clip.sourceEnd = 0;
    cacheClippingSourceRangeOnPage(sourced, 1, clip, 0, range);
    assert(CLIPPINGS.edgeReads == 0 && CLIPPINGS.cached.empty());
  }
  {
    // A word without source position (older cache) leaves the range unknown: nothing happens.
    resetStore();
    const Page partial{{{"one", "two"}, {{0, 3}}}};
    ClippingPageMatch both;
    both.startWord = 0; both.endWord = 1;
    Clipping clip;
    cacheClippingSourceRangeOnPage(partial, 1, clip, 0, both);
    assert(CLIPPINGS.edgeReads == 0 && CLIPPINGS.cached.empty());
  }
  {
    // A table cell selection that does not match the line: no word counts, nothing happens.
    resetStore();
    ClippingPageMatch cell = range;
    cell.tableSelection = 3;
    Clipping clip;
    cacheClippingSourceRangeOnPage(sourced, 1, clip, 0, cell);
    assert(CLIPPINGS.edgeReads == 0 && CLIPPINGS.cached.empty());
  }

  // ---- Jump page after a relayout.
  {
    Clipping clip;
    clip.startPage = 5; clip.pageCount = 11;
    assert(approximateRelayoutPage(clip, 21) == 10);
    assert(approximateRelayoutPage(clip, 0) == 0);
    clip.pageCount = 1;
    assert(approximateRelayoutPage(clip, 21) == 0);
    assert(pageFromStoredProgress(0.5f, 10) == 5);
    assert(pageFromStoredProgress(1.0f, 10) == 9);
    assert(clampSectionPage(40, 10) == 9);
    assert(tableColumnForSelection(UINT16_MAX) == UINT8_MAX);
    assert(tableColumnForSelection(11) == 3);
  }
  {
    // The text is found near the scaled page.
    Section book{{{{"x"}}}, {{{"y"}}}, {{{"alpha", "beta", "gamma"}}}, {{{"z"}}}};
    Clipping clip;
    clip.startPage = 1; clip.pageCount = 2;
    assert(resolveClippingJumpPage(book, clip, "alpha beta gamma", 0) == 2);
    // Not found anywhere: the fallback page, clamped.
    assert(resolveClippingJumpPage(book, clip, "nowhere at all", 9) == 3);
    // Empty text: the clamped fallback, no page read.
    book.reads = 0;
    assert(resolveClippingJumpPage(book, clip, "", 1) == 1 && book.reads == 0);
  }
  {
    // A saved source range wins over text: pages are checked by byte ranges near the scaled page.
    Section book{{{{"a"}, {{0, 5}}}}, {{{"b"}, {{5, 9}}}}, {{{"c"}, {{9, 20}}}}};
    Clipping clip;
    clip.sourceStart = 10; clip.sourceEnd = 12; clip.startPage = 0; clip.pageCount = 3;
    assert(resolveClippingJumpPage(book, clip, "a", 1) == 2);
    clip.sourceStart = 100; clip.sourceEnd = 120;
    assert(resolveClippingJumpPage(book, clip, "a", 1) == 1);  // unmatched: fallback
  }
  {
    // Paragraph index as the second guess.
    Section book{{{{"p"}}}, {{{"q"}}}, {{{"r"}}}, {{{"s"}}}, {{{"t"}}}, {{{"u"}}}, {{{"v"}}}, {{{"w"}}}, {{{"x"}}},
                 {{{"y"}}}, {{{"z"}}}, {{{"aa"}}}, {{{"bb"}}}, {{{"cc"}}}, {{{"dd"}}}, {{{"ee"}}}, {{{"ff"}}},
                 {{{"gg"}}}, {{{"hh"}}}, {{{"ii"}}}, {{{"target", "words", "here"}}}};
    book.paragraphPages[4] = 20;
    Clipping clip;
    clip.paragraphIndex = 4;
    assert(resolveClippingJumpPage(book, clip, "target words here", 0) == 20);
    assert(resolveParagraphJumpPage(book, 4, 3) == 20);
    assert(resolveParagraphJumpPage(book, 9, 3) == 3);  // unknown paragraph: clamped fallback
  }
}
'''


def main():
    source = (ROOT / "src/activities/reader/EpubReaderActivity.cpp").read_text()
    start = source.index("bool hasEmSpacePrefix(const char*")
    end = source.index("ToastRect computeToastRect(", start)
    with tempfile.TemporaryDirectory(prefix="crossink-clipping-matcher-") as directory:
        source_path = Path(directory) / "matcher.cpp"
        binary = Path(directory) / "matcher"
        source_path.write_text(FIXTURES + source[start:end] + CASES)
        subprocess.run(["c++", "-std=c++20", "-I" + str(ROOT / "src"), "-I" + str(ROOT / "lib/Memory"),
                        str(source_path), "-o", str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
    print("PASS: clipping page boundaries, reflow, short clips, failed neighbor reads, stored and source ranges,"
          " loose matching, jump pages, and clipping store writes")


if __name__ == "__main__":
    main()
