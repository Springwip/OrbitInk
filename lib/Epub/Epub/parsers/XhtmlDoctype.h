#pragma once
/**
 * Makes expat accept the HTML entities of a chapter (&nbsp;, &mdash;).
 *
 * Expat ends the parse on an entity it has no declaration for unless the document names an
 * external DTD: only then does it hand the reference to the default handler. A chapter without a
 * DOCTYPE, or with HTML5's bare <!DOCTYPE html>, is fed one that does; it is never fetched.
 * Adapted from Matcha Reader 3a3078d (MIT, Copyright (c) 2026 Eszter Schuffert).
 */
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <string_view>

inline constexpr std::string_view EXTERNAL_DOCTYPE =
    "<!DOCTYPE html PUBLIC \"-//W3C//DTD XHTML 1.1//EN\" \"http://www.w3.org/TR/xhtml11/DTD/xhtml11.dtd\">";

struct DoctypePatch {
  bool inject = false;  // feed `keep` bytes, then EXTERNAL_DOCTYPE, then resume `skip` bytes later
  size_t keep = 0;
  size_t skip = 0;
};

// Decides from a chapter's first bytes whether it needs EXTERNAL_DOCTYPE. A start that cannot be
// decided (prolog longer than the chunk, internal subset, UTF-16) is left alone.
inline DoctypePatch findDoctypePatch(const std::string_view text) {
  constexpr std::string_view DOCTYPE = "<!DOCTYPE";
  constexpr auto NONE = std::string_view::npos;
  const auto matches = [](const std::string_view at, const std::string_view upper) {
    if (at.size() < upper.size()) return false;
    for (size_t i = 0; i < upper.size(); ++i) {
      const char c = at[i] >= 'a' && at[i] <= 'z' ? static_cast<char>(at[i] - ('a' - 'A')) : at[i];
      if (c != upper[i]) return false;
    }
    return true;
  };

  // A NUL or a BOM in the first two bytes: an ASCII DOCTYPE would break the UTF-16 document.
  for (size_t i = 0; i < std::min<size_t>(2, text.size()); ++i) {
    const auto byte = static_cast<unsigned char>(text[i]);
    if (byte == 0 || byte >= 0xFE) return {};
  }

  size_t at = 0;
  while ((at = text.find('<', at)) != NONE) {
    const std::string_view rest = text.substr(at);
    if (rest.size() < DOCTYPE.size()) return {};
    size_t end;
    if (matches(rest, "<?")) {
      end = rest.find("?>");
      if (end == NONE) return {};
      at += end + 2;
    } else if (matches(rest, "<!--")) {
      end = rest.find("-->", 4);
      if (end == NONE) return {};
      at += end + 3;
    } else if (matches(rest, DOCTYPE)) {
      end = rest.find('>');
      if (end == NONE) return {};
      for (size_t i = DOCTYPE.size(); i < end; ++i) {
        const std::string_view word = rest.substr(i, end - i);
        if (word[0] == '[' || matches(word, "PUBLIC") || matches(word, "SYSTEM")) return {};
      }
      return {true, at, end + 1};
    } else {
      return {true, at, 0};  // the root element, with no DOCTYPE before it
    }
  }
  return {};
}

// Puts EXTERNAL_DOCTYPE into the first `size` bytes of a chapter when they need it, and returns the
// new size. `buffer` must have room for EXTERNAL_DOCTYPE.size() more bytes.
inline size_t insertExternalDoctype(char* buffer, const size_t size) {
  const DoctypePatch patch = findDoctypePatch(std::string_view(buffer, size));
  if (!patch.inject) return size;
  const size_t resume = patch.keep + patch.skip;
  memmove(buffer + patch.keep + EXTERNAL_DOCTYPE.size(), buffer + resume, size - resume);
  memcpy(buffer + patch.keep, EXTERNAL_DOCTYPE.data(), EXTERNAL_DOCTYPE.size());
  return size - patch.skip + EXTERNAL_DOCTYPE.size();
}
