#pragma once

#include <cstdint>
#include <string>

#include "BookOrbitBookStates.h"

class Epub;
struct RecentBook;

// Helpers for loading and displaying recent-book reading progress.
// Progress values are percentages in the 0-100 range; negative means unknown.
//
// Example:
//   const float progress = RecentBookProgress::loadPercent(book);
//   const std::string label = RecentBookProgress::formatPercent(progress);
namespace RecentBookProgress {
// Loads the saved reading percentage for a recent EPUB, TXT, or Markdown book.
// Returns -1.0f when progress is unavailable or the cache cannot be read.
float loadPercent(const RecentBook& book);
// Loads the cached EPUB reading percentage without opening the EPUB.
// Returns -1.0f when progress is unavailable or the cache cannot be read.
float loadCachedEpubPercent(const RecentBook& book);
// Saves a cached EPUB reading percentage for fast Home screen rendering.
void saveCachedEpubPercent(const std::string& cachePath, float progress);
// Forgets the shown percentage of an EPUB (reset reading). Missing file is fine.
void clearCachedEpubPercent(const std::string& cachePath);
// Calculates and saves cached EPUB progress from a reader position.
void saveCachedEpubPercent(const Epub& epub, int spineIndex, int currentPage, int pageCount);
// What a list or a grid shows of a book: its percentage, and whether it is closed.
enum class Closed : uint8_t { No, Finished, Abandoned };
struct ListState {
  float percent = -1.0f;
  Closed closed = Closed::No;
};
// Reads the statistics flag once for both. One AbandonedBooks serves the whole page.
ListState loadListState(const RecentBook& book, BookOrbitBookStates::AbandonedBooks& abandoned);
// The word a finished or abandoned EPUB shows in place of its progress bar ("Finished",
// "Abandoned"); nullptr while it is being read.
const char* closedLabel(Closed closed);
// Returns true when progress contains a known 0-100 percentage.
bool hasPercent(float progress);
// Formats progress as a rounded percentage string such as "42%".
// Returns an empty string when progress is unknown.
std::string formatPercent(float progress);
// The whole percent shown for a reading position: rounded, except that a book not at its very
// end never reads "100 %" (99.6 shows 99), so 100 % always means the last position (A4
// physical review, B4-UI-02).
inline int shownPercent(const float progress) {
  const float clamped = progress < 0.0f ? 0.0f : (progress > 100.0f ? 100.0f : progress);
  const int rounded = static_cast<int>(clamped + 0.5f);
  return rounded >= 100 && clamped < 100.0f ? 99 : rounded;
}
// The percent a book's progress shows outside the reader: a book marked finished counts as
// 100 % (maintainer, 22/12), wherever its last position was. Its position is kept: "Resume"
// opens where reading stopped, and "Read again" or "Reset reading" start over.
inline float shownBookPercent(const float percent, const bool completed) { return completed ? 100.0f : percent; }
}  // namespace RecentBookProgress
