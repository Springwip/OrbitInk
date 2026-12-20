#pragma once

// Locates a saved clipping (highlight) on laid-out EPUB pages: by the words stored with it,
// by its byte range in the chapter source, or by its text (strict token match, then a loose
// match that ignores spaces and hyphens), and resolves the page a jump to it should open.
//
// Moved unchanged from the EPUB reader (EpubReaderActivity.cpp). The functions are templates
// over the page and section types so host tests can drive them with small fakes; the reader
// instantiates them with Page and Section in its own translation unit only, as before.
//
// Everything here only reads pages, except cacheClippingSourceRangeOnPage(), which writes to
// the clipping store it is given (cacheSourceRange) once a clipping's source range is known.
// Callers hold the same locks as before the move (the reader calls these under RenderLock).

#include <Arduino.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <type_traits>

#include "ClippingStore.h"
#include "clippings/ClippingHighlightGeometry.h"
#include "clippings/ClippingMatchTracker.h"
#include "clippings/ClippingTextMatcher.h"

namespace ClippingPageLocator {

// Cells per table row in the page model (TableFragmentRow::MAX_SERIALIZED_CELLS); the reader
// checks the two stay equal.
constexpr uint8_t TABLE_CELLS_PER_ROW = 8;

inline bool hasEmSpacePrefix(const char* text) {
  return text && static_cast<unsigned char>(text[0]) == 0xE2 && static_cast<unsigned char>(text[1]) == 0x80 &&
         static_cast<unsigned char>(text[2]) == 0x83;
}

inline bool hasEmSpacePrefix(const std::string& text) { return text.size() >= 3 && hasEmSpacePrefix(text.c_str()); }

inline bool hasVisibleWordText(const char* text) {
  const char* cursor = text + (hasEmSpacePrefix(text) ? 3 : 0);
  while (*cursor) {
    if (*cursor != ' ' && *cursor != '\t' && *cursor != '\r' && *cursor != '\n') return true;
    cursor++;
  }
  return false;
}

inline bool hasVisibleWordText(const std::string& text) { return hasVisibleWordText(text.c_str()); }

struct ClippingPageMatch {
  uint32_t sourceStart = UINT32_MAX;
  uint32_t sourceEnd = UINT32_MAX;
  uint16_t startWord = 0;
  uint16_t endWord = 0;
  uint16_t tableSelection = UINT16_MAX;
  bool startsAtClipStart = false;
  bool reachesClipEnd = false;
};

inline bool isUtf8SpaceAt(const char* cursor, size_t& advance) {
  const auto c = static_cast<unsigned char>(cursor[0]);
  if (c == 0xC2 && cursor[1] != '\0' && static_cast<unsigned char>(cursor[1]) == 0xA0) {
    advance = 2;
    return true;
  }
  if (c == 0xE2 && cursor[1] != '\0' && cursor[2] != '\0' && static_cast<unsigned char>(cursor[1]) == 0x80) {
    const auto c2 = static_cast<unsigned char>(cursor[2]);
    if (c2 == 0x83 || c2 == 0xAF) {
      advance = 3;
      return true;
    }
  }
  return false;
}

inline bool nextClipToken(const char*& cursor, const char*& tokenStart, size_t& tokenLen) {
  while (*cursor != '\0') {
    size_t advance = 0;
    if (std::isspace(static_cast<unsigned char>(*cursor)) || isUtf8SpaceAt(cursor, advance)) {
      cursor += advance > 0 ? advance : 1;
      continue;
    }
    break;
  }
  if (*cursor == '\0') {
    tokenStart = nullptr;
    tokenLen = 0;
    return false;
  }

  tokenStart = cursor;
  while (*cursor != '\0') {
    size_t advance = 0;
    if (std::isspace(static_cast<unsigned char>(*cursor)) || isUtf8SpaceAt(cursor, advance)) {
      break;
    }
    cursor++;
  }
  tokenLen = static_cast<size_t>(cursor - tokenStart);
  return true;
}

inline uint16_t countClipTokens(const std::string& text) {
  uint16_t count = 0;
  const char* cursor = text.c_str();
  const char* token = nullptr;
  size_t len = 0;
  while (nextClipToken(cursor, token, len) && count < UINT16_MAX) {
    count++;
  }
  return count;
}

inline bool advanceClipCursorToToken(const std::string& text, const uint16_t targetIndex, const char*& cursor,
                                     const char*& tokenStart, size_t& tokenLen) {
  cursor = text.c_str();
  uint16_t index = 0;
  while (nextClipToken(cursor, tokenStart, tokenLen)) {
    if (index == targetIndex) {
      return true;
    }
    index++;
  }
  tokenStart = nullptr;
  tokenLen = 0;
  return false;
}

template <typename BlockT>
ClippingTextMatcher::TokenFragmentResult matchPageWordToToken(const BlockT& block, const uint16_t wordIndex,
                                                              const char* token, const size_t tokenLen,
                                                              const size_t tokenOffset = 0) {
  const char* word = block.wordText(wordIndex);
  const char* visibleWord = word + (hasEmSpacePrefix(word) ? 3 : 0);
  return ClippingTextMatcher::matchTokenFragmentWithLength(visibleWord, block.wordEndsWithInsertedHyphen(wordIndex),
                                                           token, tokenLen, tokenOffset);
}

template <typename Pages, typename Callback>
bool forEachPageTextLine(const Pages& page, Callback&& callback) {
  using CallbackType = std::remove_reference_t<Callback>;
  return page.forEachTextLine(
      [](const auto& line, void* context) { return (*static_cast<CallbackType*>(context))(line); }, &callback);
}

template <typename Pages, typename Callback>
bool forEachVisiblePageWord(const Pages& page, Callback&& callback) {
  uint16_t wordIndex = 0;
  return forEachPageTextLine(page, [&](const auto& line) {
    const auto& block = *line.block;
    const uint16_t count = block.wordCount();
    for (uint16_t i = 0; i < count; ++i) {
      const char* word = block.wordText(i);
      const char* visibleWord = word + (hasEmSpacePrefix(word) ? 3 : 0);
      bool hasVisibleText = false;
      for (const char* p = visibleWord; *p != '\0'; ++p) {
        if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
          hasVisibleText = true;
          break;
        }
      }
      if (!hasVisibleText) continue;

      if (!callback(wordIndex, line, block, i)) {
        return false;
      }
      wordIndex++;
    }
    return true;
  });
}

