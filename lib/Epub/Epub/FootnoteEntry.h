#pragma once

#include <cstdint>
#include <cstring>

#define FOOTNOTE_NUMBER_LEN 32
#define FOOTNOTE_HREF_LEN 96
inline constexpr uint16_t EPUB_MAX_FOOTNOTES_PER_PAGE = 16;

struct FootnoteEntry {
  // Section caches write both arrays whole (Page.cpp), so every byte past the text must be
  // zero: only the first one was before, and up to 127 bytes of old heap reached the card
  // after each link (CrossPoint 2.1 36bd50d).
  char number[FOOTNOTE_NUMBER_LEN]{};
  char href[FOOTNOTE_HREF_LEN]{};
  // Matches this destination to the laid-out words that display the link.
  // Zero is reserved for older/non-interactive entries.
  uint8_t linkId = 0;
};
