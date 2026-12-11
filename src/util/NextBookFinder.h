#pragma once

#include <string>
#include <vector>

namespace NextBookFinder {

// Collects up to maxCount book files that order after currentBookPath's filename
// (natural sort, same ordering as the file browser) within the same folder.
// Returns bare filenames in sorted order; the current file itself is excluded.
// Single directory pass keeping only the maxCount best matches, so memory stays
// bounded regardless of folder size.
std::vector<std::string> findNextBooks(const std::string& currentBookPath, size_t maxCount);

// The next volume of the book's series on the card (OrbitInk Next lot 4): the Library
// index book with the same series name and the smallest series position after this
// one's, wherever it is filed. Reads only the existing index (series come from the EPUB
// metadata when the Library reads it); false when the index is missing, the
// book has no series or position, or no later volume is on the card. Two passes over
// the index records, nothing kept.
bool findNextInSeries(const std::string& currentBookPath, std::string& outPath, std::string& outTitle);

}  // namespace NextBookFinder