template <typename Pages>
bool matchClipRunFromPageWord(const Pages& page, const std::string& clippingText, const uint16_t startPageWord,
                              const uint16_t startClipToken, const uint16_t minPartialMatch,
                              const uint8_t expectedTableColumn, ClippingPageMatch& match,
                              const bool allowShortBoundary = false) {
  const char* cursor = nullptr;
  const char* token = nullptr;
  size_t tokenLen = 0;
  if (!advanceClipCursorToToken(clippingText, startClipToken, cursor, token, tokenLen)) {
    return false;
  }

  uint16_t matchedTokens = 0;
  uint16_t lastWord = startPageWord;
  size_t tokenOffset = 0;
  bool reachedClipEnd = false;
  bool stoppedByMismatch = false;
  uint16_t tableSelection = UINT16_MAX;
  const bool tableColumnOnly = expectedTableColumn != UINT8_MAX;

  forEachVisiblePageWord(page, [&](const uint16_t wordIndex, const auto& line, const auto& block, const size_t i) {
    if (wordIndex < startPageWord) {
      return true;
    }
    if (tableColumnOnly && wordIndex == startPageWord) {
      tableSelection = line.tableSelection;
      if (!ClippingHighlightGeometry::matchesTableColumn(
              expectedTableColumn, static_cast<uint8_t>(tableSelection % TABLE_CELLS_PER_ROW), TABLE_CELLS_PER_ROW)) {
        return false;
      }
    }
    if (tableColumnOnly && !ClippingHighlightGeometry::matchesTableSelection(tableSelection, line.tableSelection)) {
      return true;
    }

    const auto fragmentResult = matchPageWordToToken(block, static_cast<uint16_t>(i), token, tokenLen, tokenOffset);
    if (fragmentResult.match == ClippingTextMatcher::TokenFragmentMatch::MISMATCH) {
      stoppedByMismatch = true;
      return false;
    }

    lastWord = wordIndex;
    if (fragmentResult.match == ClippingTextMatcher::TokenFragmentMatch::CONTINUES_TOKEN) {
      tokenOffset += fragmentResult.tokenBytes;
      return true;
    }

    matchedTokens++;
    tokenOffset = 0;
    if (!nextClipToken(cursor, token, tokenLen)) {
      reachedClipEnd = true;
      return false;
    }
    return true;
  });

  if (matchedTokens == 0) {
    return false;
  }

  if (stoppedByMismatch) {
    return false;
  }

  if (!ClippingTextMatcher::isReliableRun(startClipToken, reachedClipEnd, matchedTokens, minPartialMatch) &&
      !(allowShortBoundary && (startClipToken == 0 || startPageWord == 0))) {
    return false;
  }

  match.startWord = startPageWord;
  match.endWord = lastWord;
  match.tableSelection = tableSelection;
  match.startsAtClipStart = startClipToken == 0;
  match.reachesClipEnd = reachedClipEnd;
  return true;
}

