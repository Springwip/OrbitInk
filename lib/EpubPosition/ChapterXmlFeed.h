#pragma once
/**
 * How the position resolvers of this library read a chapter's HTML entities, so that they count
 * the same text as the page layout (ChapterHtmlSlimParser). Internal to lib/EpubPosition.
 * Adapted from Matcha Reader 3a3078d (MIT, Copyright (c) 2026 Eszter Schuffert).
 */
#include <AmpersandGuard.h>
#include <Epub/htmlEntities.h>
#include <Epub/parsers/XhtmlDoctype.h>
#include <expat.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

// Feeds expat the next bytes of a chapter; `firstChunk` starts true and, like `ampersands`, belongs
// to the caller. The end of the chapter goes through finishChapter().
inline XML_Status parseChapterChunk(XML_Parser parser, AmpersandGuard& ampersands, bool& firstChunk,
                                    const uint8_t* buffer, const size_t size) {
  std::string_view text(reinterpret_cast<const char*>(buffer), size);
  const auto feed = [parser, &ampersands](const std::string_view part) {
    return ampersands.parse(parser, part, false);
  };
  if (firstChunk) {
    firstChunk = false;
    const DoctypePatch patch = findDoctypePatch(text);
    if (patch.inject) {
      XML_Status status = feed(text.substr(0, patch.keep));
      if (status == XML_STATUS_OK) status = feed(EXTERNAL_DOCTYPE);
      if (status != XML_STATUS_OK) return status;
      text.remove_prefix(patch.keep + patch.skip);
    }
  }
  return feed(text);
}

inline XML_Status finishChapter(XML_Parser parser, AmpersandGuard& ampersands) {
  return ampersands.parse(parser, {}, true);
}

// The text of an entity reference that expat hands over unexpanded, as the layout shows it: its
// value, or the reference itself when the name is unknown. Empty for anything else.
inline std::string_view entityText(const XML_Char* data, const int len) {
  if (len < 3 || data[0] != '&' || data[len - 1] != ';') return {};
  const char* known = lookupHtmlEntity(data, static_cast<size_t>(len));
  return known ? std::string_view(known) : std::string_view(data, static_cast<size_t>(len));
}
