#pragma once
// The match check, answered from a table the test fills: hash -> book id.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>
struct BookOrbitSyncClient {
  enum Error { OK = 0, NETWORK_ERROR };
  struct MatchQuery {
    const char* hash;
    const char* title;
    const char* authors;
  };
  static constexpr size_t LIBRARY_VERSION_SIZE = 33;
  static inline int lastHttpCode = 0;
  static inline std::map<std::string, int64_t> recognised;
  static inline std::string libraryVersion = "v1";
  static inline bool offline = false;
  static inline std::vector<std::string> asked;  // every hash sent, in order
  static Error matchCheck(const std::string&, const MatchQuery* queries, size_t count,
                          void (*visit)(const char*, int64_t, int64_t, void*), void* context, char* outVersion) {
    if (offline) return NETWORK_ERROR;
    for (size_t i = 0; i < count; ++i) {
      asked.emplace_back(queries[i].hash);
      const auto found = recognised.find(queries[i].hash);
      if (found != recognised.end()) visit(queries[i].hash, found->second, 0, context);
    }
    std::memset(outVersion, 0, LIBRARY_VERSION_SIZE);
    std::strncpy(outVersion, libraryVersion.c_str(), LIBRARY_VERSION_SIZE - 1);
    return OK;
  }
};
