#pragma once

#include <string>

// CREngine DOM 20260812 (newer KOReader) adds [1] to each unique body in an EPUB XPointer:
// "/body[1]/DocFragment[N]/body[1]/..." where older versions, and this firmware, write
// "/body/DocFragment[N]/body/...". Both name the same node; rewrite to the plain form the
// position code matches on. Anything else is left untouched.
inline void normalizeEpubBodies(std::string& xpath) {
  if (xpath.compare(0, 21, "/body[1]/DocFragment[") == 0) xpath.erase(5, 3);
  if (xpath.compare(0, 18, "/body/DocFragment[") != 0) return;
  const auto end = xpath.find(']');
  if (end != std::string::npos && xpath.compare(end + 1, 8, "/body[1]") == 0) xpath.erase(end + 6, 3);
}
