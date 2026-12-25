#pragma once

#include <string>

namespace FsHelpers {
inline bool hasEpubExtension(const std::string& path) {
  return path.size() > 5 && path.compare(path.size() - 5, 5, ".epub") == 0;
}
}  // namespace FsHelpers
