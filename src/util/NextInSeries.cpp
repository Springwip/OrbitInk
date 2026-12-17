// The next volume of a book's series on the card (NextBookFinder.h), from the Library index
// only: kept apart from the folder walk so the index tests build it alone.
#include <HalStorage.h>
#include <LibraryBuilder.h>
#include <LibraryIndexFile.h>
#include <LibraryText.h>
#include <Logging.h>

#include <cmath>
#include <cstring>

#include "NextBookFinder.h"

float NextBookFinder::seriesPositionValue(const uint32_t sortableBits) {
  const uint32_t bits = sortableBits & 0x80000000u ? sortableBits ^ 0x80000000u : ~sortableBits;
  float value = 0;
  memcpy(&value, &bits, sizeof(value));
  return value;
}

bool NextBookFinder::missingVolumeBetween(const float current, const float next, int& missing) {
  // Decimal volumes (2.5) sit between two whole ones and fill nothing: from 2 or 2.5, the
  // next whole volume is 3, and a proposal past it skips that volume.
  const float expected = std::floor(current) + 1.0f;
  if (next <= expected + 0.0001f) return false;
  missing = static_cast<int>(expected);
  return true;
}

size_t NextBookFinder::findNextInSeries(const std::string& currentBookPath, SeriesNext* out, const size_t maxCount) {
  if (currentBookPath.empty() || !out || maxCount == 0 || !Storage.exists(library::libraryIndexPath())) return 0;
  // The index as the Library last left it, even when due for a rescan: series and paths
  // are only read, and the result is checked on the card below.
  library::LibraryIndexFile index;
  if (!index.open(library::libraryIndexPath()) && !index.openForReconciliation(library::libraryIndexPath())) {
    return 0;
  }
  const uint64_t target = library::clixPathHash(currentBookPath.data(), currentBookPath.size());
  const uint16_t count = index.bookCount();

  // Pass 1: this book's series, author and position.
  library::ClixRecord record{};
  std::string series;
  std::string title;
  std::string author;
  uint32_t position = UINT32_MAX;
  uint16_t self = UINT16_MAX;
  for (uint16_t k = 0; k < count; ++k) {
    uint64_t hash = 0;
    if (!index.readRecord(k, record) || !index.readPathHash(record, hash)) return 0;
    if (hash != target) continue;
    if (!index.readSeries(record, series) || !index.readSeriesPosition(record, position) ||
        !index.readDisplayText(record, title, author)) {
      return 0;
    }
    self = k;
    break;
  }
  if (self == UINT16_MAX || series.empty() || position == UINT32_MAX) return 0;
  const std::string selfAuthor = library::fold(author);

  // Pass 2: the smallest later position in the same series, by the same author when both
  // books name one (two series can share a name). Positions are stored as sortable float
  // bits, so they compare as unsigned integers. Ties are editions of one volume: all kept.
  constexpr size_t MAX_TIES = 3;
  uint16_t best[MAX_TIES];
  size_t bestCount = 0;
  uint32_t bestPosition = UINT32_MAX;
  std::string other;
  for (uint16_t k = 0; k < count; ++k) {
    if (k == self) continue;
    uint32_t candidate = UINT32_MAX;
    if (!index.readRecord(k, record) || !index.readSeriesPosition(record, candidate)) return 0;
    if (candidate == UINT32_MAX || candidate <= position || candidate > bestPosition) continue;
    if (!index.readSeries(record, other) || other != series) continue;
    if (!index.readDisplayText(record, title, author)) return 0;
    if (!selfAuthor.empty() && !author.empty() && library::fold(author) != selfAuthor) continue;
    if (candidate < bestPosition) {
      bestPosition = candidate;
      bestCount = 0;
    }
    if (bestCount < MAX_TIES) best[bestCount++] = k;
  }

  int missing = 0;
  const bool gap =
      bestCount > 0 && missingVolumeBetween(seriesPositionValue(position), seriesPositionValue(bestPosition), missing);
  size_t found = 0;
  for (size_t i = 0; i < bestCount && found < maxCount; ++i) {
    SeriesNext& next = out[found];
    if (!index.readRecord(best[i], record) || !index.readPath(record, next.path)) return found;
    if (!Storage.exists(next.path.c_str())) continue;  // moved since the last scan
    if (!index.readDisplayText(record, next.title, author) || next.title.empty()) {
      next.title = next.path.substr(next.path.rfind('/') + 1);
    }
    next.hasMissingVolume = gap;
    next.missingVolume = missing;
    LOG_INF("NBF", "Next in series \"%s\": %s%s", series.c_str(), next.path.c_str(),
            gap ? " (a volume before it is not on the card)" : "");
    ++found;
  }
  return found;
}
