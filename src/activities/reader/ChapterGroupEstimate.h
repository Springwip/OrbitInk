#pragma once

#include <cstdint>

// The page count shown for a chapter of the contents that spans several spine items (status
// bar, reader menu, drawer). The siblings' page units are cached per spine item and layout
// settings by EpubReaderActivity::refreshChapterGroupEstimate(), which loads their section
// files; resolve() adds the current spine item as it is laid out now. Pure arithmetic: no
// book, section or settings access, so it is tested on plain numbers.
struct ChapterGroupEstimate {
  int currentSpineIndex = -1;
  int firstSpineIndex = -1;
  int lastSpineIndex = -1;
  uint32_t settingsSignature = 0;
  uint64_t knownSiblingImageUnits = 0;
  uint64_t knownSiblingNonImageUnits = 0;
  uint32_t knownSiblingBytes = 0;
  uint32_t unknownSiblingBytes = 0;
  uint64_t precedingKnownImageUnits = 0;
  uint64_t precedingKnownNonImageUnits = 0;
  uint32_t precedingUnknownBytes = 0;
  uint16_t unknownSiblingCount = 0;
  uint16_t precedingUnknownCount = 0;
  bool siblingEstimateUsed = false;
  bool valid = false;

  // The current spine item: its XHTML bytes, its page units so far, the page shown and
  // whether its page count is final.
  struct Current {
    uint32_t bytes = 0;
    uint64_t imageUnits = 0;
    uint64_t nonImageUnits = 0;
    int page = 0;
    bool building = false;
    bool partial = false;
  };

  // The group's one-based page, its page count and the progress before the page. Leaves the
  // outputs alone and returns false when nothing is known to project from.
  bool resolve(const Current& current, int& currentPage, int& pageCount, float& chapterProgress,
               bool& pageCountEstimated) const;
};
