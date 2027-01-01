#pragma once

#include <cctype>
#include <string>
#include <string_view>

#include "HalStorage.h"

namespace FsHelpers {
inline bool checkFileExtension(const std::string& path, const char* extension) { return path.ends_with(extension); }
inline bool hasEpubExtension(const std::string& path) { return checkFileExtension(path, ".epub"); }
inline bool hasTxtExtension(const std::string& path) { return checkFileExtension(path, ".txt"); }
inline bool hasMarkdownExtension(const std::string& path) { return checkFileExtension(path, ".md"); }
// Same rules as lib/FsHelpers (FsHelpersTest covers them there).
inline bool equalsIgnoreCase(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
  }
  return true;
}
inline bool isSystemDirectoryName(std::string_view name) {
  return equalsIgnoreCase(name, "XTCache") || equalsIgnoreCase(name, "System Volume Information");
}
inline bool isFirmwareWrittenFile(std::string_view path) {
  return equalsIgnoreCase(path, "/crash_report.txt") || equalsIgnoreCase(path, "/My Clippings.txt");
}
inline bool directoryIterationFailed(const HalFile& directory) {
  return directory.allocationFailed() || directory.iterationFailed();
}
}  // namespace FsHelpers