template <typename Pages>
bool findClippingTextInPages(const Pages& page, const std::string& clippingText, ClippingPageMatch& match,
                             bool* uniqueMatch = nullptr, const uint8_t expectedTableColumn = UINT8_MAX,
                             const bool allowShortBoundary = false, const uint16_t requiredBoundary = UINT16_MAX) {
  if (clippingText.empty()) return false;

  const uint16_t tokenCount = countClipTokens(clippingText);
  if (tokenCount == 0) return false;
  const uint16_t minPartialMatch = std::min<uint16_t>(tokenCount, 3);
  const bool tableColumnOnly = expectedTableColumn != UINT8_MAX;

  ClippingMatchTracker matches;

  forEachVisiblePageWord(page, [&](const uint16_t wordIndex, const auto& line, const auto& block, const size_t i) {
    if (tableColumnOnly && (!ClippingHighlightGeometry::isTableColumnCandidate(line.tableSelection) ||
                            line.tableSelection % TABLE_CELLS_PER_ROW != expectedTableColumn)) {
      return true;
    }
    const char* cursor = clippingText.c_str();
    const char* token = nullptr;
    size_t tokenLen = 0;
    uint16_t tokenIndex = 0;
    while (nextClipToken(cursor, token, tokenLen)) {
      if (tokenIndex >= tokenCount) {
        break;
      }
      ClippingPageMatch candidate;
      if (matchPageWordToToken(block, static_cast<uint16_t>(i), token, tokenLen).match !=
              ClippingTextMatcher::TokenFragmentMatch::MISMATCH &&
          matchClipRunFromPageWord(page, clippingText, wordIndex, tokenIndex, minPartialMatch, expectedTableColumn,
                                   candidate, allowShortBoundary) &&
          (requiredBoundary == UINT16_MAX ||
           (candidate.startWord < requiredBoundary && candidate.endWord >= requiredBoundary))) {
        if (matches.record(candidate.startWord, candidate.endWord)) {
          match = candidate;
        }
        if (!uniqueMatch || !matches.unique()) {
          return false;
        }
      }
      tokenIndex++;
    }
    return true;
  });

  if (uniqueMatch) {
    *uniqueMatch = matches.unique();
  }
  return matches.found();
}

// Byte length of a codepoint the loose matcher ignores -- whitespace in all its forms, plus
// hyphens (ASCII, soft U+00AD, U+2010, non-breaking U+2011) -- or 0 for a codepoint that counts.
inline size_t clipLooseSkipLen(const char* cursor) {
  const unsigned char c = static_cast<unsigned char>(*cursor);
  if (c == '-') return 1;
  if (std::isspace(c)) return 1;
  size_t advance = 0;
  if (isUtf8SpaceAt(cursor, advance)) return advance;
  const unsigned char c1 = static_cast<unsigned char>(cursor[1]);
  if (c == 0xC2 && c1 == 0xAD) return 2;
  if (c == 0xE2 && c1 == 0x80) {
    const unsigned char c2 = static_cast<unsigned char>(cursor[2]);
    if (c2 == 0x90 || c2 == 0x91) return 3;
  }
  return 0;
}

