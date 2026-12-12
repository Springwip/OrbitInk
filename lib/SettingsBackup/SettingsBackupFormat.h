#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

// The on-card shape of a settings backup (see src/util/SettingsBackup): one folder per
// backup, /.crosspoint/backups/settings-<number>/, holding copies of the settings files and
// a `backup.txt` manifest written last, so a folder without a readable manifest is an
// interrupted backup and is ignored. Pure functions, no card access.
namespace SettingsBackupFormat {

inline constexpr const char* MANIFEST_NAME = "backup.txt";
inline constexpr const char* FOLDER_PREFIX = "settings-";
inline constexpr size_t VERSION_CAPACITY = 32;

enum class Reason : uint8_t { Manual, Update, Restore };

inline const char* reasonName(const Reason reason) {
  switch (reason) {
    case Reason::Manual:
      return "manual";
    case Reason::Update:
      return "update";
    case Reason::Restore:
      return "restore";
  }
  return "manual";
}

inline bool reasonFromName(const char* name, Reason& out) {
  for (const Reason reason : {Reason::Manual, Reason::Update, Reason::Restore}) {
    if (strcmp(name, reasonName(reason)) == 0) {
      out = reason;
      return true;
    }
  }
  return false;
}

struct Manifest {
  char version[VERSION_CAPACITY]{};  // firmware that wrote the backup
  int64_t utc = 0;                   // 0 when the clock was not set
  Reason reason = Reason::Manual;
  uint8_t files = 0;  // settings files copied
};

// Returns the text length, or 0 when it does not fit.
inline size_t format(const Manifest& manifest, char* out, const size_t capacity) {
  const int length = snprintf(out, capacity, "version=%s\nutc=%lld\nreason=%s\nfiles=%u\n", manifest.version,
                              static_cast<long long>(manifest.utc), reasonName(manifest.reason),
                              static_cast<unsigned>(manifest.files));
  if (length < 0 || static_cast<size_t>(length) >= capacity) return 0;
  return static_cast<size_t>(length);
}

namespace detail {
// Copies the value of `key=` at the start of a line into out (bounded, printable ASCII).
inline bool value(const char* text, const char* key, char* out, const size_t capacity) {
  const size_t keyLength = strlen(key);
  for (const char* line = text; line && *line;) {
    if (strncmp(line, key, keyLength) == 0 && line[keyLength] == '=') {
      size_t length = 0;
      for (const char* p = line + keyLength + 1; *p && *p != '\n' && *p != '\r'; ++p) {
        const unsigned char c = static_cast<unsigned char>(*p);
        if (c >= 0x20 && c < 0x7f && length + 1 < capacity) out[length++] = static_cast<char>(c);
      }
      out[length] = '\0';
      return true;
    }
    line = strchr(line, '\n');
    if (line) ++line;
  }
  return false;
}
}  // namespace detail

inline bool parse(const char* text, Manifest& out) {
  out = Manifest{};
  char utc[24];
  char reason[16];
  char files[8];
  if (!detail::value(text, "version", out.version, sizeof(out.version)) ||
      !detail::value(text, "utc", utc, sizeof(utc)) || !detail::value(text, "reason", reason, sizeof(reason)) ||
      !detail::value(text, "files", files, sizeof(files)) || !reasonFromName(reason, out.reason)) {
    out = Manifest{};
    return false;
  }
  out.utc = strtoll(utc, nullptr, 10);
  const unsigned long count = strtoul(files, nullptr, 10);
  out.files = static_cast<uint8_t>(count > 255 ? 255 : count);
  return true;
}

// "settings-12" -> 12. False for any other name.
inline bool folderNumber(const char* name, unsigned& out) {
  const size_t prefix = strlen(FOLDER_PREFIX);
  if (strncmp(name, FOLDER_PREFIX, prefix) != 0 || name[prefix] == '\0') return false;
  unsigned value = 0;
  for (const char* p = name + prefix; *p; ++p) {
    if (*p < '0' || *p > '9' || value > 99999) return false;
    value = value * 10 + static_cast<unsigned>(*p - '0');
  }
  out = value;
  return true;
}

}  // namespace SettingsBackupFormat
