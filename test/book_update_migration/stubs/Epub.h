#pragma once
#include <string>

// A book of two chapters, always readable.
class Epub {
 public:
  enum class XLocationLoadMode { Skip };
  struct SpineItem {
    std::string href;
  };
  Epub(const std::string& path, const char*) : path(path) {}
  bool load(bool, bool, XLocationLoadMode) { return true; }
  int getSpineItemsCount() const { return 2; }
  SpineItem getSpineItem(const int i) const { return {"chapter" + std::to_string(i)}; }
  const std::string& getPath() const { return path; }
  void clearCache() {}

 private:
  std::string path;
};
