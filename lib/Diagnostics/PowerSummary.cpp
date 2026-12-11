#include "PowerSummary.h"

#include <cstdlib>
#include <cstring>

namespace {
// Days since 1970-01-01 of a proleptic Gregorian date (Howard Hinnant's days_from_civil).
int64_t daysFromCivil(int64_t y, const unsigned m, const unsigned d) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

bool digits(const char* text, const int count, int& out) {
  out = 0;
  for (int i = 0; i < count; ++i) {
    if (text[i] < '0' || text[i] > '9') return false;
    out = out * 10 + (text[i] - '0');
  }
  return true;
}

int ratio(const int32_t drop, const uint64_t span, const uint64_t unit) {
  if (span < unit) return -1;
  if (drop <= 0) return 0;
  return static_cast<int>((static_cast<uint64_t>(drop) * unit * 10 + span / 2) / span);
}
}  // namespace

int64_t PowerSummary::parseMinutes(const char* text, const size_t length) {
  if (length != 16 || text[4] != '-' || text[7] != '-' || text[10] != 'T' || text[13] != ':') return -1;
  int year, month, day, hour, minute;
  if (!digits(text, 4, year) || !digits(text + 5, 2, month) || !digits(text + 8, 2, day) ||
      !digits(text + 11, 2, hour) || !digits(text + 14, 2, minute))
    return -1;
  if (month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59) return -1;
  return daysFromCivil(year, month, day) * 1440 + hour * 60 + minute;
}

bool PowerSummary::parse(const char* line, Row& out) {
  // timestamp,uptime_ms,soc,mv,charging,event,...
  const char* field[6];
  size_t length[6];
  const char* p = line;
  for (int i = 0; i < 6; ++i) {
    field[i] = p;
    const char* end = p;
    while (*end && *end != ',' && *end != '\n' && *end != '\r') ++end;
    length[i] = static_cast<size_t>(end - p);
    if (i < 5 && *end != ',') return false;
    p = end + 1;
  }
  const bool wake = length[5] == 4 && strncmp(field[5], "wake", 4) == 0;
  const bool sleep = length[5] == 5 && strncmp(field[5], "sleep", 5) == 0;
  if (!wake && !sleep) return false;  // the header, charge_complete, or garbage
  out = Row{};
  out.valid = true;
  out.wake = wake;
  out.minutes = parseMinutes(field[0], length[0]);
  out.uptimeMs = static_cast<uint32_t>(strtoul(field[1], nullptr, 10));
  out.soc = length[2] > 0 ? atoi(field[2]) : -1;
  // An unknown charging state counts as charging: such an interval is not a discharge.
  out.charging = length[4] == 0 || field[4][0] != '0';
  return true;
}

void PowerSummary::addLine(const char* line) {
  Row row;
  if (!parse(line, row)) return;
  if (row.wake) ++wakeCount;
  if (last.valid && !last.charging && !row.charging && last.soc >= 0 && row.soc >= 0) {
    if (last.wake && !row.wake && row.uptimeMs >= last.uptimeMs) {
      awakeMs += row.uptimeMs - last.uptimeMs;
      awakeDrop += last.soc - row.soc;
    } else if (!last.wake && row.wake && last.minutes >= 0 && row.minutes >= last.minutes) {
      sleepMin += static_cast<uint32_t>(row.minutes - last.minutes);
      sleepDrop += last.soc - row.soc;
    }
  }
  last = row;
}

int PowerSummary::awakeTenthsPerHour() const { return ratio(awakeDrop, awakeMs, 3600000ULL); }

int PowerSummary::sleepTenthsPerDay() const { return ratio(sleepDrop, sleepMin, 1440ULL); }