// Writes the loose matcher's normalized form of a NUL-terminated text (whitespace and
// hyphens dropped) to out, which must hold strlen(text) bytes; returns its length. The output
// never outgrows the input, so out may be text itself.
inline size_t writeLooseClippingNeedle(const char* text, char* out) {
  size_t length = 0;
  for (const char* cursor = text; *cursor != '\0';) {
    const size_t skip = clipLooseSkipLen(cursor);
    if (skip > 0) {
      cursor += skip;
      continue;
    }
    out[length++] = *cursor++;
  }
  return length;
}

template <typename PageT>
bool findLooseClippingNeedleOnPage(const PageT& page, std::string_view needle, ClippingPageMatch& match);

/**
 * Codepoint-level fallback for findClippingTextOnPage.
 *
 * The strict matcher requires every page word to equal a whitespace-delimited token of the
 * stored text. But the layout splits punctuation and hyphens into words of their own
 * ("toilettes", "."), and hyphenation splits words across lines ("Bi-", "zarre") -- so any text
 * containing punctuation or a hyphenated line break can never match, which in French is nearly
 * every sentence. Comparing raw bytes with whitespace and hyphens dropped from both sides makes
 * those equal again ("làdedans" == "là"+"-"+"dedans", "Bizarre" == "Bi-"+"zarre"), and byte
 * search stays exact on UTF-8 since both sides are normalized identically. The match maps back
 * to the words that contributed its first and last byte; a text that starts or ends mid-word
 * (web selections can) highlights the whole containing word.
 */
template <typename PageT>
bool findClippingTextOnPageLoose(const PageT& page, const std::string& clippingText, ClippingPageMatch& match) {
  std::string needle;
  needle.resize(clippingText.size());
  needle.resize(writeLooseClippingNeedle(clippingText.c_str(), &needle[0]));
  return findLooseClippingNeedleOnPage(page, needle, match);
}

