#pragma once
// Book metadata for RecentBooksStore: these tests use books the reader cannot open (no title).
#include <cstdint>
#include <string>

class Epub {
 public:
  enum class XLocationLoadMode : uint8_t { Immediate, Skip };
  Epub(std::string path, const std::string&) : path_(std::move(path)) {}
  bool load(bool = true, bool = false, XLocationLoadMode = XLocationLoadMode::Immediate) { return false; }
  std::string getTitle() const { return {}; }
  std::string getAuthor() const { return {}; }
  std::string getThumbBmpPath() const { return "/.orbitink/thumb.bmp"; }

 private:
  std::string path_;
};
