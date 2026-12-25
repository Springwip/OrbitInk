#pragma once

#include <cstddef>
#include <cstdio>

/**
 * The pluginVersion field sent with every BookOrbit KOReader-plugin request.
 *
 * BookOrbit stores it per device (koreader_device_sweeps, varchar(20), the whole
 * request is refused with HTTP 400 beyond 20 characters) and shows it on its KOReader
 * settings page. It also reads it as a KOReader plugin version, from its leading
 * MAJOR.MINOR.PATCH only: below the server's own plugin version the device is shown
 * "update available", below 1.4.0 "manual update required", and a value without the
 * three numbers is flagged too (server koreader-plugin-update.util.ts). The device
 * identity is the deviceId, never this field, so changing it creates no new device and
 * moves no stats.
 *
 * So the value starts with the plugin version the server ships (GET /plugin/version,
 * remembered on the card), and the firmware's own MAJOR.MINOR.PATCH follows after "-oi.",
 * for example "2.7.0-oi.1.0.0": the server shows the reader as up to date and the page
 * still tells which firmware it runs. Too long for 20 characters, the firmware part
 * becomes "-orbitink".
 */
namespace BookOrbitPluginVersion {

constexpr size_t kMaxLength = 20;
// The server's plugin version when this was written, used until the server has answered.
constexpr const char* kPluginFallback = "2.7.0";
constexpr size_t kCoreCapacity = 12;  // "999.999.999" and its terminator

// Copies the leading MAJOR.MINOR.PATCH of version (an optional 'v' first, at most three
// digits each) into out. False, and out empty, when version does not start with one.
inline bool readCore(const char* version, char* out, size_t capacity) {
  if (!out || capacity == 0) return false;
  out[0] = '\0';
  unsigned long parts[3] = {};
  const char* p = version;
  if (p && *p == 'v') ++p;
  if (!p) return false;
  for (int i = 0; i < 3; ++i) {
    if (*p < '0' || *p > '9') return false;
    unsigned long value = 0;
    int digits = 0;
    while (*p >= '0' && *p <= '9') {
      value = value * 10 + static_cast<unsigned long>(*p - '0');
      ++p;
      if (++digits > 3) return false;
    }
    parts[i] = value;
    if (i < 2) {
      if (*p != '.') return false;
      ++p;
    }
  }
  const int written = snprintf(out, capacity, "%lu.%lu.%lu", parts[0], parts[1], parts[2]);
  if (written < 0 || static_cast<size_t>(written) >= capacity) {
    out[0] = '\0';
    return false;
  }
  return true;
}

// Writes the field into out (at least kMaxLength + 1 bytes) from the server's plugin
// version (null or unusable: kPluginFallback) and the firmware version. Returns out.
inline const char* format(const char* pluginVersion, const char* firmwareVersion, char* out, size_t capacity) {
  if (!out || capacity == 0) return out;
  char plugin[kCoreCapacity];
  char firmware[kCoreCapacity];
  if (!readCore(pluginVersion, plugin, sizeof(plugin))) readCore(kPluginFallback, plugin, sizeof(plugin));
  int written = readCore(firmwareVersion, firmware, sizeof(firmware))
                    ? snprintf(out, capacity, "%s-oi.%s", plugin, firmware)
                    : -1;
  if (written < 0 || static_cast<size_t>(written) >= capacity || static_cast<size_t>(written) > kMaxLength) {
    written = snprintf(out, capacity, "%s-orbitink", plugin);
  }
  if (written < 0 || static_cast<size_t>(written) >= capacity || static_cast<size_t>(written) > kMaxLength) {
    out[0] = '\0';
  }
  return out;
}

}  // namespace BookOrbitPluginVersion
