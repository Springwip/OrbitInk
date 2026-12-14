#pragma once

#include <cstdint>
#include <string>

// What BookOrbitHomeModel.h asks of a recent book, without the store and its JSON.
struct RecentBook {
  enum class CoverState : uint8_t { Unknown = 0, Missing = 1 };

  std::string path;
  std::string title;
  std::string author;
  std::string coverBmpPath;
  CoverState coverState = CoverState::Unknown;
};
