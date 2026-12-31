#pragma once
#include "FreeRTOS.h"
using TaskHandle_t = void*;
// The worker is created when the test says so, and never gets to run.
inline bool workerTask = false;
inline int xTaskCreatePinnedToCore(void (*)(void*), const char*, int, void*, int, TaskHandle_t* out, int) {
  if (!workerTask) return pdFALSE;
  *out = &workerTask;
  return pdPASS;
}
inline uint32_t ulTaskNotifyTake(int, uint32_t) { return 1; }
inline int xTaskNotifyGive(TaskHandle_t) { return pdPASS; }
