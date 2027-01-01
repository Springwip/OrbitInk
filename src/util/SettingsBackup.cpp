#include "SettingsBackup.h"

#include <AppVersion.h>
#include <AtomicFile.h>
#include <BookOrbitCredentialStore.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>

#include "CrossPointSettings.h"
#include "OpdsServerStore.h"
#include "TtfRenderProfileStore.h"
#include "WifiCredentialStore.h"

namespace SettingsBackup {
namespace {
using SettingsBackupFormat::Manifest;
using SettingsBackupFormat::Reason;

// The reader's preferences, not its session (state.json, recent.json) nor its data
// (statistics, highlights, caches), which a settings restore must not roll back.
// Credentials are copied as they are stored (obfuscated), beside the originals.
constexpr size_t FILE_COUNT = 6;

const char* settingsFiles(const size_t index) {
  switch (index) {
    case 0:
      return CrossPointSettings::getFilePath();
    case 1:
      return TtfRenderProfileStore::getFilePath();
    case 2:
      return WifiCredentialStore::getFilePath();
    case 3:
      return OpdsServerStore::getFilePath();
    case 4:
      // The KOReader account of versions before 2.1.0: kept, never read.
      return ORBITINK_DATA_DIR "/koreader.json";
    case 5:
      return BookOrbitCredentialStore::getFilePath();
    default:
      return nullptr;
  }
}

const char* baseName(const char* path) {
  const char* slash = strrchr(path, '/');
  return slash ? slash + 1 : path;
}

void folderPath(const unsigned number, char* out, const size_t capacity) {
  snprintf(out, capacity, "%s/%s%u", ROOT, SettingsBackupFormat::FOLDER_PREFIX, number);
}

constexpr size_t COPY_CHUNK = 1024;

bool copyFile(const char* from, const char* to, uint8_t* buffer) {
  HalFile in = Storage.open(from, O_RDONLY);
  if (!in) {
    LOG_ERR("SETBAK", "Cannot read %s", from);
    return false;
  }
  HalFile out = Storage.open(to, O_WRONLY | O_CREAT | O_TRUNC);
  if (!out) {
    in.close();
    LOG_ERR("SETBAK", "Cannot write %s", to);
    return false;
  }
  bool ok = true;
  while (ok) {
    const int read = in.read(buffer, COPY_CHUNK);
    if (read < 0) ok = false;
    if (read <= 0) break;
    ok = out.write(buffer, static_cast<size_t>(read)) == static_cast<size_t>(read);
  }
  ok = ok && out.sync();
  const bool closed = out.close();
  in.close();
  if (!ok || !closed) LOG_ERR("SETBAK", "Incomplete copy %s -> %s", from, to);
  return ok && closed;
}

// Highest backup number on the card (complete or not), 0 when none.
unsigned highestNumber() {
  unsigned highest = 0;
  HalFile dir = Storage.open(ROOT);
  if (!dir || !dir.isDirectory()) return 0;
  HalFile entry;
  char name[48];
  while ((entry = dir.openNextFile())) {
    unsigned number = 0;
    if (entry.isDirectory() && entry.getName(name, sizeof(name)) && SettingsBackupFormat::folderNumber(name, number)) {
      highest = std::max(highest, number);
    }
    entry.close();
  }
  dir.close();
  return highest;
}

bool readManifest(const unsigned number, Manifest& out) {
  char path[96];
  folderPath(number, path, sizeof(path));
  strncat(path, "/", sizeof(path) - strlen(path) - 1);
  strncat(path, SettingsBackupFormat::MANIFEST_NAME, sizeof(path) - strlen(path) - 1);
  HalFile file = Storage.open(path, O_RDONLY);
  if (!file) return false;
  char text[192]{};
  const int read = file.read(text, sizeof(text) - 1);
  file.close();
  if (read <= 0) return false;
  text[read] = '\0';
  return SettingsBackupFormat::parse(text, out);
}

bool writeManifest(const char* folder, const Manifest& manifest) {
  char text[192];
  const size_t length = SettingsBackupFormat::format(manifest, text, sizeof(text));
  char path[128];
  snprintf(path, sizeof(path), "%s/%s", folder, SettingsBackupFormat::MANIFEST_NAME);
  HalFile file = Storage.open(path, O_WRONLY | O_CREAT | O_TRUNC);
  const bool written = file && length > 0 && file.write(text, length) == length && file.sync();
  return file && file.close() && written;
}

// `spared`: a backup about to be restored, which the one made just before must not push out.
void prune(const unsigned spared) {
  Entry entries[KEEP + 4];
  // list() returns complete backups, newest first: those past KEEP go.
  const int count = list(entries, KEEP + 4);
  for (int i = KEEP; i < count; ++i) {
    if (entries[i].number == spared) continue;
    char path[96];
    folderPath(entries[i].number, path, sizeof(path));
    if (!Storage.removeDir(path)) LOG_ERR("SETBAK", "Cannot remove old backup %s", path);
  }
}

const atomic_file::Operations FILE_OPS{
    nullptr,
    [](void*, const char* path) { return Storage.exists(path); },
    [](void*, const char* path) { return Storage.remove(path); },
    [](void*, const char* from, const char* to) { return Storage.rename(from, to); },
};

bool createSparing(const Reason reason, const unsigned spared) {
  auto buffer = makeUniqueNoThrow<uint8_t[]>(COPY_CHUNK);
  if (!buffer) {
    LOG_ERR("SETBAK", "No memory for a settings backup");
    return false;
  }
  const unsigned number = highestNumber() + 1;
  char folder[96];
  folderPath(number, folder, sizeof(folder));
  if (!Storage.ensureDirectoryExists(ROOT) || !Storage.ensureDirectoryExists(folder)) {
    LOG_ERR("SETBAK", "Cannot create %s", folder);
    return false;
  }
  Manifest manifest;
  snprintf(manifest.version, sizeof(manifest.version), "%s", AppVersion::version());
  const time_t now = time(nullptr);
  // Before 2020 the clock was never set: say so rather than show 1970.
  manifest.utc = now > 1577836800 ? static_cast<int64_t>(now) : 0;
  manifest.reason = reason;
  for (size_t i = 0; i < FILE_COUNT; ++i) {
    const char* source = settingsFiles(i);
    if (!source || !Storage.exists(source)) continue;
    char target[128];
    snprintf(target, sizeof(target), "%s/%s", folder, baseName(source));
    if (!copyFile(source, target, buffer.get())) {
      Storage.removeDir(folder);
      return false;
    }
    manifest.files++;
  }
  if (manifest.files == 0) {
    LOG_INF("SETBAK", "No settings files to back up");
    Storage.removeDir(folder);
    return false;
  }
  if (!writeManifest(folder, manifest)) {
    LOG_ERR("SETBAK", "Cannot write the backup manifest");
    Storage.removeDir(folder);
    return false;
  }
  LOG_INF("SETBAK", "Settings backup %u (%s, %u files, %s)", number, SettingsBackupFormat::reasonName(reason),
          static_cast<unsigned>(manifest.files), manifest.version);
  prune(spared);
  return true;
}
}  // namespace

bool create(const Reason reason) { return createSparing(reason, 0); }

int list(Entry* out, const int capacity) {
  int count = 0;
  HalFile dir = Storage.open(ROOT);
  if (!dir || !dir.isDirectory()) return 0;
  HalFile entry;
  char name[48];
  while ((entry = dir.openNextFile())) {
    unsigned number = 0;
    const bool candidate =
        entry.isDirectory() && entry.getName(name, sizeof(name)) && SettingsBackupFormat::folderNumber(name, number);
    entry.close();
    if (!candidate) continue;
    Entry found;
    found.number = number;
    if (!readManifest(number, found.manifest)) continue;  // interrupted backup
    // Keep the `capacity` newest, sorted newest first (insertion into a short array).
    int at = count;
    while (at > 0 && out[at - 1].number < number) --at;
    if (at >= capacity) continue;
    const int last = std::min(count, capacity - 1);
    for (int i = last; i > at; --i) out[i] = out[i - 1];
    out[at] = found;
    if (count < capacity) ++count;
  }
  dir.close();
  return count;
}

bool restore(const unsigned number) {
  Manifest manifest;
  if (!readManifest(number, manifest)) {
    LOG_ERR("SETBAK", "Backup %u is not readable", number);
    return false;
  }
  // What is in place now stays restorable.
  if (!createSparing(Reason::Restore, number))
    LOG_ERR("SETBAK", "Could not save the current settings before restoring");
  auto buffer = makeUniqueNoThrow<uint8_t[]>(COPY_CHUNK);
  if (!buffer) {
    LOG_ERR("SETBAK", "No memory to restore settings");
    return false;
  }
  char folder[96];
  folderPath(number, folder, sizeof(folder));
  unsigned restored = 0;
  for (size_t i = 0; i < FILE_COUNT; ++i) {
    const char* target = settingsFiles(i);
    if (!target) continue;
    char source[128];
    snprintf(source, sizeof(source), "%s/%s", folder, baseName(target));
    if (!Storage.exists(source)) continue;  // not set when the backup was made: leave as is
    char temporary[128];
    char backup[128];
    snprintf(temporary, sizeof(temporary), "%s.tmp", target);
    snprintf(backup, sizeof(backup), "%s.bak", target);
    if (!atomic_file::recover(FILE_OPS, target, backup) || !copyFile(source, temporary, buffer.get()) ||
        !atomic_file::publish(FILE_OPS, target, temporary, backup)) {
      Storage.remove(temporary);
      LOG_ERR("SETBAK", "Cannot restore %s", target);
      return false;
    }
    restored++;
  }
  LOG_INF("SETBAK", "Restored backup %u (%u files, written by %s)", number, restored, manifest.version);
  return restored > 0;
}

}  // namespace SettingsBackup
