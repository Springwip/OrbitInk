#include "SleepSequence.h"

#include <Arduino.h>
#include <BoardConfig.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalDisplay.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <HalTiltSensor.h>
#include <LibraryBuilder.h>
#include <LibraryScanSleepToken.h>
#include <Logging.h>
#include <OrbitInkHalFrontlight.h>
#include <TrustedTime.h>
#include <WallClock.h>

#include <optional>
#include <string>

#ifndef SIMULATOR
#include <nvs.h>
#endif

#include "BookOrbitCredentialStore.h"
#include "BookOrbitStatsQueue.h"
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "GlobalActions.h"
#include "GlobalInputRouter.h"
#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "WifiCredentialStore.h"
#include "activities/ActivityManager.h"
#include "activities/RenderLock.h"
#include "activities/boot_sleep/SleepActivity.h"
#include "diagnostics/Diagnostics.h"
#include "reading/ReadingStatsUtils.h"
#include "reading/StatsBackup.h"
#include "util/BatteryLevel.h"
#include "util/PowerButtonWakeWatcher.h"

// main.cpp's singletons, and the Library freshness token it keeps in RTC memory.
extern GfxRenderer renderer;
extern MappedInputManager mappedInputManager;
extern ActivityManager activityManager;
extern library::ScanSleepToken libraryScanSleepToken;

// Deep sleep and the BookOrbit sleep sync, moved unchanged from main.cpp.

// Latched true once enterDeepSleep() commits to sleeping, before it tears down
// the current activity. WiFi activities call silentRestart() in onExit() to
// clear heap fragmentation on the way out, but deep sleep is a full chip reset
// on wake and already clears the heap, so rebooting here would just power the
// device back up against the user's sleep gesture. Cleared only if a failed
// storage shutdown cancels sleep before peripheral power is cut.
bool deepSleepInProgress = false;

// The boot that runs the BookOrbit sleep sync (NetworkBootTarget::BOOKORBIT_SLEEP_SYNC).
// It must end in sleep, so it never starts another sleep sync.
bool sleepSyncBoot = false;
static PowerButtonWakeWatcher sleepSyncWakeWatcher;
// Set from BOOKORBIT_SLEEP_SYNC_PAYLOAD_QUICK_RESUME.
static bool sleepSyncAfterQuickResumeSleep = false;
// Defined after enterDeepSleep().
static void powerDownForDeepSleep(bool monochromeSleepFrame);
static bool shouldSyncBookOrbitBeforeSleep();
static void restartIntoSleepSync(bool powerHeldAtSleep, bool isQuickResumeSleep);

namespace {
constexpr uint8_t TILT_SLEEP_MAX_ATTEMPTS = 3;
constexpr uint16_t TILT_SLEEP_RETRY_DELAY_MS = 10;

void putTiltSensorToSleepForDeepSleep() {
  if (!halTiltSensor.isAvailable()) {
    return;
  }

  for (uint8_t attempt = 0; attempt < TILT_SLEEP_MAX_ATTEMPTS; ++attempt) {
    if (halTiltSensor.deepSleep()) {
      return;
    }
    delay(TILT_SLEEP_RETRY_DELAY_MS);
  }
  LOG_ERR("MAIN", "Tilt sensor did not confirm sleep before deep sleep");
}

}  // namespace

static void saveSleepFrameBuffer() {
  HalFile file;
  if (!Storage.openFileForWrite("SLP", SLEEP_FRAME_FILE, file)) return;
  file.write(renderer.getFrameBuffer(), renderer.getBufferSize());
  file.close();
}

// Wake validation runs before the SD card and its settings file are available.
// Mirror the one setting that changes its behavior while entering sleep, so a
// permitted short wake press can pass verification even after the button has
// been released during boot. The write is skipped when the value is unchanged.
constexpr char WAKE_NVS_NAMESPACE[] = "crosspoint";
constexpr char WAKE_SHORT_PRESS_KEY[] = "wakeShortPr";
// Mirrored alongside: whether the last sleep kept the battery latch engaged
// (SETTINGS.keepClockInSleep). A wake that fails verification must go back to
// sleep the same way it came, not power the board off and lose the clock.
constexpr char WAKE_KEEP_LATCH_KEY[] = "wakeKeepLatch";

