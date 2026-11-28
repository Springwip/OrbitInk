#include "HalSpiBus.h"

#include <BoardConfig.h>
#include <Logging.h>

HalSpiBus::HalSpiBus() {
  mutex = xSemaphoreCreateRecursiveMutex();
  if (mutex == nullptr) {
    LOG_ERR("SPI", "Failed to create SPI bus mutex - bus is unusable");
  }
}

HalSpiBus& HalSpiBus::getInstance() {
  static HalSpiBus spiBus;
  return spiBus;
}

// The lock exists because SD and panel share SCK/MOSI on most boards. The EEGO A4
// wires its microSD to a dedicated SPI host, so holding the lock through a panel
// waveform (0.3-1 s) only stalls SD readers on other tasks (main loop, touch,
// dictionary). SD-vs-SD exclusion stays with HalStorage's own mutex.
static bool spiBusShared() {
#if FREEINK_DEVICE_EEGO_A4
  return !(BoardConfig::ACTIVE.board == BoardConfig::Board::EegoA4 && BoardConfig::ACTIVE.sd.separateSpi);
#else
  return true;
#endif
}

HalSpiBus::Lock::Lock() {
  if (!spiBusShared()) return;
  auto& bus = HalSpiBus::getInstance();
  if (bus.mutex == nullptr) {
    LOG_ERR("SPI", "SPI bus mutex not initialized, skipping lock");
    return;
  }
  const BaseType_t takeResult = xSemaphoreTakeRecursive(bus.mutex, portMAX_DELAY);
  if (takeResult != pdTRUE) {
    LOG_ERR("SPI", "Failed to acquire SPI bus mutex");
    return;
  }
  acquired = true;
}

HalSpiBus::Lock::~Lock() {
  if (!acquired) return;
  xSemaphoreGiveRecursive(HalSpiBus::getInstance().mutex);
}
