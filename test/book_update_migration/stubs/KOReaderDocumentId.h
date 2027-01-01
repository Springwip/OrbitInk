#pragma once
#include <HalStorage.h>

#include <string>

// The bytes of the fake book are its hash; failures says how many calls the card refuses.
class KOReaderDocumentId {
 public:
  static inline int failures = 0;
  static std::string calculate(const std::string& path) {
    if (failures > 0) {
      --failures;
      return {};
    }
    const auto found = fake::files.find(path);
    if (found == fake::files.end()) return {};
    return {found->second->bytes.begin(), found->second->bytes.end()};
  }
};
