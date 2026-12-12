#pragma once
#include <cstdio>
#include <string>
#include <vector>

inline std::vector<std::string> assetLogs;
template <typename... Args>
inline void assetLog(const char*, const char* format, Args&&... args) {
  // Firmware's 256-byte entry includes its timestamp, level and origin prefix.
  char text[256 - (sizeof("[4294967295] [ERR] [ASSET] ") - 1)];
  // Truncation is intended, like the firmware logger: using the return value
  // tells GCC so without hiding real truncation warnings elsewhere.
  int written = 0;
  if constexpr (sizeof...(Args) == 0)
    written = std::snprintf(text, sizeof(text), "%s", format);
  else
    written = std::snprintf(text, sizeof(text), format, args...);
  if (written < 0) text[0] = '\0';
  assetLogs.emplace_back(text);
}
#define LOG_ERR(...) assetLog(__VA_ARGS__)
#define LOG_INF(...) assetLog(__VA_ARGS__)
#define LOG_DBG(...) assetLog(__VA_ARGS__)
