#pragma once
// The KOReader hash of a book: 32 hex characters derived from its path, or "" when the test
// says the file cannot be read.
#include <cstdint>
#include <cstdio>
#include <set>
#include <string>
struct KOReaderDocumentId {
  static inline std::set<std::string> unreadable;
  static inline size_t calls = 0;
  static std::string calculate(const std::string& path, uint32_t* = nullptr) {
    ++calls;
    if (unreadable.count(path)) return std::string();
    uint64_t h = 1469598103934665603ULL;
    for (const char c : path) h = (h ^ static_cast<uint8_t>(c)) * 1099511628211ULL;
    char out[33];
    std::snprintf(out, sizeof(out), "%016llx%016llx", static_cast<unsigned long long>(h),
                  static_cast<unsigned long long>(~h));
    return out;
  }
};
