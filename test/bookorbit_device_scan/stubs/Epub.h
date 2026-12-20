#pragma once
#include <string>
struct Epub {
  static std::string cachePathForFilePath(const std::string& path, const std::string& dir) {
    return dir + "/epub" + path;
  }
};
