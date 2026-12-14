#pragma once

#include <cstdint>

struct EspHostStub {
  uint32_t freeHeap = UINT32_MAX;  // a test lowers it to reach the converters' memory floor
  uint32_t getFreeHeap() const { return freeHeap; }
};

inline EspHostStub ESP;
inline void vTaskDelay(uint32_t) {}
