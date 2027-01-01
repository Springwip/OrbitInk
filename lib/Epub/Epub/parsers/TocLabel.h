#pragma once

#include <cstddef>
#include <string>

// A table-of-contents label is one line: source indentation and line breaks count as a
// single space, as in HTML. Expat splits text at will, so this works across calls.
inline void appendTocLabel(std::string& label, const char* text, const size_t length) {
  for (size_t i = 0; i < length; ++i) {
    const char c = text[i];
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f') {
      if (!label.empty() && label.back() != ' ') label.push_back(' ');
    } else {
      label.push_back(c);
    }
  }
}

inline void trimTocLabel(std::string& label) {
  if (!label.empty() && label.back() == ' ') label.pop_back();
}
