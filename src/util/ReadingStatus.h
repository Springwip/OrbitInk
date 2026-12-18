#pragma once

#include <cstdint>

// A book's reading status on this reader, as the Library's status filter shows it (RFC-0001:
// All / To read / In progress / Finished; an unknown state is never classified silently).
// It rests on local evidence only: the completion flag of the reading statistics and the
// saved reading position. Formats without reading statistics stay Unknown.
enum class ReadingStatus : uint8_t { Unknown, ToRead, InProgress, Finished };

namespace reading_status {

// tracked: the format keeps reading statistics (EPUB). hasCache: the book's cache folder
// exists. finished: the statistics mark it finished. hasPosition: a reading position is saved.
constexpr ReadingStatus classify(const bool tracked, const bool hasCache, const bool finished, const bool hasPosition) {
  if (!tracked) return ReadingStatus::Unknown;
  if (!hasCache) return ReadingStatus::ToRead;  // never opened here
  if (finished) return ReadingStatus::Finished;
  return hasPosition ? ReadingStatus::InProgress : ReadingStatus::ToRead;
}

// The Library filter value (CrossPointSettings::libraryStatusFilter) keeps a book when it is
// All, or when the book's known status is the chosen one.
constexpr bool keeps(const uint8_t filter, const ReadingStatus status) {
  return filter == 0 || static_cast<uint8_t>(status) == filter;
}

}  // namespace reading_status
