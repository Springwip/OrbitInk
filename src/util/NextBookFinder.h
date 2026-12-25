#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace NextBookFinder {

// Collects up to maxCount book files that order after currentBookPath's filename
// (natural sort, same ordering as the file browser) within the same folder.
// Returns bare filenames in sorted order; the current file itself is excluded.
// Single directory pass keeping only the maxCount best matches, so memory stays
// bounded regardless of folder size.
std::vector<std::string> findNextBooks(const std::string& currentBookPath, size_t maxCount);

// The next volume of the book's series on the card (OrbitInk Next lot 4, beta.3 n° 3): the
// Library index books with the same series name and author and the smallest series position
// after this one's, wherever they are filed. Several books at that position (editions of one
// volume) are all returned, up to maxCount. Reads only the existing index (series come from
// BookOrbit, then the EPUB metadata, never the file name); 0 when the index is missing, the
// book has no series or position, or no later volume is on the card. Two passes over the
// index records, nothing kept but the results.
struct SeriesNext {
  std::string path;
  std::string title;
  // A volume number between this book and the proposal that is not on the card (the
  // proposal is never "next" in silence); valid when hasMissingVolume.
  bool hasMissingVolume = false;
  int missingVolume = 0;
};
size_t findNextInSeries(const std::string& currentBookPath, SeriesNext* out, size_t maxCount);

// Series positions as the index stores them: IEEE-754 bits flipped so that the unsigned
// order is the numeric order (LibraryBuilder parseSeriesPosition).
float seriesPositionValue(uint32_t sortableBits);
// The first whole volume number after `current` that no position in (current, next) fills,
// when `next` comes after it: 2 -> 4 misses 3; 2 -> 3, 2 -> 2.5 and 2.5 -> 3 miss nothing.
bool missingVolumeBetween(float current, float next, int& missing);

// What the book sheet shows of a series: the book's own series name and position as the
// Library index holds them (BookOrbit's series wins over the EPUB's there), and the next
// volume on the card when there is one. Positions are the index's sortable bits;
// CLIX_UNKNOWN_SERIES_POSITION (UINT32_MAX) when unknown. False when the index is missing
// or unreadable, or the book is not in it.
struct SeriesPlace {
  std::string series;
  uint32_t position = UINT32_MAX;
  std::string nextPath;
  std::string nextTitle;
  std::string nextAuthor;
  uint32_t nextPosition = UINT32_MAX;
};
bool findSeriesPlace(const std::string& currentBookPath, SeriesPlace& out);

// "2" or "2,5" ("2.5" in English) from the index's sortable position bits; false when the
// position is unknown or out of range.
bool formatSeriesPosition(uint32_t bits, char* out, size_t size);
// The position as a number, -1 when it is unknown or not whole.
int wholeSeriesPosition(uint32_t bits);

}  // namespace NextBookFinder
