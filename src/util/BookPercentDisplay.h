#pragma once

#include <algorithm>

// The book percentage a status bar prints with `decimals` (0-2) decimals. 100 % belongs to the
// book's last page only, where the reader passes exactly 100: elsewhere rounding must not print
// it a few pages early in a long book (Matcha 3c763deb), so the value stops one step below.
inline float shownBookPercent(const float percent, const int decimals) {
  if (percent >= 100.0f) return 100.0f;
  const float step = decimals <= 0 ? 1.0f : decimals == 1 ? 0.1f : 0.01f;
  return std::max(0.0f, std::min(percent, 100.0f - step));
}
