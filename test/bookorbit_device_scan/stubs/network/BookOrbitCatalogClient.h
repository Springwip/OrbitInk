#pragma once
// The catalog detail: unavailable, so recognised books are indexed where they are.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
struct BookOrbitCatalogFile {
  int64_t id = 0;
  std::string format;
  size_t sizeBytes = 0;
  std::string devicePath;
};
struct BookOrbitBookDetail {
  int64_t id = 0;
  std::string title, author;
  std::vector<BookOrbitCatalogFile> files;
};
struct BookOrbitCatalogClient {
  static bool fetchBookDetail(int64_t, BookOrbitBookDetail&, bool = false) { return false; }
};
