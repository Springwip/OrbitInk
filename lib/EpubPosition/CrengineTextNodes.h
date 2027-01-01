#pragma once
/**
 * How KOReader's engine (crengine) numbers the text()[N] of an element and the characters in them,
 * so that a position means the same place on both sides. Internal to lib/EpubPosition.
 *
 * crengine does not keep the text of the file as it is:
 * - whitespace alone is no text node next to a block: at the start of a block, before or after one;
 * - outside <pre>, a run of whitespace is one character;
 * - a text longer than 8192 characters is several nodes, cut after a space.
 * It decides with the computed CSS; here an element is a block by its name, so a book whose CSS
 * changes that can still disagree.
 *
 * Checked against crengine 1243d33 itself. The first two rules are adapted from CrossInk BookOrbit
 * 89aeb1b and a9b50e7 (MIT).
 */
#include <cstdint>
#include <string_view>

#include "XPathBuildCommon.h"

inline bool isXmlWhitespace(const char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// Elements whose whitespace is kept, for their descendants too.
inline bool isCrenginePreTag(const std::string_view name) {
  return equalsTag(name, "pre") || equalsTag(name, "listing") || equalsTag(name, "textarea") || equalsTag(name, "xmp");
}

inline bool isCrengineBlockTag(const std::string_view name) {
  static constexpr std::string_view BLOCK_TAGS[] = {
      "address",  "article", "aside",   "blockquote", "body",   "canvas", "caption", "center",  "col",
      "colgroup", "dd",      "details", "dialog",     "dir",    "div",    "dl",      "dt",      "fieldset",
      "figure",   "footer",  "form",    "figcaption", "h1",     "h2",     "h3",      "h4",      "h5",
      "h6",       "header",  "hgroup",  "hr",         "iframe", "legend", "li",      "listing", "main",
      "map",      "menu",    "nav",     "noscript",   "ol",     "output", "p",       "pre",     "search",
      "section",  "select",  "summary", "table",      "tbody",  "td",     "tfoot",   "th",      "thead",
      "textarea", "tr",      "ul",      "video",      "xmp"};
  for (const auto tag : BLOCK_TAGS) {
    if (equalsTag(name, tag)) return true;
  }
  return false;
}

// The text nodes directly inside one element, fed in reading order.
class CrengineTextNodes {
 public:
  // keepsWhitespace: the element is, or is inside, an isCrenginePreTag.
  CrengineTextNodes(const std::string_view tag, const bool keepsWhitespace)
      : keepsWhitespace_(keepsWhitespace),
        afterInline_(!isCrengineBlockTag(tag)),
        dropsNewline_(isCrenginePreTag(tag)) {}

  // A child element opens.
  void onChild(const std::string_view tag) {
    endNode();
    const bool block = isCrengineBlockTag(tag);
    if (!block || keepsWhitespace_) count_ += waiting_;
    waiting_ = 0;
    afterInline_ = !block;
    dropsNewline_ = false;
  }

  // A comment, a processing instruction or an edge of CDATA cuts the text in two.
  void endNode() {
    if (open_ && !numbered_ && (afterInline_ || keepsWhitespace_)) ++waiting_;
    open_ = false;
  }

  // The next character of text, by its first byte.
  void onText(const char c) {
    const bool space = isXmlWhitespace(c);
    if (!open_) {
      open_ = true;
      numbered_ = false;
      startPiece(0, 0);
    }
    const bool dropped = dropsNewline_ && c == '\n';
    dropsNewline_ = false;
    if (dropped) return;
    if (!numbered_ && (keepsWhitespace_ || !space)) {
      count_ += waiting_ + 1;
      waiting_ = 0;
      numbered_ = true;
      afterInline_ = true;
    }
    if (numbered_ && read_ == MAX_NODE_LENGTH) {
      ++count_;
      // Without a space the cut is right here.
      startPiece(spaceRead_ > 0 ? read_ - spaceRead_ : 0, spaceRead_ > 0 ? length_ - spaceLength_ : 0);
    }
    measure(space);
  }

  // Text nodes numbered so far.
  uint32_t count() const { return count_; }
  // N of the open text()[N], 0 while it is whitespace that may not count.
  uint32_t index() const { return open_ && numbered_ ? count_ : 0; }
  // Offset of the last character in its node, and the length of that node so far.
  uint32_t offset() const { return offset_; }
  uint32_t length() const { return length_; }

 private:
  static constexpr uint32_t MAX_NODE_LENGTH = 8192;

  void measure(const bool space) {
    ++read_;
    const bool repeated = space && lastWasSpace_ && !keepsWhitespace_;
    offset_ = repeated ? length_ - 1 : length_;
    if (!repeated) ++length_;
    lastWasSpace_ = space;
    if (space) {
      spaceRead_ = read_;
      spaceLength_ = length_;
    }
  }

  void startPiece(const uint32_t read, const uint32_t length) {
    read_ = read;
    length_ = length;
    spaceRead_ = 0;
    spaceLength_ = 0;
    if (read == 0) lastWasSpace_ = false;
  }

  uint32_t count_ = 0;
  uint32_t waiting_ = 0;  // whitespace nodes that count unless a block follows
  uint32_t offset_ = 0;
  uint32_t length_ = 0;
  uint32_t read_ = 0;  // characters of the file in this node
  uint32_t spaceRead_ = 0;
  uint32_t spaceLength_ = 0;
  bool open_ = false;
  bool numbered_ = false;
  bool lastWasSpace_ = false;
  const bool keepsWhitespace_;
  bool afterInline_;
  bool dropsNewline_;  // the line break right after <pre> is not text
};
