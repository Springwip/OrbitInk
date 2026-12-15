#pragma once

#include <StorageMigration.h>

// The /.orbitink/ data-folder migration in the firmware (beta.3 n° 1, lot C): lib/
// StorageMigration on the card through HalStorage on the device and through the host
// filesystem in the simulator, plus the Diagnostics journal lines.
namespace data_folders {

// Right after the card is mounted, before anything reads or writes the data folder.
// Failed means nothing was changed that the next boot cannot finish: the caller must not
// start the app (an empty /.orbitink beside the real data would hide it).
storage_migration::Report migrateAtBoot();

// Before an image is made the boot image (OTA, SD update, rescue, other-slot rollback).
// An image that predates the single data folder (no layout marker) gets the old layout
// back first; false = the old layout could not be restored, so the image must not be
// installed (this firmware keeps running on its own layout).
bool prepareForImage(bool imageKnowsDataFolder);

// After prepareForImage(false) when the image could not be made the boot image after all:
// this firmware keeps running, so its layout comes back.
void restoreAfterCancelledInstall();

// Diagnostics button: the old layout for an older firmware flashed over USB next.
storage_migration::Report prepareForUsbFlash();

const char* outcomeName(storage_migration::Outcome outcome);

}  // namespace data_folders
