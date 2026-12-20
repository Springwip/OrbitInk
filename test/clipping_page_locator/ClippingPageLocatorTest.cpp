// Host tests for clippings/ClippingPageLocator.h: locating a saved clipping on laid-out pages.
//
// Small page, section and clipping-store fakes stand in for the EPUB page model and the SD
// store; the locator is a set of templates over those types, so these tests compile the same
// code the reader runs. They replace scripts/test_clipping_page_matcher.py, which compiled the
// same cases from text extracted out of the reader.

#include <gtest/gtest.h>

#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "clippings/ClippingPageLocator.h"

using namespace ClippingPageLocator;

namespace {

struct TextBlock {
  struct SourceRange {
    uint32_t start = UINT32_MAX;
    uint32_t end = UINT32_MAX;
    bool known() const { return start <= end && end != UINT32_MAX; }
    bool valid() const { return known() && start < end; }
  };
  std::vector<std::string> words;
  std::vector<SourceRange> sources = {};
  uint16_t wordCount() const { return static_cast<uint16_t>(words.size()); }
  const char* wordText(size_t i) const { return words[i].c_str(); }
  uint16_t wordTextLen(size_t i) const { return static_cast<uint16_t>(words[i].size()); }
  bool wordEndsWithInsertedHyphen(size_t i) const { return words[i].back() == '-'; }
  SourceRange wordSourceRange(size_t i) const { return i < sources.size() ? sources[i] : SourceRange{}; }
};

struct PageTextLine {
  const TextBlock* block;
  uint16_t tableSelection = UINT16_MAX;
};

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
  Section(std::initializer_list<Page> values) : pages(values), pageCount(static_cast<int>(pages.size())) {}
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

// Records what the locator asks of the clipping store.
struct FakeClippingStore {
  struct CacheCall {
    size_t index;
    uint32_t start;
    uint32_t end;
  };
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

// ---- Text matching across page boundaries.

TEST(ClippingPageLocator, IgnoresAFinalWordThatOnlyStartsAnUnrelatedClipping) {
  // #720: the final word matches the beginning of a clipping elsewhere.
  Section unrelated{{{{"out,", "grasping", "it", "in", "his", "teeth,", "and"}}}, {{{"something", "unrelated"}}}};
  ClippingPageMatch match;
  EXPECT_FALSE(findClippingTextOnPage(unrelated, unrelated.pages[0], "and then he left", match));
  EXPECT_EQ(unrelated.currentPage, 0);
}

TEST(ClippingPageLocator, HighlightsBothHalvesOfAClippingSplitTwoAndTwo) {
  Section split{{{{"prefix", "one", "two"}}}, {{{"three", "four", "suffix"}}}};
  ClippingPageMatch match;
  ASSERT_TRUE(findClippingTextOnPage(split, split.pages[0], "one two three four", match));
  EXPECT_EQ(match.startWord, 1);
  EXPECT_EQ(match.endWord, 2);
  EXPECT_TRUE(match.startsAtClipStart);
  EXPECT_FALSE(match.reachesClipEnd);
  split.currentPage = 1;
  ASSERT_TRUE(findClippingTextOnPage(split, split.pages[1], "one two three four", match));
  EXPECT_EQ(match.startWord, 0);
  EXPECT_EQ(match.endWord, 1);
  EXPECT_FALSE(match.startsAtClipStart);
  EXPECT_TRUE(match.reachesClipEnd);
  EXPECT_EQ(split.currentPage, 1);
}

TEST(ClippingPageLocator, KeepsShortClippingsSplitOneAndOneAndSplitTokens) {
  Section shortSplit{{{{"one"}}}, {{{"two"}}}};
  ClippingPageMatch match;
  EXPECT_TRUE(findClippingTextOnPage(shortSplit, shortSplit.pages[0], "one two", match));
  shortSplit.currentPage = 1;
  EXPECT_TRUE(findClippingTextOnPage(shortSplit, shortSplit.pages[1], "one two", match));

  Section hyphen{{{{"one", "cor-"}}}, {{{"rectly", "done"}}}};
  ASSERT_TRUE(findClippingTextOnPage(hyphen, hyphen.pages[0], "one correctly done", match));
  EXPECT_EQ(match.startWord, 0);
  EXPECT_EQ(match.endWord, 1);
}

TEST(ClippingPageLocator, RejectsAnUnrelatedLeadingSuffix) {
  Section tail{{{{"something", "unrelated"}}}, {{{"four", "suffix"}}}};
  tail.currentPage = 1;
  ClippingPageMatch match;
  EXPECT_FALSE(findClippingTextOnPage(tail, tail.pages[1], "one two three four", match));
}

TEST(ClippingPageLocator, ReadsNoNeighbourForCompleteClipsOrPagesWithoutCandidates) {
  Section complete{{{{"prefix", "one", "suffix"}}}, {{{"other"}}}};
  ClippingPageMatch match;
  ASSERT_TRUE(findClippingTextOnPage(complete, complete.pages[0], "one", match));
  EXPECT_EQ(match.startWord, 1);
  EXPECT_EQ(match.endWord, 1);
  EXPECT_EQ(complete.reads, 0);
  EXPECT_FALSE(findClippingTextOnPage(complete, complete.pages[0], "no matching text", match));
  EXPECT_EQ(complete.reads, 0);
}

TEST(ClippingPageLocator, NeverShowsAnUnverifiedFragmentWhenTheNeighbourCannotBeRead) {
  Section split{{{{"prefix", "one", "two"}}}, {{{"three", "four", "suffix"}}}};
  split.failRead = true;
  ClippingPageMatch match;
  EXPECT_FALSE(findClippingTextOnPage(split, split.pages[0], "one two three four", match));
}

// ---- Stored layout range and source range.

TEST(ClippingPageLocator, UsesTheStoredWordRangeOnEachPageOfTheClipping) {
  Page page{{{"a", "b", "c", "d"}}};
  Clipping clip;
  clip.wordCount = 3;
  clip.pageCount = 2;
  clip.startPage = 0;
  clip.endPage = 1;
  clip.startWordIndex = 2;
  clip.endWordIndex = 1;
  clip.tableSelection = 5;
  ClippingPageMatch m;
  ASSERT_TRUE(findClippingStoredRangeOnPage(page, clip, 0, 2, m));
  EXPECT_EQ(m.startWord, 2);
  EXPECT_EQ(m.endWord, 3);
  EXPECT_EQ(m.tableSelection, 5);
  ASSERT_TRUE(findClippingStoredRangeOnPage(page, clip, 1, 2, m));
  EXPECT_EQ(m.startWord, 0);
  EXPECT_EQ(m.endWord, 1);
  EXPECT_FALSE(findClippingStoredRangeOnPage(page, clip, 2, 3, m));  // after the clipping
  clip.startWordIndex = 4;                                           // past the page's words
  EXPECT_FALSE(findClippingStoredRangeOnPage(page, clip, 0, 2, m));
  clip.wordCount = 0;  // no stored range
  EXPECT_FALSE(findClippingStoredRangeOnPage(page, clip, 1, 2, m));
}

TEST(ClippingPageLocator, FindsTheSourceRangeByAnyOverlappingWord) {
  Page page{{{"a", "b"}, {{0, 5}, {6, 11}}}};
  Clipping clip;
  clip.sourceStart = 10;
  clip.sourceEnd = 30;
  ClippingPageMatch m;
  ASSERT_TRUE(findClippingSourceRangeOnPage(page, clip, m));
  EXPECT_EQ(m.sourceStart, 10u);
  EXPECT_EQ(m.sourceEnd, 30u);
  clip.sourceStart = 11;
  EXPECT_FALSE(findClippingSourceRangeOnPage(page, clip, m));  // end is exclusive
  clip.sourceStart = UINT32_MAX;
  clip.sourceEnd = UINT32_MAX;
  EXPECT_FALSE(findClippingSourceRangeOnPage(page, clip, m));  // no source range saved
}

TEST(ClippingPageLocator, LooseMatchIgnoresHyphensAndSpaces) {
  Page page{{{"well-", "known", "fact"}}};
  ClippingPageMatch m;
  ASSERT_TRUE(findClippingTextOnPageLoose(page, "wellknown fact", m));
  EXPECT_EQ(m.startWord, 0);
  EXPECT_EQ(m.endWord, 2);
  EXPECT_FALSE(findClippingTextOnPageLoose(page, "unknown text", m));
}

// ---- cacheClippingSourceRangeOnPage(): the only writes to the clipping store.

class CacheSourceRange : public ::testing::Test {
 protected:
  // An em-space-prefixed word, a word split by layout, a word with a known empty range.
  const Page sourced{{{"\xE2\x80\x83one", "cor-", "rect", "skip"}, {{0, 5}, {6, 10}, {10, 14}, {5, 5}}}};
  ClippingPageMatch range = [] {
    ClippingPageMatch m;
    m.startWord = 0;
    m.endWord = 3;
    return m;
  }();
  FakeClippingStore store;
};

TEST_F(CacheSourceRange, StoresStartAndEndWhenTheEdgesAgree) {
  Clipping clip;
  cacheClippingSourceRangeOnPage(store, sourced, 7, clip, 0, range);
  EXPECT_EQ(store.edgeReads, 1);
  EXPECT_EQ(store.prefix, "one");  // em space dropped
  EXPECT_EQ(store.suffix, "rect");
  ASSERT_EQ(store.cached.size(), 1u);
  EXPECT_EQ(store.cached[0].index, 7u);
  EXPECT_EQ(store.cached[0].start, 0u);
  EXPECT_EQ(store.cached[0].end, 14u);
}

TEST_F(CacheSourceRange, DropsTheHyphenInsertedByLayout) {
  ClippingPageMatch firstTwo;
  firstTwo.startWord = 0;
  firstTwo.endWord = 1;
  Clipping clip;
  cacheClippingSourceRangeOnPage(store, sourced, 2, clip, 0, firstTwo);
  EXPECT_EQ(store.suffix, "cor");
  ASSERT_EQ(store.cached.size(), 1u);
  EXPECT_EQ(store.cached[0].start, 0u);
  EXPECT_EQ(store.cached[0].end, 10u);
}

TEST_F(CacheSourceRange, BlocksTheSourceRangeWhenTheEdgesDisagree) {
  store.edgesMatch = false;
  Clipping clip;
  cacheClippingSourceRangeOnPage(store, sourced, 3, clip, 0, range);
  ASSERT_EQ(store.cached.size(), 1u);
  EXPECT_EQ(store.cached[0].start, UINT32_MAX);
  EXPECT_EQ(store.cached[0].end, 0u);
}

TEST_F(CacheSourceRange, WritesNothingWhenTheStoredTextCannotBeRead) {
  store.edgesReadOk = false;
  Clipping clip;
  cacheClippingSourceRangeOnPage(store, sourced, 3, clip, 0, range);
  EXPECT_EQ(store.edgeReads, 1);
  EXPECT_TRUE(store.cached.empty());
}

TEST_F(CacheSourceRange, StoresOnlyTheEdgeEachPageOfATwoPageClippingHolds) {
  Clipping clip;
  clip.startPage = 0;
  clip.endPage = 1;
  clip.pageCount = 2;
  cacheClippingSourceRangeOnPage(store, sourced, 1, clip, 0, range);
  EXPECT_EQ(store.prefix, "one");
  EXPECT_TRUE(store.suffix.empty());
  ASSERT_EQ(store.cached.size(), 1u);
  EXPECT_EQ(store.cached[0].start, 0u);
  EXPECT_EQ(store.cached[0].end, UINT32_MAX);

  store = FakeClippingStore{};
  cacheClippingSourceRangeOnPage(store, sourced, 1, clip, 1, range);
  EXPECT_TRUE(store.prefix.empty());
  EXPECT_EQ(store.suffix, "rect");
  ASSERT_EQ(store.cached.size(), 1u);
  EXPECT_EQ(store.cached[0].start, UINT32_MAX);
  EXPECT_EQ(store.cached[0].end, 14u);

  // A middle page neither reads nor writes.
  clip.endPage = 2;
  clip.pageCount = 3;
  store = FakeClippingStore{};
  cacheClippingSourceRangeOnPage(store, sourced, 1, clip, 1, range);
  EXPECT_EQ(store.edgeReads, 0);
  EXPECT_TRUE(store.cached.empty());
}

TEST_F(CacheSourceRange, LeavesResolvedOrBlockedClippingsAlone) {
  Clipping clip;
  clip.sourceStart = 1;
  clip.sourceEnd = 2;
  cacheClippingSourceRangeOnPage(store, sourced, 1, clip, 0, range);
  clip.sourceStart = UINT32_MAX;
  clip.sourceEnd = 0;
  cacheClippingSourceRangeOnPage(store, sourced, 1, clip, 0, range);
  EXPECT_EQ(store.edgeReads, 0);
  EXPECT_TRUE(store.cached.empty());
}

TEST_F(CacheSourceRange, DoesNothingWhenAWordHasNoSourcePosition) {
  const Page partial{{{"one", "two"}, {{0, 3}}}};
  ClippingPageMatch both;
  both.startWord = 0;
  both.endWord = 1;
  Clipping clip;
  cacheClippingSourceRangeOnPage(store, partial, 1, clip, 0, both);
  EXPECT_EQ(store.edgeReads, 0);
  EXPECT_TRUE(store.cached.empty());
}

TEST_F(CacheSourceRange, DoesNothingForAnotherTableCell) {
  ClippingPageMatch cell = range;
  cell.tableSelection = 3;
  Clipping clip;
  cacheClippingSourceRangeOnPage(store, sourced, 1, clip, 0, cell);
  EXPECT_EQ(store.edgeReads, 0);
  EXPECT_TRUE(store.cached.empty());
}

// ---- Jump page after a relayout.

TEST(ClippingPageLocator, ScalesPagesAfterARelayout) {
  Clipping clip;
  clip.startPage = 5;
  clip.pageCount = 11;
  EXPECT_EQ(approximateRelayoutPage(clip, 21), 10);
  EXPECT_EQ(approximateRelayoutPage(clip, 0), 0);
  clip.pageCount = 1;
  EXPECT_EQ(approximateRelayoutPage(clip, 21), 0);
  EXPECT_EQ(pageFromStoredProgress(0.5f, 10), 5);
  EXPECT_EQ(pageFromStoredProgress(1.0f, 10), 9);
  EXPECT_EQ(clampSectionPage(40, 10), 9);
  EXPECT_EQ(tableColumnForSelection(UINT16_MAX), UINT8_MAX);
  EXPECT_EQ(tableColumnForSelection(11), 3);
}

TEST(ClippingPageLocator, JumpsToTheTextNearTheScaledPageOrTheFallback) {
  Section book{{{{"x"}}}, {{{"y"}}}, {{{"alpha", "beta", "gamma"}}}, {{{"z"}}}};
  Clipping clip;
  clip.startPage = 1;
  clip.pageCount = 2;
  EXPECT_EQ(resolveClippingJumpPage(book, clip, "alpha beta gamma", 0), 2);
  EXPECT_EQ(resolveClippingJumpPage(book, clip, "nowhere at all", 9), 3);  // clamped fallback
  book.reads = 0;
  EXPECT_EQ(resolveClippingJumpPage(book, clip, "", 1), 1);
  EXPECT_EQ(book.reads, 0);
}

TEST(ClippingPageLocator, PrefersTheSavedSourceRangeOverText) {
  Section book{{{{"a"}, {{0, 5}}}}, {{{"b"}, {{5, 9}}}}, {{{"c"}, {{9, 20}}}}};
  Clipping clip;
  clip.sourceStart = 10;
  clip.sourceEnd = 12;
  clip.startPage = 0;
  clip.pageCount = 3;
  EXPECT_EQ(resolveClippingJumpPage(book, clip, "a", 1), 2);
  clip.sourceStart = 100;
  clip.sourceEnd = 120;
  EXPECT_EQ(resolveClippingJumpPage(book, clip, "a", 1), 1);  // unmatched: fallback
}

TEST(ClippingPageLocator, UsesTheParagraphIndexAsSecondGuess) {
  Section book{{{{"p"}}},  {{{"q"}}},  {{{"r"}}},  {{{"s"}}},  {{{"t"}}},  {{{"u"}}},  {{{"v"}}},
               {{{"w"}}},  {{{"x"}}},  {{{"y"}}},  {{{"z"}}},  {{{"aa"}}}, {{{"bb"}}}, {{{"cc"}}},
               {{{"dd"}}}, {{{"ee"}}}, {{{"ff"}}}, {{{"gg"}}}, {{{"hh"}}}, {{{"ii"}}}, {{{"target", "words", "here"}}}};
  book.paragraphPages[4] = 20;
  Clipping clip;
  clip.paragraphIndex = 4;
  EXPECT_EQ(resolveClippingJumpPage(book, clip, "target words here", 0), 20);
  EXPECT_EQ(resolveParagraphJumpPage(book, 4, 3), 20);
  EXPECT_EQ(resolveParagraphJumpPage(book, 9, 3), 3);  // unknown paragraph: clamped fallback
}

}  // namespace
