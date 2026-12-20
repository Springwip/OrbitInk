#pragma once
// T-STATS: deterministic identifiers (session ids, counter ids) so the card bytes are stable.
#include <cstdint>
uint32_t esp_random();
