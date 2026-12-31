#pragma once
#include "FreeRTOS.h"
struct Semaphore {
  int count;
};
using SemaphoreHandle_t = Semaphore*;
inline SemaphoreHandle_t xSemaphoreCreateMutex() { return new Semaphore{1}; }
inline SemaphoreHandle_t xSemaphoreCreateBinary() { return new Semaphore{0}; }
inline void vSemaphoreDelete(SemaphoreHandle_t s) { delete s; }
// One thread runs these tests: what is not free now never will be, and a wait times out.
inline int xSemaphoreTake(SemaphoreHandle_t s, uint32_t) { return s->count > 0 ? (--s->count, pdTRUE) : pdFALSE; }
inline int xSemaphoreGive(SemaphoreHandle_t s) { return ++s->count, pdTRUE; }
