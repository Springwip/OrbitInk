#pragma once

#include <cstddef>
#include <cstdint>

// Battery use from the power log (power.csv, BatteryDiagnosticLog): how fast the
// battery drains while the reader is awake and while it sleeps. Each wake row followed
// by a sleep row is an awake interval (its length from uptime_ms); each sleep row
// followed by a wake row is a sleep interval (its length from the minute timestamps).
// Intervals with the charger on, an unknown level or an unset clock are skipped.
//
// Pure: fed one CSV line at a time, so the caller streams the file and nothing of it
// stays in memory. Used by the Diagnostics Center and the report (OrbitInk Next lot 3).
class PowerSummary {
 public:
  void addLine(const char* line);

  uint32_t awakeSeconds() const { return awakeMs / 1000; }
  uint32_t sleepMinutes() const { return sleepMin; }
  uint16_t wakes() const { return wakeCount; }
  // Percentage points per hour awake / per day asleep, times 10; -1 until there is
  // enough to say (an hour awake, a day asleep). A rising level reads as 0.
  int awakeTenthsPerHour() const;
  int sleepTenthsPerDay() const;

  // Minutes since 1970-01-01 for "YYYY-MM-DDTHH:MM"; -1 when malformed or empty.
  static int64_t parseMinutes(const char* text, size_t length);

 private:
  struct Row {
    bool valid = false;
    bool wake = false;
    bool charging = false;
    int soc = -1;
    uint32_t uptimeMs = 0;
    int64_t minutes = -1;
  };
  static bool parse(const char* line, Row& out);

  Row last;
  uint64_t awakeMs = 0;
  int32_t awakeDrop = 0;
  uint32_t sleepMin = 0;
  int32_t sleepDrop = 0;
  uint16_t wakeCount = 0;
};