// The search half of findClippingTextOnPageLoose, for an already normalized needle.
template <typename PageT>
bool findLooseClippingNeedleOnPage(const PageT& page, const std::string_view needle, ClippingPageMatch& match) {
  if (needle.empty()) return false;

  // Transient and bounded: one page of text (~1KB) plus one word index per kept byte, built
  // only when the strict matcher has already failed, freed before this returns. Counted first,
  // then taken as two exact-size, fallible allocations: containers growing by doubling asked
  // for fresh 2-4 KB blocks mid-way through a bare `new`, which on the heap a background
  // chapter build leaves (a few KB, fragmented) aborted the device. When the heap cannot give
  // even the exact sizes, not finding the highlight on this page is the right outcome.
  size_t haystackBytes = 0;
  forEachVisiblePageWord(page, [&](const uint16_t, const auto&, const auto& block, const size_t i) {
    const char* word = block.wordText(static_cast<uint16_t>(i));
    for (const char* cursor = word + (hasEmSpacePrefix(word) ? 3 : 0); *cursor != '\0';) {
      const size_t skip = clipLooseSkipLen(cursor);
      if (skip > 0) {
        cursor += skip;
        continue;
      }
      haystackBytes++;
      cursor++;
    }
    return true;
  });
  if (haystackBytes == 0) return false;
  const auto haystackBuffer = makeUniqueNoThrow<char[]>(haystackBytes);
  const auto wordOfByte = makeUniqueNoThrow<uint16_t[]>(haystackBytes);
  if (!haystackBuffer || !wordOfByte) {
    LOG_DBG("CLIP", "Skipping loose highlight match: page=%u bytes, maxAlloc=%u", static_cast<unsigned>(haystackBytes),
            static_cast<unsigned>(ESP.getMaxAllocHeap()));
    return false;
  }
  size_t filled = 0;
  forEachVisiblePageWord(page, [&](const uint16_t wordIndex, const auto&, const auto& block, const size_t i) {
    const char* word = block.wordText(static_cast<uint16_t>(i));
    for (const char* cursor = word + (hasEmSpacePrefix(word) ? 3 : 0); *cursor != '\0' && filled < haystackBytes;) {
      const size_t skip = clipLooseSkipLen(cursor);
      if (skip > 0) {
        cursor += skip;
        continue;
      }
      haystackBuffer[filled] = *cursor++;
      wordOfByte[filled] = wordIndex;
      filled++;
    }
    return true;
  });
  const std::string_view haystack(haystackBuffer.get(), filled);
  if (haystack.empty()) return false;
  const uint16_t firstWord = wordOfByte[0];
  const uint16_t lastWord = wordOfByte[haystack.size() - 1];

  const size_t position = haystack.find(needle);
  if (position != std::string_view::npos) {
    match.startWord = wordOfByte[position];
    match.endWord = wordOfByte[position + needle.size() - 1];
    return true;
  }

  // A clipping can span a page turn, in which case no single page contains the whole text.
  // Accept overlaps anchored at both a page edge and a needle edge: the head of the highlight
  // ending exactly at the page's last byte, its tail starting at the first, or a middle page
  // contained whole. Each candidate must clear a byte floor AND a word floor -- the strict
  // matcher's minPartialMatch equivalent. Bytes alone proved far too loose: six normalized
  // bytes is two short French words ("dans le" -> "dansle"), and any page opening with the
  // same two words the highlight ends with grew a spurious fragment.
  constexpr size_t MIN_SPAN_OVERLAP_BYTES = 12;
  constexpr uint16_t MIN_SPAN_OVERLAP_WORDS = 3;
  const auto spansEnoughWords = [&](const uint16_t first, const uint16_t last) {
    return last >= first && static_cast<uint16_t>(last - first + 1) >= MIN_SPAN_OVERLAP_WORDS;
  };

  if (needle.size() > haystack.size() && haystack.size() >= MIN_SPAN_OVERLAP_BYTES &&
      spansEnoughWords(firstWord, lastWord) && needle.find(haystack) != std::string::npos) {
    match.startWord = firstWord;
    match.endWord = lastWord;
    return true;
  }
  const size_t maxOverlap = std::min(needle.size() - 1, haystack.size());
  for (size_t overlap = maxOverlap; overlap >= MIN_SPAN_OVERLAP_BYTES; overlap--) {
    if (memcmp(haystack.data() + haystack.size() - overlap, needle.data(), overlap) == 0 &&
        spansEnoughWords(wordOfByte[haystack.size() - overlap], lastWord)) {
      match.startWord = wordOfByte[haystack.size() - overlap];
      match.endWord = lastWord;
      return true;
    }
    if (memcmp(haystack.data(), needle.data() + needle.size() - overlap, overlap) == 0 &&
        spansEnoughWords(firstWord, wordOfByte[overlap - 1])) {
      match.startWord = firstWord;
      match.endWord = wordOfByte[overlap - 1];
      return true;
    }
  }
  return false;
}

template <typename PageT>
uint16_t countVisiblePageWords(const PageT& page) {
  uint16_t count = 0;
  forEachVisiblePageWord(page, [&](const uint16_t, const auto&, const auto&, const size_t) {
    if (count == UINT16_MAX) return false;
    count++;
    return true;
  });
  return count;
}

// A view over two already-loaded pages; words are visited without copying text.
template <typename PageT>
struct AdjacentClippingPages {
  const PageT& first;
  const PageT& second;

  template <typename Callback>
  bool forEachTextLine(Callback callback, void* context) const {
    return first.forEachTextLine(callback, context) && second.forEachTextLine(callback, context);
  }
};

