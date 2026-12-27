#pragma once

#include <string>

class Epub {
 public:
  static std::string cachePathForFilePath(const std::string& path, const std::string& root) { return root + path; }
};
