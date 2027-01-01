#pragma once
#include <string>
struct BookOrbitBookmarkStore {
  static bool rewindWatermark(const std::string&) { return true; }
};
