#pragma once
#include <string>
struct BookOrbitAnnotationStore {
  static bool rewindWatermark(const std::string&) { return true; }
};
