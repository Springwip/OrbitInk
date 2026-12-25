#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace library {

// Grouping for the OrbitInk Library tabs (All, Series). Rows are read in the index's
// series order, where the books of one series are contiguous and books without a series
// have an empty key. An entry is a run of rows: its first row and its length.

// Reads the folded series name of a row ("" when the book has none); false on a read error.
using SeriesKeyReader = bool (*)(void* context, uint16_t row, std::string& folded);

// Writes one entry per series run, and one per book without a series when keepSingles is
// set. first and length hold at least `rows` entries. Returns the entry count, or -1 when a
// row cannot be read.
inline int groupSeriesRuns(const uint16_t rows, const bool keepSingles, const SeriesKeyReader read, void* context,
                           uint16_t* first, uint16_t* length) {
  std::string key;
  std::string previous;
  int entries = 0;
  for (uint16_t row = 0; row < rows; ++row) {
    if (!read(context, row, key)) return -1;
    if (key.empty()) {
      previous.clear();
      if (keepSingles) {
        first[entries] = row;
        length[entries++] = 1;
      }
      continue;
    }
    if (!previous.empty() && key == previous) {
      length[entries - 1]++;
      continue;
    }
    first[entries] = row;
    length[entries++] = 1;
    previous.swap(key);
  }
  return entries;
}

// Orders entries by a fixed-size key per entry (keyBytes each, compared bytewise), keeping
// equal keys in their current order. order, sortedFirst and sortedLength are scratch of
// `count` entries; first and length receive the result.
inline void sortEntriesByKey(const uint16_t count, const char* keys, const size_t keyBytes, uint16_t* order,
                             uint16_t* first, uint16_t* length, uint16_t* sortedFirst, uint16_t* sortedLength) {
  for (uint16_t i = 0; i < count; ++i) order[i] = i;
  std::stable_sort(order, order + count, [keys, keyBytes](const uint16_t a, const uint16_t b) {
    return memcmp(keys + a * keyBytes, keys + b * keyBytes, keyBytes) < 0;
  });
  for (uint16_t i = 0; i < count; ++i) {
    sortedFirst[i] = first[order[i]];
    sortedLength[i] = length[order[i]];
  }
  memcpy(first, sortedFirst, count * sizeof(uint16_t));
  memcpy(length, sortedLength, count * sizeof(uint16_t));
}

// A volume an open series does not hold: the row it takes among the volumes, and its number.
struct MissingVolume {
  uint16_t row;
  uint16_t number;
};

// Reads a volume's number in its series; negative when it has no whole number.
using VolumeReader = int (*)(void* context, uint16_t volume);

// The numbers skipped between the volumes of a series in reading order, at most `capacity`. A
// first volume other than 1 leaves nothing to say: some series are numbered from further on.
inline int missingVolumes(const uint16_t volumes, const VolumeReader read, void* context, MissingVolume* out,
                          const int capacity) {
  int count = 0;
  int previous = -1;
  for (uint16_t volume = 0; volume < volumes; ++volume) {
    const int number = read(context, volume);
    if (number < 0) continue;
    for (int skipped = previous + 1; previous >= 0 && skipped < number && count < capacity; ++skipped) {
      out[count] = {static_cast<uint16_t>(volume + count), static_cast<uint16_t>(skipped)};
      ++count;
    }
    previous = number;
  }
  return count;
}

}  // namespace library
