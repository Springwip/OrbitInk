#pragma once

#include <cstdint>

// Per prewarm call, never shared across fonts or pages. The caller handles
// codepoints above U+00FF separately, without folding them onto this table.
class Latin1Coverage {
 public:
  bool insert(uint8_t codepoint) {
    auto& word = words[codepoint >> 5];
    const uint32_t mask = 1u << (codepoint & 31);
    if (word & mask) return false;
    word |= mask;
    return true;
  }

 private:
  uint32_t words[8] = {};
};
