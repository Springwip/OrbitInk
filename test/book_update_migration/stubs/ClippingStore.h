#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
struct ClippingStore {
  static std::string storePathForHash(const std::string& hash) { return "/.orbitink/clippings/epub_" + hash + ".bin"; }
  static bool markOrphanedChapters(const std::string&, const uint8_t*, size_t) { return true; }
};
