#pragma once
#include <cstddef>
namespace library {
enum class BuildPhase { Scanning, Organizing };
struct BuildProgress {
  BuildPhase phase;
  size_t books;
};
struct BuildStats {
  size_t books = 0;
};
struct BuildCallbacks {
  void* context = nullptr;
  bool (*cancelRequested)(void*) = nullptr;
  void (*progress)(void*, const BuildProgress&) = nullptr;
};
inline bool needsRefresh = false;
inline size_t invalidations = 0;
inline bool libraryIndexNeedsRefresh() { return needsRefresh; }
inline const char* libraryIndexPath() { return "/.orbitink/library.clix"; }
inline bool buildLibraryIndex(const char*, BuildStats&, bool, const BuildCallbacks*) { return false; }
inline void invalidateLibraryIndex() { ++invalidations; }
}  // namespace library