bool readWakeShortPressFromNvs() {
#ifdef SIMULATOR
  return false;
#else
  nvs_handle_t handle;
  if (nvs_open(WAKE_NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK) return false;
  uint8_t value = 0;
  const esp_err_t result = nvs_get_u8(handle, WAKE_SHORT_PRESS_KEY, &value);
  nvs_close(handle);
  return result == ESP_OK && value != 0;
#endif
}

bool readWakeKeepLatchFromNvs() {
#ifdef SIMULATOR
  return false;
#else
  nvs_handle_t handle;
  if (nvs_open(WAKE_NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK) return false;
  uint8_t value = 0;
  const esp_err_t result = nvs_get_u8(handle, WAKE_KEEP_LATCH_KEY, &value);
  nvs_close(handle);
  return result == ESP_OK && value != 0;
#endif
}
void mirrorWakeShortPressToNvs() {
#ifndef SIMULATOR
  const uint8_t expected = SETTINGS.shortPowerPressWakes() ? 1 : 0;
  const uint8_t expectedKeepLatch = SETTINGS.keepClockInSleep != 0 ? 1 : 0;
  nvs_handle_t handle;
  if (nvs_open(WAKE_NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) return;
  bool dirty = false;
  uint8_t current = 0;
  const bool hasCurrent = nvs_get_u8(handle, WAKE_SHORT_PRESS_KEY, &current) == ESP_OK;
  if (!hasCurrent || current != expected) {
    nvs_set_u8(handle, WAKE_SHORT_PRESS_KEY, expected);
    dirty = true;
  }
  uint8_t currentKeepLatch = 0;
  const bool hasKeepLatch = nvs_get_u8(handle, WAKE_KEEP_LATCH_KEY, &currentKeepLatch) == ESP_OK;
  if (!hasKeepLatch || currentKeepLatch != expectedKeepLatch) {
    nvs_set_u8(handle, WAKE_KEEP_LATCH_KEY, expectedKeepLatch);
    dirty = true;
  }
  if (dirty) {
    nvs_commit(handle);
  }
  nvs_close(handle);
#endif
}

void enterDeepSleep(bool fromTimeout) {
#ifndef SIMULATOR
  gpio.stopButtonCapture();
#endif
  HalPowerManager::Lock powerLock;  // Ensure we are at normal CPU frequency for sleep preparation
  APP_STATE.lastSleepFromReader = activityManager.isReaderActivity();
  // A long-press sleep fires while Power is still down (see BOOKORBIT_SLEEP_SYNC_PAYLOAD_POWER_HELD).
  const bool powerHeldAtSleep = gpio.isPressed(HalGPIO::BTN_POWER);

  const bool isQuickResumeSleep = SETTINGS.usesQuickResumeSleep(fromTimeout);
  // Every sleep mode leaves a complete retained frame on the e-ink panel. Keep
  // it visible until the first useful reader or Home paint replaces it.
  APP_STATE.showBootScreen = false;

  // Decided before the sleep screen is drawn: the sleep sync draws it again once over,
  // and this first pass records what that second one needs (see SleepScreenPass).
  const bool syncBeforeSleep = shouldSyncBookOrbitBeforeSleep();

  // Commit to sleeping before goToSleep() runs the outgoing activity's onExit():
  // a WiFi activity would otherwise silentRestart() here and reboot instead.
  deepSleepInProgress = true;
  const bool monochromeSleepFrame = activityManager.goToSleep(fromTimeout, syncBeforeSleep);
  trustedtime::note();
  // Reader exit may already have saved this state. Save after the sleep screen
  // appears, skipping an unchanged snapshot while still retrying failed saves.
  APP_STATE.saveToFile();

  // Checkpoint the wall clock at the last possible moment: if deep sleep loses
  // timekeeping on this hardware, the wake-time restore is then only off by the
  // sleep duration instead of hours (see WallClock).
  WallClock::checkpoint();

  // Refreshes are synchronous; display.deepSleep() also finishes pending
  // display work and power-off, so an extra settle delay serves no purpose.
  if (isQuickResumeSleep) {
    saveSleepFrameBuffer();
  } else {
    if (Storage.exists(SLEEP_FRAME_FILE)) {
      // A stale Quick Resume frame must not replace the selected sleep screen during wake.
      Storage.remove(SLEEP_FRAME_FILE);
    }
  }

  if (halClock.isAvailable() && SETTINGS.shouldTrackReadingStats() && SETTINGS.autoBackupStats != 0) {
    ReadingStatsDateTime now;
    if (getCurrentLocalReadingStatsDateTime(now) && !backupGlobalStats(false)) {
      LOG_ERR("MAIN", "Automatic reading-stats backup failed before deep sleep");
    }
  }

  // With Sync on Sleep on, the sleep screen is up and the frame and files the wake needs
  // are written: the device now syncs behind that screen, then comes back to sleep
  // through completeSleepAfterSleepSync().
  if (syncBeforeSleep) {
    restartIntoSleepSync(powerHeldAtSleep, isQuickResumeSleep);
  }

  powerDownForDeepSleep(monochromeSleepFrame);
}

#ifndef SIMULATOR
// Rest given to the SD card between its last write and the power cut of deep sleep. Two A4
// field logs (December 2026) each lost a sector written in the sleep-sync boot, with no error
// reported: a card may still be storing data it has already acknowledged. 250 ms is the write
// time the SD specification allows a card, not a value measured on the A4.
constexpr unsigned long SD_REST_BEFORE_POWER_CUT_MS = 250;

// Only when the sleep cuts the card's power. Counted from the end of storage, so the
// display and touch shutdown done meanwhile is not added to it.
static void restSdCardBeforePowerCut(const unsigned long storageStoppedAt) {
  if (!HalPowerManager::sleepCutsCardPower()) return;
  const unsigned long elapsed = millis() - storageStoppedAt;
  if (elapsed < SD_REST_BEFORE_POWER_CUT_MS) delay(SD_REST_BEFORE_POWER_CUT_MS - elapsed);
}
#endif

// Everything that follows the sleep screen and the files written for it. Shared by an
// ordinary sleep and by the one the BookOrbit sleep sync postponed.
static void powerDownForDeepSleep([[maybe_unused]] const bool monochromeSleepFrame) {
  // Last chance to sample: startDeepSleep() cuts the SD rail on X3, so nothing
  // can be written again until the next wake.
  Diagnostics::recordSleep();
  std::optional<RenderLock> storageSleepLock;
  if (!RenderLock::heldByCurrentTask()) storageSleepLock.emplace();
  libraryScanSleepToken.save(!library::libraryIndexNeedsRefresh());
  // Reading events held after a refused append live in RAM: last attempt before power-down.
  if (!BookOrbitStatsQueue::flushDeferred()) BookOrbitStatsQueue::dropDeferred("deep sleep");
  // Flush and stop SDMMC before cutting rails or isolating the bus pads.
#if defined(SIMULATOR)
  const bool storageStopped = syncStorageBeforeTransition();
  if (storageStopped) Storage.shutdown();
#else
  const bool storageStopped = Storage.shutdown();
#endif
  if (!storageStopped) {
    deepSleepInProgress = false;
    sleepSyncBoot = false;  // the reader stays on: its next sleep may sync again
    APP_STATE.quickLockResumePending = false;
    APP_STATE.quickLockRestoreFrontlight = false;
    if (buttonShortcutController.isQuickLocked()) {
      buttonShortcutController.toggleQuickLock(millis(), buttonShortcutController.quickLockTrigger());
    }
#ifndef SIMULATOR
    gpio.startButtonCapture();
#endif
    queueStorageSaveAlert();
    activityManager.goHome();
    return;
  }

#ifndef SIMULATOR
  const unsigned long storageStoppedAt = millis();
#endif
  putTiltSensorToSleepForDeepSleep();
  display.deepSleep();
  mirrorWakeShortPressToNvs();
#ifndef SIMULATOR
  restSdCardBeforePowerCut(storageStoppedAt);
#endif
  LOG_DBG("MAIN", "Entering deep sleep");

  powerManager.startDeepSleep(gpio, SETTINGS.keepClockInSleep != 0);
}

// Below this, a Wi-Fi session risks browning the device out in the middle of an SD write.
constexpr uint16_t SLEEP_SYNC_MIN_BATTERY_PERCENT = 10;
// The sleep sync's wake press when a short press wakes the device: just long enough to
// debounce, as the watcher samples every 10 ms. Otherwise it takes the device's long press.
constexpr unsigned long SLEEP_SYNC_SHORT_WAKE_PRESS_MS = 20;

static bool shouldSyncBookOrbitBeforeSleep() {
  if (sleepSyncBoot) return false;
  if (!BOOKORBIT_STORE.getSyncOnSleep() || !BOOKORBIT_STORE.hasCredentials()) return false;
  const std::string& bookPath = APP_STATE.openEpubPath;
  if (bookPath.empty() || !FsHelpers::hasEpubExtension(bookPath) || !Storage.exists(bookPath.c_str())) return false;
  if (WIFI_STORE.getCredentialCount() == 0) return false;
  const uint16_t battery = powerManager.getBatteryPercentage();
  // An unknown level (a silent gauge, SDK-1-b) does not stop the sync: it reads 0 until a
  // read succeeds, which is not an empty battery.
  switch (battery_level::sleepSync(powerManager.batteryPercentageKnown(), battery, gpio.isUsbConnected(),
                                   SLEEP_SYNC_MIN_BATTERY_PERCENT)) {
    case battery_level::SleepSync::SyncUnknownLevel:
      LOG_INF("SLP", "Battery level unknown: BookOrbit sync before this sleep anyway");
      return true;
    case battery_level::SleepSync::TooLow:
      LOG_INF("SLP", "Battery at %u%%: no BookOrbit sync before this sleep", static_cast<unsigned>(battery));
      return false;
    case battery_level::SleepSync::Sync:
      return true;
  }
  return true;
}

// The sleep sync's restarts, into it and out of it as a wake, happen inside a sleep and
// behind its screen: restartWithSilentToken() refuses during a sleep and draws a popup.
// requireFlush: give up, clearing the token, when the SD card cannot be flushed first, as
// restartWithSilentToken() does.
static bool restartForSleepSync(const SilentRebootKind kind, const uint32_t target, const uint32_t payload,
                                const bool requireFlush) {
  Diagnostics::recordRestartMemory();
  Diagnostics::recordCardWrites();
  // Keep the lines that explain this restart: the journal is otherwise lost with RAM.
  DiagnosticsLog::flush();
  if (!syncStorageBeforeTransition()) {
    LOG_ERR("SLP", "SD card not flushed before the BookOrbit sleep sync restart");
    if (requireFlush) {
      clearSilentRebootToken();
      return false;
    }
  }
  armSilentRebootToken(kind, target, payload, Frontlight.isOn());
  ESP.restart();
  return true;
}

// Hands the rest of this sleep to a minimal network boot: the session that is ending
// fragmented the heap, and Wi-Fi plus TLS need what a fresh boot leaves (see
// silentRestartToNetwork()). Unlike the other network restarts it draws no popup, so
// the sleep screen stays on the panel for the whole sync. Returns only when the SD
// card could not be flushed, and the device then sleeps without the sync.
static void restartIntoSleepSync(const bool powerHeldAtSleep, const bool isQuickResumeSleep) {
  LOG_INF("SLP", "Restarting into the BookOrbit sleep sync");
  // The sleep starts now for the power journal: a wake during the sync restarts the
  // device without ever reaching powerDownForDeepSleep(), and would leave no sleep row.
  Diagnostics::recordSleep();
  // The light goes out with the sleep screen, not once the sync is over.
  Frontlight.setOn(false);
  clearSilentRestartReaderPageBuild();
  const uint32_t payload = (powerHeldAtSleep ? BOOKORBIT_SLEEP_SYNC_PAYLOAD_POWER_HELD : 0) |
                           (isQuickResumeSleep ? BOOKORBIT_SLEEP_SYNC_PAYLOAD_QUICK_RESUME : 0) |
                           (library::libraryIndexNeedsRefresh() ? 0 : BOOKORBIT_SLEEP_SYNC_PAYLOAD_LIBRARY_CURRENT);
  restartForSleepSync(SilentRebootKind::Restart, static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_SLEEP_SYNC),
                      payload, true);
}

bool startBookOrbitSleepSync(const uint32_t payload) {
  sleepSyncAfterQuickResumeSleep = (payload & BOOKORBIT_SLEEP_SYNC_PAYLOAD_QUICK_RESUME) != 0;
  // The sync leaves the books on the card alone, so a Library index that was current when
  // the device went to sleep is still current when it finishes going to sleep.
  if ((payload & BOOKORBIT_SLEEP_SYNC_PAYLOAD_LIBRARY_CURRENT) != 0) library::restoreLibraryIndexAfterSleep();
  // The wake press is the one the sleeping device would have answered: any press when
  // a short press wakes it, the long press that also unlocks Quick Lock otherwise.
  const bool shortPressWakes = SETTINGS.shortPowerPressWakes();
  const unsigned long holdMs =
      shortPressWakes ? SLEEP_SYNC_SHORT_WAKE_PRESS_MS : SETTINGS.getPowerButtonLongPressDuration();
  // Started before Wi-Fi comes up, so its small stack is not carved out of the heap the
  // TLS session needs. The sync blocks loop() inside Wi-Fi and TLS calls for seconds at a
  // time, so the button handling there cannot see a press made meanwhile: this task
  // samples it and remembers the press until the sync reaches a step it can stop at.
  if (!sleepSyncWakeWatcher.start(holdMs, (payload & BOOKORBIT_SLEEP_SYNC_PAYLOAD_POWER_HELD) != 0)) return false;
  return startGlobalBookOrbitSync(true, 0, true);
}

bool sleepSyncWakeRequested() { return sleepSyncWakeWatcher.wakeRequested(); }

void wakeFromSleepSync() {
  sleepSyncWakeWatcher.stop();
  const unsigned long pressedAt = sleepSyncWakeWatcher.requestedAtMs();
  LOG_INF("SLP",
          "Woken during the BookOrbit sleep sync %lu ms after the wake press was recognised; restarting as a "
          "power-button wake",
          pressedAt != 0 ? millis() - pressedAt : 0UL);
  clearSilentRestartReaderPageBuild();
  // A wake the user asked for: restart even if the card would not flush.
  restartForSleepSync(SilentRebootKind::SleepSyncWake, 0, 0, false);
}

// The sleep screen loses contrast while the sync runs behind it: draw it again over the
// faded one. The Quick Resume frame is the page shown before sleep, which this boot never
// drew, so it is displayed again from its file, which stays for the wake. Any other
// screen is drawn again from what the first pass recorded (see SleepScreenPass), directly
// rather than through the activity stack: the sleep sync activity calling this is still
// running.
// Returns whether the screen left on the panel is a complete black and white frame.
static bool redrawSleepScreenAfterSleepSync() {
  LOG_INF("SLP", "Drawing the sleep screen again after the BookOrbit sleep sync");
  if (sleepSyncAfterQuickResumeSleep) {
    HalFile file;
    if (!Storage.openFileForRead("SLP", SLEEP_FRAME_FILE, file)) return false;
    const size_t bufferSize = display.getBufferSize();
    const size_t bytesRead = file.read(display.getFrameBuffer(), bufferSize);
    file.close();
    if (bytesRead != bufferSize) {
      LOG_ERR("SLP", "Quick Resume frame came up short; leaving the sleep screen as is");
      return false;
    }
    renderer.displayBuffer(HalDisplay::HALF_REFRESH, true);
    return false;
  }
  SleepActivity sleepScreen(renderer, mappedInputManager, false, APP_STATE.openEpubPath, false,
                            GfxRenderer::Orientation::Portrait, SleepScreenPass::Redraw);
  sleepScreen.onEnter();
  sleepScreen.onExit();
  return sleepScreen.hasMonochromeFrame();
}

void completeSleepAfterSleepSync() {
  // A press that landed during the last step still wakes the device, and so does one
  // made while the sleep screen is drawn again.
  if (sleepSyncWakeWatcher.wakeRequested()) wakeFromSleepSync();
  const bool monochromeSleepFrame = redrawSleepScreenAfterSleepSync();
  if (sleepSyncWakeWatcher.wakeRequested()) wakeFromSleepSync();
  sleepSyncWakeWatcher.stop();

  HalPowerManager::Lock powerLock;
  deepSleepInProgress = true;
  // NTP may have just corrected the clock; the checkpoint has to hold the time the
  // device actually went to sleep at (see WallClock), and so does the trusted time.
  trustedtime::note();
  WallClock::checkpoint();
  powerDownForDeepSleep(monochromeSleepFrame);
}
