#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>

// One line of /.crossink/sync.log read back:
// "utc=<s> uptime_ms=<ms> <METHOD> <route> http=<code> result=<outcome>". Pure, so the
// on-device sync history and its tests share it.
struct SyncLogEntry {
  int64_t utc = 0;  // 0 or a pre-2020 value: the clock was not set yet
  uint32_t uptimeMs = 0;
  char method[8]{};
  char route[48]{};
  int http = 0;
  char result[32]{};

  bool clockKnown() const { return utc >= 1577836800; }  // 2020-01-01

  // False for a line of another shape (an older format, a cut line).
  static bool parse(const char* line, SyncLogEntry& out) {
    out = SyncLogEntry{};
    long long utc = 0;
    unsigned long uptime = 0;
    int consumed = 0;
    if (sscanf(line, "utc=%lld uptime_ms=%lu %7s %47s http=%d result=%31s%n", &utc, &uptime, out.method, out.route,
               &out.http, out.result, &consumed) != 6) {
      out = SyncLogEntry{};
      return false;
    }
    out.utc = utc;
    out.uptimeMs = static_cast<uint32_t>(uptime);
    return true;
  }

  // Parses a tail of the log, newest line first, into out[0..max). The tail is modified in
  // place (line ends become NULs) and needs room for a NUL at tail[length]. A cut first line
  // fails to parse and is skipped.
  static int parseTailNewestFirst(char* tail, const size_t length, SyncLogEntry* out, const int max) {
    int count = 0;
    char* end = tail + length;
    *end = '\0';
    while (end > tail && count < max) {
      if (*(end - 1) == '\n') *--end = '\0';
      char* lineStart = end;
      while (lineStart > tail && *(lineStart - 1) != '\n') lineStart--;
      if (*lineStart && parse(lineStart, out[count])) count++;
      end = lineStart;
    }
    return count;
  }
};