template <typename SectionT, typename PageT>
bool findClippingTextOnPage(SectionT& section, const PageT& page, const std::string& clippingText,
                            ClippingPageMatch& match, bool* uniqueMatch = nullptr,
                            const uint8_t expectedTableColumn = UINT8_MAX) {
  if (findClippingTextInPages(page, clippingText, match, uniqueMatch, expectedTableColumn)) return true;

  // Only read a neighbor if this page has an otherwise plausible short fragment.
  // A coincidental trailing "and" must agree with text across the page break.
  ClippingPageMatch shortMatch;
  if (!findClippingTextInPages(page, clippingText, shortMatch, nullptr, expectedTableColumn, true)) return false;

  const uint16_t currentWordCount = countVisiblePageWords(page);
  if (currentWordCount == 0) return false;
  for (const int direction : {1, -1}) {
    const int neighborIndex = section.currentPage + direction;
    if (neighborIndex < 0 || neighborIndex >= section.pageCount) continue;
    // Keep at most one temporary neighboring page, and release it on each attempt.
    // loadPage scopes its reader or reuses the build handle; currentPage is unchanged.
    auto neighbor = section.loadPage(neighborIndex);
    if (!neighbor) {
      LOG_ERR("CLIP", "Could not verify clipping across page %d", neighborIndex);
      continue;
    }
    const bool nextPage = direction > 0;
    const uint16_t boundary = nextPage ? currentWordCount : countVisiblePageWords(*neighbor);
    if (boundary == 0) continue;
    const AdjacentClippingPages<PageT> pages{nextPage ? page : *neighbor, nextPage ? *neighbor : page};
    if (!findClippingTextInPages(pages, clippingText, match, uniqueMatch, expectedTableColumn, false, boundary)) {
      continue;
    }
    if (nextPage) {
      match.endWord = currentWordCount - 1;
      match.reachesClipEnd = false;
    } else {
      match.startWord = 0;
      match.endWord -= boundary;
      match.startsAtClipStart = false;
    }
    return true;
  }
  return false;
}

template <typename PageT>
bool findClippingStoredRangeOnPage(const PageT& page, const Clipping& clipping, const uint16_t currentPage,
                                   const uint16_t currentPageCount, ClippingPageMatch& match) {
  if (clipping.wordCount == 0 || clipping.pageCount == 0 || currentPageCount == 0 || currentPage >= currentPageCount) {
    return false;
  }
  if (clipping.startPage > clipping.endPage || currentPage < clipping.startPage || currentPage > clipping.endPage) {
    return false;
  }

  const uint16_t pageWordCount = countVisiblePageWords(page);
  if (pageWordCount == 0) return false;

  uint16_t startWord = 0;
  uint16_t endWord = static_cast<uint16_t>(pageWordCount - 1);
  if (currentPage == clipping.startPage) {
    if (clipping.startWordIndex >= pageWordCount) return false;
    startWord = clipping.startWordIndex;
  }
  if (currentPage == clipping.endPage) {
    if (clipping.endWordIndex >= pageWordCount) return false;
    endWord = clipping.endWordIndex;
  }
  if (startWord > endWord) return false;

  match.startWord = startWord;
  match.endWord = endWord;
  match.tableSelection = clipping.tableSelection;
  return true;
}

template <typename PageT>
bool findClippingSourceRangeOnPage(const PageT& page, const Clipping& clipping, ClippingPageMatch& match) {
  if (!clippingHasSourceRange(clipping)) return false;
  bool found = false;
  forEachVisiblePageWord(page, [&](const uint16_t, const auto&, const auto& block, const size_t i) {
    const auto source = block.wordSourceRange(i);
    found = source.valid() && source.start < clipping.sourceEnd && source.end > clipping.sourceStart;
    return !found;
  });
  if (found) {
    match.sourceStart = clipping.sourceStart;
    match.sourceEnd = clipping.sourceEnd;
  }
  return found;
}

