#pragma once

#include <string>

namespace FsHelpers {
inline bool hasExtension(const std::string& name, const char* ext) {
  const std::string e(ext);
  return name.size() >= e.size() && name.compare(name.size() - e.size(), e.size(), e) == 0;
}
inline bool hasTxtExtension(const std::string& name) { return hasExtension(name, ".txt"); }
inline bool hasBmpExtension(const std::string& name) { return hasExtension(name, ".bmp"); }
inline bool hasJpgExtension(const std::string& name) {
  return hasExtension(name, ".jpg") || hasExtension(name, ".jpeg");
}
}  // namespace FsHelpers
