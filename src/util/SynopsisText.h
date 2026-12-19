#pragma once

#include <cstddef>
#include <string>

// A book's synopsis as plain text, from an EPUB's dc:description or BookOrbit's description,
// which often carry escaped HTML. Tags are dropped, block ends and blank lines become
// paragraph breaks ('\n'), the common entities are read and other whitespace collapses. The
// result is cut at `maxBytes` on a character boundary, an ellipsis then marking the cut.
namespace synopsis_text {
constexpr size_t kMaxBytes = 4096;

std::string plain(const std::string& source, size_t maxBytes = kMaxBytes);
// One flow for the four-line excerpt: paragraph breaks read as spaces.
std::string flat(const std::string& text);
}  // namespace synopsis_text
