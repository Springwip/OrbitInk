#pragma once
#include <cstdint>
#define FREEINK_SD_SDMMC 1
#define FREEINK_DEVICE_METALIO_EINK4 0
namespace BoardConfig {
struct SdmmcPins {
  int8_t clk = 24, cmd = 25, d0 = 20, d1 = 21, d2 = 22, d3 = 23;
  uint8_t busWidth = 4;
};
struct Profile {
  struct {
    int8_t powerEnable = -1;
    bool powerActiveHigh = true, powerCycleOnMount = true;
  } sd;
};
inline Profile ACTIVE;
inline bool isMetalioEInk4Plus() { return FREEINK_DEVICE_METALIO_EINK4_PLUS != 0; }
}  // namespace BoardConfig
