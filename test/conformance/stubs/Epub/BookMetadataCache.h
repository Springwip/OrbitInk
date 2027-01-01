#pragma once

#include <string>
#include <vector>

// Records what the package parsers deliver, in order.
class BookMetadataCache {
 public:
  struct TocEntry {
    std::string title, href, anchor;
    int level;
  };
  std::vector<std::string> spine;
  std::vector<TocEntry> toc;

  void createSpineEntry(const std::string& href) { spine.push_back(href); }
  void createTocEntry(const std::string& title, const std::string& href, const std::string& anchor, const int level) {
    toc.push_back({title, href, anchor, level});
  }
};
