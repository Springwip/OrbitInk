#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>

// The book percentage a status bar prints with `decimals` (0-2) decimals. 100 % belongs to the
// book's last page only, where the reader passes exactly 100: elsewhere rounding must not print
// it a few pages early in a long book (Matcha 3c763deb), so the value stops one step below.
inline float shownBookPercent(const float percent, const int decimals) {
  if (percent >= 100.0f) return 100.0f;
  const float step = decimals <= 0 ? 1.0f : decimals == 1 ? 0.1f : 0.01f;
  return std::max(0.0f, std::min(percent, 100.0f - step));
}

// Prints a percentage as "%.*f%%" does, with `decimals` limited to 0-2, but without a float
// conversion: newlib keeps the buffers of one for the task's lifetime, and the status bar first
// prints during chapter layout, where they split the largest free block (CrossPoint 5902dbc).
inline void formatPercent(char* out, const size_t size, const float percent, const int decimals) {
  const int places = std::clamp(decimals, 0, 2);
  const int unit = places == 0 ? 1 : places == 1 ? 10 : 100;
  // Exact in double; lrint rounds halves to even, as printf does.
  const long scaled = std::lrint(static_cast<double>(std::max(percent, 0.0f)) * unit);
  if (places == 0) {
    snprintf(out, size, "%ld%%", scaled);
  } else {
    snprintf(out, size, "%ld.%0*ld%%", scaled / unit, places, scaled % unit);
  }
}
