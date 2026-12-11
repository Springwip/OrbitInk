// OrbitInk: weak default for the hook the board file calls after deep sleep. The vendor firmware defines it in its
// HAL to release the SD card pins it held through sleep; OrbitInk's storage layer overrides it when it holds them.
#include <driver/gpio.h>

#include "metalio_sd.h"

__attribute__((weak)) void MetalioSd_ReleaseHold(void) {
  // SDMMC 4-bit bus of the Metalio E-Ink 4 Plus (GPIO20-25).
  for (int pin = 20; pin <= 25; ++pin) gpio_hold_dis((gpio_num_t)pin);
}
