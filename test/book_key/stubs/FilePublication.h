#pragma once

#include <string>

namespace FilePublication {
inline bool recover() { return true; }
inline bool stagePath(const std::string& destination, const char* kind, std::string& staged) {
  staged = std::string("/xfer/") + kind + destination;
  return true;
}
}  // namespace FilePublication
