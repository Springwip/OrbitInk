#pragma once
#include <cstdint>
#define FREEINK_DRIVER_EPDIY 1
namespace BoardConfig {
struct Profile {
  uint16_t displayWidth = 64, displayHeight = 16;
};
inline constexpr Profile ACTIVE;
}  // namespace BoardConfig
