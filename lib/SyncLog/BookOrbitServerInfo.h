#pragma once

#include <StoragePaths.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// What the BookOrbit server said about itself the last time this device asked
// (GET /plugin/version, once per boot, on the first sync that needs it). Kept on the card so
// Diagnostics can show it offline and after a restart; nothing here talks to the network.
//
// One line in /.orbitink/server.txt, version last because BookOrbit's own default is
// "Local build" (a space):
//   utc=<seconds> route=<0|1> caps=<count> sidecar=<0|1> plugin=<X.Y.Z> version=<text>
// plugin is the KOReader plugin version the server ships, empty when it did not say; files
// written before it existed lack the field and read as empty.
namespace BookOrbitServerInfo {

inline constexpr const char* PATH = ORBITINK_EXTRA_DIR "/server.txt";
inline constexpr size_t VERSION_CAPACITY = 32;
inline constexpr size_t PLUGIN_CAPACITY = 12;  // "999.999.999"
inline constexpr size_t LINE_CAPACITY = 128;

enum class Verdict : uint8_t {
  NotChecked,      // no answer recorded yet
  NoVersionRoute,  // 404: a server older than the capability list, or not BookOrbit
  Partial,         // answers, but lacks a capability this firmware uses
  Compatible,      // answers with every capability this firmware uses
};

struct Info {
  int64_t checkedUtc = 0;  // 0 when the clock was not set at the time
  bool checked = false;
  bool hasVersionRoute = false;
  bool sidecarState = false;  // the only optional capability this firmware reads
  uint8_t capabilityCount = 0;
  char plugin[PLUGIN_CAPACITY]{};
  char version[VERSION_CAPACITY]{};
};

inline Verdict verdict(const Info& info) {
  if (!info.checked) return Verdict::NotChecked;
  if (!info.hasVersionRoute) return Verdict::NoVersionRoute;
  return info.sidecarState ? Verdict::Compatible : Verdict::Partial;
}

// Copies a server-provided version, keeping printable ASCII only and bounding its length.
inline void setVersion(Info& info, const char* text) {
  size_t length = 0;
  for (const char* p = text ? text : ""; *p != '\0' && length + 1 < VERSION_CAPACITY; ++p) {
    const unsigned char c = static_cast<unsigned char>(*p);
    if (c >= 0x20 && c < 0x7f) info.version[length++] = static_cast<char>(c);
  }
  info.version[length] = '\0';
}

// Keeps a server-provided plugin version only when it is digits and dots, else leaves it empty.
inline void setPlugin(Info& info, const char* text) {
  size_t length = 0;
  for (const char* p = text ? text : ""; *p != '\0' && *p != ' ' && *p != '\n' && *p != '\r'; ++p) {
    if (length + 1 >= PLUGIN_CAPACITY || ((*p < '0' || *p > '9') && *p != '.')) {
      length = 0;
      break;
    }
    info.plugin[length++] = *p;
  }
  info.plugin[length] = '\0';
}

// Returns the line length, or 0 when it does not fit (LINE_CAPACITY always fits).
inline size_t format(const Info& info, char* out, const size_t capacity) {
  const int length =
      snprintf(out, capacity, "utc=%lld route=%d caps=%u sidecar=%d plugin=%s version=%s\n",
               static_cast<long long>(info.checkedUtc), info.hasVersionRoute ? 1 : 0,
               static_cast<unsigned>(info.capabilityCount), info.sidecarState ? 1 : 0, info.plugin, info.version);
  if (length < 0 || static_cast<size_t>(length) >= capacity) return 0;
  return static_cast<size_t>(length);
}

namespace detail {
inline const char* field(const char* line, const char* name) {
  const char* found = strstr(line, name);
  return found ? found + strlen(name) : nullptr;
}
}  // namespace detail

// Reads a line written by format(). False, and `out` reset, when it is not that shape.
inline bool parse(const char* line, Info& out) {
  out = Info{};
  const char* utc = detail::field(line, "utc=");
  const char* route = detail::field(line, " route=");
  const char* caps = detail::field(line, " caps=");
  const char* sidecar = detail::field(line, " sidecar=");
  const char* version = detail::field(line, " version=");
  if (utc != line + 4 || !route || !caps || !sidecar || !version) return false;
  if ((*route != '0' && *route != '1') || (*sidecar != '0' && *sidecar != '1')) return false;
  out.checkedUtc = strtoll(utc, nullptr, 10);
  out.hasVersionRoute = *route == '1';
  const unsigned long count = strtoul(caps, nullptr, 10);
  out.capabilityCount = static_cast<uint8_t>(count > 255 ? 255 : count);
  out.sidecarState = *sidecar == '1';
  const char* plugin = detail::field(line, " plugin=");
  if (plugin && plugin < version) setPlugin(out, plugin);
  char trimmed[VERSION_CAPACITY]{};
  size_t length = 0;
  for (const char* p = version; *p != '\0' && *p != '\n' && *p != '\r' && length + 1 < sizeof(trimmed); ++p) {
    trimmed[length++] = *p;
  }
  setVersion(out, trimmed);
  out.checked = true;
  return true;
}

// Card access (HalStorage), main task only. load() leaves `out` unchecked when there is no file.
bool load(Info& out);
bool save(const Info& info);

}  // namespace BookOrbitServerInfo
