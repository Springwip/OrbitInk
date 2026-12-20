#pragma once

#include <StoragePaths.h>

#include <cstdint>

// Deep sleep and the BookOrbit sleep sync, moved from main.cpp. enterDeepSleep() is
// declared in GlobalActions.h; sleepSyncWakeRequested(), wakeFromSleepSync() and
// completeSleepAfterSleepSync() in SilentRestart.h.

// The frame Quick Resume shows again on wake.
constexpr char SLEEP_FRAME_FILE[] = ORBITINK_DATA_DIR "/sleep_frame.bin";

// Latched while the device commits to sleeping: silent restarts are refused meanwhile.
extern bool deepSleepInProgress;
// This boot runs the BookOrbit sleep sync (NetworkBootTarget::BOOKORBIT_SLEEP_SYNC).
extern bool sleepSyncBoot;

bool readWakeShortPressFromNvs();
bool readWakeKeepLatchFromNvs();
void mirrorWakeShortPressToNvs();
bool startBookOrbitSleepSync(uint32_t payload);

// Defined in main.cpp and shared with its silent restarts: flush the SD card before a
// restart or a sleep, and queue the alert shown when that fails.
bool syncStorageBeforeTransition();
void queueStorageSaveAlert();
