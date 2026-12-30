#pragma once

#include <string>
#include <vector>

class BookMetadataCache {
 public:
  std::vector<std::string> spine;
  std::vector<std::string> toc;  // "title|href#anchor"
  void createSpineEntry(const std::string& href) { spine.push_back(href); }
  void createTocEntry(const std::string& title, const std::string& href, const std::string& anchor, int) {
    toc.push_back(title + "|" + href + "#" + anchor);
  }
};
