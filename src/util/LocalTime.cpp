#include "LocalTime.h"

#include <Arduino.h>
#include <ClockZone.h>
#include <Logging.h>

#include "CrossPointSettings.h"

namespace LocalTime {
namespace {

// Before this the system clock has not been set (no RTC time, no network time yet).
constexpr time_t PLAUSIBLE_UTC = 1704067200;  // 2024-01-01
constexpr unsigned long REFRESH_MS = 30UL * 1000UL;
unsigned long lastRefreshMs = 0;

}  // namespace

void refresh() {
  lastRefreshMs = millis();
  if (SETTINGS.clockTimeZone == clockzone::MANUAL) return;
  const time_t now = time(nullptr);
  if (now < PLAUSIBLE_UTC) return;
  const uint8_t offsetQ = clockzone::offsetQAt(SETTINGS.clockTimeZone, SETTINGS.clockUtcOffsetQ, now);
  if (offsetQ == SETTINGS.clockUtcOffsetQ) return;
  LOG_INF("CLK", "Time zone %u: UTC offset now %+d min", static_cast<unsigned>(SETTINGS.clockTimeZone),
          (static_cast<int>(offsetQ) - 48) * 15);
  SETTINGS.clockUtcOffsetQ = offsetQ;
}

void serviceLoop() {
  if (millis() - lastRefreshMs >= REFRESH_MS) refresh();
}

uint8_t offsetQAt(const time_t utcSeconds) {
  if (utcSeconds < PLAUSIBLE_UTC) return SETTINGS.clockUtcOffsetQ;
  return clockzone::offsetQAt(SETTINGS.clockTimeZone, SETTINGS.clockUtcOffsetQ, static_cast<int64_t>(utcSeconds));
}

time_t offsetSecondsAt(const time_t utcSeconds) {
  return static_cast<time_t>(static_cast<int>(offsetQAt(utcSeconds)) - 48) * 15 * 60;
}

}  // namespace LocalTime
