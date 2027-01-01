#pragma once
#include <string>
struct BookmarkStore {
  static std::string storePathForHash(const std::string& hash) { return "/.orbitink/bookmarks/epub_" + hash + ".bin"; }
};
