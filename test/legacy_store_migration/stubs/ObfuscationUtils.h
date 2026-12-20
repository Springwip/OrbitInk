#pragma once
// No setting of the test list is obfuscated: these only let CrossPointSettings.cpp build.
#include <cstddef>
#include <cstdint>
#include <string>

namespace obfuscation {
enum class DecodeStatus : uint8_t { EMPTY, INVALID, TOO_LONG, LEGACY, VALIDATED };
inline std::string obfuscateToBase64(const std::string& plaintext) { return plaintext; }
inline std::string deobfuscateFromBase64(const char* encoded, size_t, DecodeStatus* status) {
  if (status != nullptr) *status = DecodeStatus::VALIDATED;
  return encoded != nullptr ? encoded : "";
}
}  // namespace obfuscation
