#pragma once

#include <algorithm>
#include <cstddef>
#include <string>

// Where the first visual line of a paragraph ends, as a byte count from `start`:
// the whole rest when it fits, else the last space that fits, else the last whole
// character that fits. Never 0. `width(text)` measures a piece of the paragraph.
//
// Only a little more than one line is ever measured: measuring the whole rest for
// each line made long paragraphs cost the square of their length.
template <typename Width>
size_t txtLineLength(const std::string& line, const size_t start, const int maxWidth, const Width& width) {
  constexpr size_t FIRST_TRY = 64;
  const size_t rest = line.size() - start;
  const auto continuation = [&](const size_t length) { return (line[start + length] & 0xC0) == 0x80; };
  const auto fits = [&](const size_t length) { return width(line.substr(start, length)) <= maxWidth; };

  size_t length = std::min(FIRST_TRY, rest);
  while (true) {
    while (length < rest && continuation(length)) length++;
    if (!fits(length)) break;
    if (length == rest) return rest;
    length = std::min(length * 2, rest);
  }

  do {
    const size_t space = line.rfind(' ', start + length - 1);
    if (space != std::string::npos && space > start) {
      length = space - start;
    } else {
      length--;
      while (length > 0 && continuation(length)) length--;
    }
  } while (length > 0 && !fits(length));

  if (length == 0) {
    length = 1;
    while (length < rest && continuation(length)) length++;
  }
  return length;
}
