#pragma once
/**
 * Feeds expat a book's text while mending the '&' that XML does not allow.
 *
 * Expat ends the parse at an '&' that starts no reference ("AT&T", "a?b=1&c=2"), so the rest of a
 * chapter, or the whole book, was lost to one character. Such an '&' is fed as "&amp;", and shows
 * as written.
 *
 * Chapters keep their named entities (&nbsp;): XhtmlDoctype.h lets expat hand them over. The
 * package and contents files have no such DOCTYPE: with a lookup, a name it knows is fed as its
 * text and any other as written, unless the file declares entities of its own.
 *
 * The need for it was found in Witchhunt Reader 21f670e3 (MIT); its parser is another one, no code
 * is shared.
 */
#include <expat.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "LegacyEncoding.h"

class AmpersandGuard {
 public:
  // The text of an entity given as "&name;", or nullptr when the name is unknown.
  using EntityLookup = const char* (*)(const char* entity, size_t len);

  explicit AmpersandGuard(const EntityLookup lookup = nullptr) : lookup_(lookup) {}

  // Takes the place of XML_Parse. A reference may be split between two calls. Stops at the first
  // status that is not XML_STATUS_OK, and returns it.
  XML_Status parse(XML_Parser parser, std::string_view data, const bool isFinal) {
    if (started_ == 0) legacyencoding::accept(parser, data);
    XML_Status status = parseHeld(parser, data);
    size_t fed = 0;
    for (size_t at = 0; status == XML_STATUS_OK && at < data.size();) {
      if (!isReferenceStart(data[at])) {
        ++at;
        continue;
      }
      const std::string_view rest = data.substr(at, MAX_REFERENCE);
      const size_t length = referenceLength(rest);
      if (length == INCOMPLETE) {
        status = feed(parser, data.substr(fed, at - fed));
        held_ = rest.size();
        std::copy(rest.begin(), rest.end(), heldText_);
        fed = data.size();
        break;
      }
      const Mended mended = mend(rest.substr(0, length));
      if (!mended.text.empty()) {
        status = feed(parser, data.substr(fed, at - fed));
        if (status == XML_STATUS_OK) status = feed(parser, mended.text);
        fed = at + mended.replaced;
      }
      at += mended.replaced;
    }
    if (status == XML_STATUS_OK) status = feed(parser, data.substr(fed));
    if (!isFinal || status != XML_STATUS_OK) return status;
    if (held_ > 0) status = feedHeldAsText(parser);
    return status == XML_STATUS_OK ? XML_Parse(parser, "", 0, XML_TRUE) : status;
  }

 private:
  static constexpr size_t MAX_REFERENCE = 32;  // the longest HTML entity name has 24 letters
  static constexpr size_t INCOMPLETE = SIZE_MAX;
  static constexpr std::string_view AMP = "&amp;";

  EntityLookup lookup_;
  char heldText_[MAX_REFERENCE] = {};  // the start of a reference, cut by the end of a call
  size_t held_ = 0;
  uint64_t recent_ = 0;  // the last eight bytes
  uint8_t started_ = 0;
  bool inCdata_ = false;       // nothing is a reference there
  bool wideEncoding_ = false;  // UTF-16: its bytes are not looked at
  bool declaresEntities_ = false;

  static XML_Status feed(XML_Parser parser, const std::string_view text) {
    return text.empty() ? XML_STATUS_OK : XML_Parse(parser, text.data(), static_cast<int>(text.size()), XML_FALSE);
  }

  static constexpr uint64_t packed(const std::string_view text) {
    uint64_t value = 0;
    for (size_t i = 0; i < text.size(); ++i) value = (value << 8) | static_cast<uint8_t>(text[i]);
    return value;
  }

  // Follows the CDATA sections and declarations; true for an '&' that may start a reference.
  bool isReferenceStart(const char c) {
    const auto byte = static_cast<uint8_t>(c);
    if (started_ < 2) {
      ++started_;
      // A NUL or a UTF-16 mark in the first two bytes.
      if (byte == 0 || byte >= 0xFE) wideEncoding_ = true;
    }
    if (wideEncoding_) return false;
    recent_ = (recent_ << 8) | byte;
    if (inCdata_) {
      if ((recent_ & 0xFFFFFF) == packed("]]>")) inCdata_ = false;
      return false;
    }
    if (c == '[' && recent_ == packed("![CDATA[")) inCdata_ = true;
    if (c == 'Y' && recent_ == packed("<!ENTITY")) declaresEntities_ = true;
    return c == '&';
  }

  static bool isDigit(const char c, const int base) {
    if (c >= '0' && c <= '9') return true;
    const char lower = static_cast<char>(c | 0x20);
    return base == 16 && lower >= 'a' && lower <= 'f';
  }
  static bool isNameChar(const char c, const bool first) {
    const char lower = static_cast<char>(c | 0x20);
    if ((lower >= 'a' && lower <= 'z') || c == '_' || c == ':' || static_cast<uint8_t>(c) >= 0x80) return true;
    return !first && (isDigit(c, 10) || c == '-' || c == '.');
  }

  // The length of the reference `text` starts with, 0 when it starts none, INCOMPLETE when the text
  // ends before that is known.
  static size_t referenceLength(const std::string_view text) {
    const bool number = text.substr(0, 2) == "&#";
    const bool hex = text.substr(0, 3) == "&#x";
    const size_t first = hex ? 3 : number ? 2 : 1;
    for (size_t i = first; i < text.size(); ++i) {
      if (text[i] == ';') return i > first ? i + 1 : 0;
      const bool belongs = number ? isDigit(text[i], hex ? 16 : 10) : isNameChar(text[i], i == first);
      if (!belongs) return 0;
    }
    return text.size() < MAX_REFERENCE ? INCOMPLETE : 0;
  }

  // `text` goes to expat in place of the first `replaced` bytes; empty when they stay as they are.
  struct Mended {
    std::string_view text;
    size_t replaced;
  };

  // `reference` is empty for an '&' that starts none.
  Mended mend(const std::string_view reference) const {
    if (reference.empty()) return {AMP, 1};
    const Mended unchanged{{}, reference.size()};
    if (!lookup_ || declaresEntities_ || reference[1] == '#') return unchanged;
    for (const std::string_view known : {"&amp;", "&lt;", "&gt;", "&quot;", "&apos;"}) {
      if (reference == known) return unchanged;
    }
    const char* text = lookup_(reference.data(), reference.size());
    return text ? Mended{text, reference.size()} : Mended{AMP, 1};
  }

  XML_Status feedHeldAsText(XML_Parser parser) {
    const std::string_view rest(heldText_ + 1, held_ - 1);
    held_ = 0;
    const XML_Status status = feed(parser, AMP);
    return status == XML_STATUS_OK ? feed(parser, rest) : status;
  }

  // Ends the reference the previous call cut, taking what it needs from the front of `data`.
  XML_Status parseHeld(XML_Parser parser, std::string_view& data) {
    while (held_ > 0 && !data.empty()) {
      heldText_[held_++] = data.front();
      const std::string_view text(heldText_, held_);
      const size_t length = referenceLength(text);
      if (length == INCOMPLETE) {
        data.remove_prefix(1);
        continue;
      }
      if (length == 0) {
        --held_;  // the byte that does not belong is read again as text
        return feedHeldAsText(parser);
      }
      data.remove_prefix(1);
      const Mended mended = mend(text);
      if (mended.replaced == 1) return feedHeldAsText(parser);
      held_ = 0;
      return feed(parser, mended.text.empty() ? text : mended.text);
    }
    return XML_STATUS_OK;
  }
};
