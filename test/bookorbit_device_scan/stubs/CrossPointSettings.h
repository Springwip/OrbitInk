#pragma once
#include <cstdint>
struct CrossPointSettings {
  uint8_t libraryUseMetadata = 1;
  const char* getEffectiveDeviceName() const { return "test"; }
};
inline CrossPointSettings settingsInstance;
#define SETTINGS settingsInstance
