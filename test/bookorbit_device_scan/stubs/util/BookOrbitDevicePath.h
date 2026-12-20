#pragma once
#include <string>
namespace BookOrbitDevicePath {
inline std::string catalogDestination(const std::string& folder, const std::string& path, const std::string&,
                                      const std::string&) {
  return folder + "/" + path;
}
}  // namespace BookOrbitDevicePath
