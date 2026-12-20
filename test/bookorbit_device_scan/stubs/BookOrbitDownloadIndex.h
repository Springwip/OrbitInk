#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>
namespace BookOrbitDownloadIndex {
inline std::map<int64_t, std::string> recorded;  // book id -> path
inline bool unreadable = false;
inline uint32_t pathHash(const std::string& path) {
  uint32_t h = 2166136261u;
  for (const char c : path) h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
  return h;
}
inline bool findPaths(const std::string* paths, size_t n, bool* claimed) {
  if (unreadable) return false;
  for (size_t i = 0; i < n; ++i) {
    claimed[i] = false;
    for (const auto& entry : recorded) claimed[i] = claimed[i] || entry.second == paths[i];
  }
  return true;
}
inline bool lookupAll(const int64_t* ids, size_t n, void (*found)(size_t, const std::string&, void*), void* context) {
  for (size_t i = 0; i < n; ++i) {
    const auto hit = recorded.find(ids[i]);
    if (hit != recorded.end()) found(i, hit->second, context);
  }
  return true;
}
struct Download {
  int64_t bookId;
  const std::string* path;
};
inline void recordAll(const Download* downloads, size_t n) {
  for (size_t i = 0; i < n; ++i) recorded[downloads[i].bookId] = *downloads[i].path;
}
}  // namespace BookOrbitDownloadIndex
