#pragma once
#include <cstdint>
namespace freeink {
bool epdiyBeginFlashWrite(uint32_t timeoutMs);
void epdiyEndFlashWrite();
}  // namespace freeink
