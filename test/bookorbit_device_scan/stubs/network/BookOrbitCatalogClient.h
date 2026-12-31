#pragma once
// The catalog detail, from a table the test fills. A book it does not hold is unavailable, so it is
// indexed where it is.
#include <cstddef>
#include <cstdint>
#include <map>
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
  static inline std::map<int64_t, BookOrbitBookDetail> details;
  static bool fetchBookDetail(const int64_t id, BookOrbitBookDetail& out, bool = false) {
    const auto found = details.find(id);
    if (found == details.end()) return false;
    out = found->second;
    return true;
  }
};
