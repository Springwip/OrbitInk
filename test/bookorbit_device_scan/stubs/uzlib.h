#pragma once
#include <cstdint>
inline uint32_t uzlib_crc32(const void* data, unsigned int length, uint32_t crc) {
  const auto* bytes = static_cast<const uint8_t*>(data);
  for (unsigned int i = 0; i < length; ++i) crc = crc * 31u + bytes[i];
  return crc;
}
