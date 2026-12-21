#pragma once
// Host stub for lib/Logging/Logging.h: keeps the last messages for the assertions.
#include <cstdio>
#include <string>
#include <vector>

inline std::vector<std::string> flashLogs;
template <typename... Args>
inline void flashLog(const char*, const char* format, Args... args) {
  char text[256];
  int written = 0;
  if constexpr (sizeof...(Args) == 0)
    written = std::snprintf(text, sizeof(text), "%s", format);
  else
    written = std::snprintf(text, sizeof(text), format, args...);
  if (written < 0) text[0] = '\0';
  flashLogs.emplace_back(text);
}
#define LOG_ERR(...) flashLog(__VA_ARGS__)
#define LOG_INF(...) flashLog(__VA_ARGS__)
#define LOG_DBG(...) flashLog(__VA_ARGS__)
