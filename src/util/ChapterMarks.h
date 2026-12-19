#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

// Chapter boundaries on the reader's book progress bar, in thousandths of the book.
//
// Adapted from Kaft (maxvoltar/kaft-crosspoint, branch theme, `loadChapterMarks`, MIT).
// Books split into parts would only show the parts at the top contents level, so the
// deepest level that still gives at most MAX_MARKS segments is used; a long top level
// alone still shows, down to MAX_TOP_LEVEL_MARKS segments (about 5 px on the A4).
namespace ChapterMarks {

constexpr size_t MAX_MARKS = 40;
constexpr size_t MAX_TOP_LEVEL_MARKS = 100;

// One contents entry: its nesting level and where its spine item starts (0-1000).
struct Entry {
  uint8_t level;
  uint16_t mark;
};

// Fill `marks` (sorted, unique, strictly inside 0-1000) from the contents entries.
inline void select(const std::vector<Entry>& entries, std::vector<uint16_t>& marks) {
  marks.clear();
  std::vector<uint8_t> levels;
  levels.reserve(8);
  for (const Entry& entry : entries) {
    if (std::find(levels.begin(), levels.end(), entry.level) == levels.end()) levels.push_back(entry.level);
  }
  std::sort(levels.begin(), levels.end());
  std::vector<uint16_t> candidate;
  candidate.reserve(entries.size());
  for (const uint8_t maxLevel : levels) {
    candidate.clear();
    for (const Entry& entry : entries) {
      if (entry.level <= maxLevel && entry.mark > 0 && entry.mark < 1000) candidate.push_back(entry.mark);
    }
    std::sort(candidate.begin(), candidate.end());
    candidate.erase(std::unique(candidate.begin(), candidate.end()), candidate.end());
    if (candidate.size() > MAX_MARKS) {
      if (marks.empty() && candidate.size() <= MAX_TOP_LEVEL_MARKS) marks = candidate;
      break;
    }
    marks = candidate;
  }
  marks.shrink_to_fit();
}

}  // namespace ChapterMarks
