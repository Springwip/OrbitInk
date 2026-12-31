#pragma once
#include <freertos/FreeRTOS.h>
// No queue: the SDK's touch task does not start, and update() polls the panel itself.
struct StaticQueue_t {};
constexpr int pdPASS = 1;
inline void* xQueueCreate(int, int) { return nullptr; }
inline void* xQueueCreateStatic(unsigned, unsigned, unsigned char*, StaticQueue_t*) { return nullptr; }
inline int xQueueSend(void*, const void*, int) { return 0; }
inline int xQueueReceive(void*, void*, int) { return 0; }
inline void xQueueReset(void*) {}
inline void vQueueDelete(void*) {}