template <typename StoreT, typename PageT>
void cacheClippingSourceRangeOnPage(StoreT& store, const PageT& page, const size_t index, const Clipping& clipping,
                                    const uint16_t currentPage, const ClippingPageMatch& match) {
  if (clippingHasSourceRange(clipping) || clippingSourceRangeBlocked(clipping) ||
      (currentPage != clipping.startPage && currentPage != clipping.endPage))
    return;
  uint32_t start = UINT32_MAX, end = 0;
  bool complete = true;
  std::string_view prefix, suffix;
  forEachVisiblePageWord(page, [&](const uint16_t word, const auto& line, const auto& block, const size_t i) {
    if (word < match.startWord || word > match.endWord ||
        !ClippingHighlightGeometry::matchesTableSelection(match.tableSelection, line.tableSelection))
      return true;
    const auto source = block.wordSourceRange(i);
    if (source.known() && !source.valid()) return true;
    if (!source.valid()) {
      complete = false;
      return false;
    }
    const char* text = block.wordText(i);
    size_t length = block.wordTextLen(i);
    if (hasEmSpacePrefix(text)) {
      text += 3;
      length -= 3;
    }
    if (block.wordEndsWithInsertedHyphen(i) && length && text[length - 1] == '-') --length;
    if (source.start < start) {
      start = source.start;
      prefix = std::string_view(text, length);
    }
    if (source.end > end) {
      end = source.end;
      suffix = std::string_view(text, length);
    }
    return true;
  });
  if (complete && start < end) {
    bool edgesMatch = false;
    if (!store.clippingTextMatchesEdges(clipping, currentPage == clipping.startPage ? prefix : std::string_view{},
                                        currentPage == clipping.endPage ? suffix : std::string_view{}, edgesMatch))
      return;
    if (!edgesMatch) {
      store.cacheSourceRange(index, UINT32_MAX, 0);
      return;
    }
    store.cacheSourceRange(index, currentPage == clipping.startPage ? start : UINT32_MAX,
                           currentPage == clipping.endPage ? end : UINT32_MAX);
  }
}

inline uint16_t clampSectionPage(const uint32_t page, const uint16_t pageCount) {
  if (pageCount == 0) return 0;
  return static_cast<uint16_t>(std::min<uint32_t>(page, pageCount - 1));
}

inline uint16_t pageFromStoredProgress(const float progress, const uint16_t pageCount) {
  if (pageCount == 0 || progress <= 0.0f) return 0;
  if (progress >= 1.0f) return static_cast<uint16_t>(pageCount - 1);
  return clampSectionPage(static_cast<uint32_t>(progress * static_cast<float>(pageCount) + 0.001f), pageCount);
}

inline uint16_t approximateRelayoutPage(const Clipping& clipping, const uint16_t currentPageCount) {
  if (currentPageCount == 0) return 0;
  if (clipping.pageCount <= 1) return 0;

  const uint32_t oldLastPage = static_cast<uint32_t>(clipping.pageCount - 1);
  const uint32_t newLastPage = static_cast<uint32_t>(currentPageCount - 1);
  const uint32_t scaledPage =
      (static_cast<uint32_t>(clipping.startPage) * newLastPage + oldLastPage / 2U) / oldLastPage;
  return clampSectionPage(scaledPage, currentPageCount);
}

template <typename SectionT>
uint16_t resolveParagraphJumpPage(const SectionT& section, const uint16_t paragraphIndex, const uint16_t fallbackPage) {
  if (section.pageCount == 0 || paragraphIndex == UINT16_MAX) return fallbackPage;

  const uint16_t pageCount = static_cast<uint16_t>(section.pageCount);
  const uint16_t clampedFallback = clampSectionPage(fallbackPage, pageCount);
  const auto paragraphPage = section.getPageForParagraphIndex(paragraphIndex);
  if (!paragraphPage.has_value()) return clampedFallback;

  const uint16_t startPage = clampSectionPage(*paragraphPage, pageCount);
  if (clampedFallback < startPage) return startPage;

  if (paragraphIndex < UINT16_MAX - 1) {
    const auto nextParagraphPage = section.getPageForParagraphIndex(static_cast<uint16_t>(paragraphIndex + 1));
    if (nextParagraphPage.has_value() && *nextParagraphPage > startPage && clampedFallback >= *nextParagraphPage) {
      return static_cast<uint16_t>(*nextParagraphPage - 1);
    }
  }

  return clampedFallback;
}

inline uint8_t tableColumnForSelection(const uint16_t tableSelection) {
  return tableSelection == UINT16_MAX ? UINT8_MAX : static_cast<uint8_t>(tableSelection % TABLE_CELLS_PER_ROW);
}

