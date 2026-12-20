#include "ChapterGroupEstimate.h"

#include <Epub/PageCountEstimator.h>

#include <algorithm>

// Moved from EpubReaderActivity::resolveChapterGroupPageProgress(); the reader still checks
// that the cache is for the open spine item and measures the current item.
bool ChapterGroupEstimate::resolve(const Current& current, int& currentPage, int& pageCount, float& chapterProgress,
                                   bool& pageCountEstimated) const {
  const uint32_t currentBytes = current.bytes;
  const uint64_t currentImageUnits = current.imageUnits;
  const uint64_t currentNonImageUnits = current.nonImageUnits;
  const uint64_t knownImageUnits = knownSiblingImageUnits + currentImageUnits;
  const uint64_t knownNonImageUnits = knownSiblingNonImageUnits + currentNonImageUnits;
  const uint64_t knownBytes = static_cast<uint64_t>(knownSiblingBytes) + currentBytes;
  if (knownImageUnits + knownNonImageUnits == 0 || knownBytes == 0) return false;

  const auto estimateUnknownUnits = [knownNonImageUnits, knownBytes](const uint32_t bytes, const uint16_t itemCount) {
    if (bytes == 0 || itemCount == 0) return uint64_t{0};
    const uint64_t projected = PageCountEstimator::projectNonImageUnits(knownNonImageUnits, bytes, knownBytes);
    const uint64_t minimum = static_cast<uint64_t>(itemCount) * PageCountEstimator::kUnitsPerPage;
    return std::max(minimum, projected);
  };
  const uint64_t unknownUnits = estimateUnknownUnits(unknownSiblingBytes, unknownSiblingCount);
  const uint64_t precedingUnknownUnits = estimateUnknownUnits(precedingUnknownBytes, precedingUnknownCount);
  const uint64_t groupedTotalUnits = knownImageUnits + knownNonImageUnits + unknownUnits;
  const uint64_t groupedCurrentUnits = precedingKnownImageUnits + precedingKnownNonImageUnits + precedingUnknownUnits +
                                       (static_cast<uint64_t>(current.page) + 1U) * PageCountEstimator::kUnitsPerPage;
  const uint64_t groupedTotal = groupedTotalUnits / PageCountEstimator::kUnitsPerPage;
  const uint64_t groupedCurrent = groupedCurrentUnits / PageCountEstimator::kUnitsPerPage;
  pageCount = static_cast<int>(std::min<uint64_t>(PageCountEstimator::kMaxPages, std::max<uint64_t>(1, groupedTotal)));
  currentPage =
      static_cast<int>(std::min<uint64_t>(std::max<uint64_t>(1, groupedCurrent), static_cast<uint64_t>(pageCount)));
  chapterProgress = pageCount > 0 ? static_cast<float>(currentPage - 1) / static_cast<float>(pageCount) : 0.0f;
  pageCountEstimated = current.building || current.partial || siblingEstimateUsed || unknownSiblingCount > 0;
  return true;
}
