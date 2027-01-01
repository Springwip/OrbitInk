#pragma once

#include <SettingsBackupFormat.h>
#include <StoragePaths.h>

#include <cstddef>

// Versioned copies of the reader's settings files on the card, made before every firmware
// update (OTA and SD card) and on demand, restorable from Settings > System > Settings
// Backups. Main task only; every call is a few small file copies.
namespace SettingsBackup {

inline constexpr const char* ROOT = ORBITINK_DATA_DIR "/backups";
// Backups kept; the oldest is removed when a new one would make more.
inline constexpr int KEEP = 5;

struct Entry {
  unsigned number = 0;
  SettingsBackupFormat::Manifest manifest;
};

// Copies the settings files that exist into a new backup folder, manifest last, then
// removes the oldest backups beyond KEEP. False when nothing could be saved.
bool create(SettingsBackupFormat::Reason reason);
// Complete backups, newest first. Returns how many were written to `out`.
int list(Entry* out, int capacity);
// Saves the current files (reason Restore), then puts the backup's files back in place,
// each one atomically; that backup stays even when it was the oldest. The caller must restart right after a true
// return: the stores in RAM still hold the old values and would write them back.
bool restore(unsigned number);

}  // namespace SettingsBackup
