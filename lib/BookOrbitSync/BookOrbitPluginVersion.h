#pragma once

#include <cstddef>
#include <cstdio>

/**
 * The pluginVersion field sent with every BookOrbit KOReader-plugin request.
 *
 * BookOrbit stores it per device (koreader_device_sweeps, varchar(20), the whole
 * request is refused with HTTP 400 beyond 20 characters) and shows it on its KOReader
 * settings page. It also reads it as a KOReader plugin version: a value that does not
 * start with MAJOR.MINOR.PATCH, or is below 1.4.0, is flagged "manual update
 * required" (server koreader-plugin-update.util.ts). The device identity is the
 * deviceId, never this field, so changing it creates no new device and moves no stats.
 *
 * So the value is the firmware's own MAJOR.MINOR.PATCH followed by "-orbitink", for
 * example "2.1.0-orbitink" for 2.1.0-beta.4: at most 20 characters whatever the build
 * suffix, parsable, and it tells which firmware the reader runs.
 */
namespace BookOrbitPluginVersion {

constexpr size_t kMaxLength = 20;
// Used when the firmware version does not start with three numbers (never for a release).
constexpr const char* kFallback = "2.1.0-orbitink";

// Writes the field into out (at least kMaxLength + 1 bytes). Returns out.
inline const char* format(const char* firmwareVersion, char* out, size_t capacity) {
  if (!out || capacity == 0) return out;
  unsigned long parts[3] = {};
  const char* p = firmwareVersion;
  if (p && *p == 'v') ++p;
  bool ok = p != nullptr;
  for (int i = 0; ok && i < 3; ++i) {
    if (*p < '0' || *p > '9') {
      ok = false;
      break;
    }
    unsigned long value = 0;
    int digits = 0;
    while (*p >= '0' && *p <= '9') {
      value = value * 10 + static_cast<unsigned long>(*p - '0');
      ++p;
      if (++digits > 3) ok = false;  // 999.999.999-orbitink is exactly 20 characters
    }
    parts[i] = value;
    if (i < 2) {
      if (*p != '.')
        ok = false;
      else
        ++p;
    }
  }
  const int written = ok ? snprintf(out, capacity, "%lu.%lu.%lu-orbitink", parts[0], parts[1], parts[2])
                         : snprintf(out, capacity, "%s", kFallback);
  if (written < 0 || static_cast<size_t>(written) >= capacity || static_cast<size_t>(written) > kMaxLength) {
    snprintf(out, capacity, "%s", capacity > kMaxLength ? kFallback : "");
  }
  return out;
}

}  // namespace BookOrbitPluginVersion
