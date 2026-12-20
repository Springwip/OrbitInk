#pragma once
#include <string_view>

namespace FsHelpers {
inline bool endsWith(std::string_view name, std::string_view ext) {
  return name.size() >= ext.size() && name.substr(name.size() - ext.size()) == ext;
}
inline bool hasEpubExtension(std::string_view name) { return endsWith(name, ".epub"); }
inline bool hasTxtExtension(std::string_view name) { return endsWith(name, ".txt"); }
inline bool hasMarkdownExtension(std::string_view name) { return endsWith(name, ".md"); }
inline bool isRetiredBookFormat(std::string_view name) { return endsWith(name, ".xtc"); }
inline bool isReadingPath(std::string_view path) { return !path.empty() && path.front() == '/'; }
}  // namespace FsHelpers
