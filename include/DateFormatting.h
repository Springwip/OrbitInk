#pragma once

#include <cstddef>
#include <cstdint>

// Format a known date using translated month names and the persisted date-format values.
bool formatDateParts(char* buf, size_t bufSize, uint16_t year, uint8_t month, uint8_t day, uint8_t dateFormat,
                     char numericSeparator = '/');

// Stored date-format value 9 ("by language"): day first in French ("13 déc. 2026"), month
// first otherwise. Returns the concrete format (0-8) to use; other values pass through.
uint8_t resolveDateFormat(uint8_t dateFormat);