template <typename SectionT>
bool pageContainsClippingText(SectionT& section, const std::string& clippingText, const uint16_t page,
                              const uint8_t expectedTableColumn = UINT8_MAX) {
  section.currentPage = page;
  auto loadedPage = section.loadPage(page);
  if (!loadedPage) return false;

  ClippingPageMatch match;
  if (findClippingTextOnPage(section, *loadedPage, clippingText, match, nullptr, expectedTableColumn)) return true;
  return findClippingTextOnPageLoose(*loadedPage, clippingText, match);
}

template <typename SectionT>
bool findClippingPageNear(SectionT& section, const std::string& clippingText, const uint16_t center,
                          const uint16_t radius, uint16_t& outPage, const uint8_t expectedTableColumn = UINT8_MAX) {
  if (section.pageCount == 0) return false;

  const uint16_t pageCount = static_cast<uint16_t>(section.pageCount);
  const uint16_t clampedCenter = clampSectionPage(center, pageCount);
  if (pageContainsClippingText(section, clippingText, clampedCenter, expectedTableColumn)) {
    outPage = clampedCenter;
    return true;
  }

  for (uint16_t distance = 1; distance <= radius; ++distance) {
    if (clampedCenter >= distance) {
      const uint16_t before = static_cast<uint16_t>(clampedCenter - distance);
      if (pageContainsClippingText(section, clippingText, before, expectedTableColumn)) {
        outPage = before;
        return true;
      }
    }
    const uint32_t after = static_cast<uint32_t>(clampedCenter) + distance;
    if (after < pageCount &&
        pageContainsClippingText(section, clippingText, static_cast<uint16_t>(after), expectedTableColumn)) {
      outPage = static_cast<uint16_t>(after);
      return true;
    }
  }
  return false;
}

template <typename SectionT>
uint16_t resolveClippingJumpPage(SectionT& section, const Clipping& clipping, const std::string& clippingText,
                                 const uint16_t fallbackPage) {
  if (clippingHasSourceRange(clipping)) {
    const uint16_t center = approximateRelayoutPage(clipping, section.pageCount);
    // Source positions are separate from the older visible-text progress LUT.
    // Verify nearby pages by their actual word ranges, never by repeated text.
    for (int distance = 0; distance <= 8; ++distance) {
      for (const int direction : {-1, 1}) {
        if (distance == 0 && direction == 1) continue;
        const int candidate = static_cast<int>(center) + direction * distance;
        if (candidate < 0 || candidate >= section.pageCount) continue;
        auto page = section.loadPage(candidate);
        ClippingPageMatch match;
        if (page && findClippingSourceRangeOnPage(*page, clipping, match)) return candidate;
      }
    }
    return fallbackPage;
  }
  constexpr uint16_t SEARCH_RADIUS = 8;
  if (section.pageCount == 0) return fallbackPage;

  const uint16_t pageCount = static_cast<uint16_t>(section.pageCount);
  const uint8_t expectedTableColumn = tableColumnForSelection(clipping.tableSelection);
  uint16_t resolvedPage = clampSectionPage(fallbackPage, pageCount);
  const uint16_t approximatePage = approximateRelayoutPage(clipping, pageCount);
  if (!clippingText.empty() &&
      findClippingPageNear(section, clippingText, approximatePage, SEARCH_RADIUS, resolvedPage, expectedTableColumn)) {
    return resolvedPage;
  }

  if (clipping.paragraphIndex != UINT16_MAX) {
    const auto paragraphPage = section.getPageForParagraphIndex(clipping.paragraphIndex);
    if (paragraphPage.has_value() && !clippingText.empty() &&
        findClippingPageNear(section, clippingText, clampSectionPage(*paragraphPage, pageCount), SEARCH_RADIUS,
                             resolvedPage, expectedTableColumn)) {
      return resolvedPage;
    }
  }

  if (!clippingText.empty()) {
    findClippingPageNear(section, clippingText, resolvedPage, SEARCH_RADIUS, resolvedPage, expectedTableColumn);
  }
  return resolvedPage;
}

}  // namespace ClippingPageLocator
