#include "SessionSummary.h"

#include <cstdio>

namespace SessionSummary {
namespace {
Data waiting;
bool hasWaiting = false;
}  // namespace

bool worthShowing(const Data& data) { return data.seconds >= kMinimumSeconds; }

int16_t percentX10(const float percent) {
  if (!(percent > 0.0f)) return 0;
  if (percent >= 100.0f) return 1000;
  return static_cast<int16_t>(percent * 10.0f + 0.5f);
}

void formatPercent(const int16_t value, char* out, const size_t size) {
  if (value < 0) {
    snprintf(out, size, "-");
  } else if (value < 100 && value % 10 != 0) {
    snprintf(out, size, "%d.%d\xC2\xA0%%", value / 10, value % 10);
  } else {
    snprintf(out, size, "%d\xC2\xA0%%", (value + 5) / 10);
  }
}

void offer(const Data& data) {
  hasWaiting = worthShowing(data);
  if (hasWaiting) waiting = data;
}

bool pending() { return hasWaiting; }

bool take(Data& out) {
  if (!hasWaiting) return false;
  out = waiting;
  hasWaiting = false;
  return true;
}

void clear() { hasWaiting = false; }

}  // namespace SessionSummary
