#pragma once

#include <cstdint>
#include <string>

// ESP.restart() with an RTC_NOINIT flag that survives the reboot, so setup()
// skips the boot splash and routes straight to a destination. Used to clear
// heap fragmentation accumulated during a wifi session.
// False means the restart was suppressed or a checked storage flush failed;
// the caller must remain usable. No destination token is armed on failure.

enum class NetworkBootTarget : uint32_t {
  OTA = 2,
  OPDS = 3,
  // 4 and 5 were the KOReader sync and sign-in, removed in 2.1.0.
  FILE_TRANSFER = 6,
  MANAGE_FONTS = 7,
  DOWNLOAD_ASSETS = 8,
  // 9 was the plugin catalog, removed in 2.1.0.
  // This fork's targets start at 32 so that upstream's next targets (10, 11, ...)
  // never take their numbers. A target only lives in RTC memory across one
  // restart, never on the SD card, so the numbers can move between versions.
  BOOKORBIT_SYNC = 32,
  // The BookOrbit sync that runs behind the sleep screen before deep sleep (see
  // enterDeepSleep()). Its payload holds the BOOKORBIT_SLEEP_SYNC_PAYLOAD_* bits.
  BOOKORBIT_SLEEP_SYNC = 33,
  // A BookOrbit catalog download, restarted into so its TLS session gets a heap that
  // browsing has not fragmented. What to fetch, and the listing to return to, wait
  // on the SD card (BookOrbitCatalogListCache::saveDownloadResume()).
  BOOKORBIT_DOWNLOAD = 34,
  // The BookOrbit catalog itself on the X3 and X4, as OPDS has its own boot: every
  // listing it loads is a TLS session that needs a 16 KB record buffer in one block,
  // which the rest of the app's heap no longer has after a few pages (issue #96).
  BOOKORBIT_CATALOG = 35,
  // The BookOrbit Home's own sync: replaces its snapshot, then restarts to Home.
  BOOKORBIT_HOME_REFRESH = 36,
  // The list of dictionaries to download.
  DOWNLOAD_DICTIONARY = 37,
  // The list of interface languages to download.
  DOWNLOAD_LANGUAGE = 38,
};

// BOOKORBIT_SYNC payload: bit 16 set means bits 0-15 carry the paragraph index of the
// position being synced. The rest of the position survives the reboot as saved progress
// on the SD card; the paragraph anchor exists only in reader RAM, so it rides here.
constexpr uint32_t BOOKORBIT_SYNC_PAYLOAD_HAS_PARAGRAPH = 1u << 16;
// Bits 17-19 carry the reader's on-screen orientation plus one (0 = no reader
// override). A per-book orientation lives in SETTINGS only while the reader is open
// and its teardown restores the global value, so without this the sync screens would
// come back from the minimal network reboot in the global orientation.
constexpr uint32_t BOOKORBIT_SYNC_PAYLOAD_ORIENTATION_SHIFT = 17u;
constexpr uint32_t BOOKORBIT_SYNC_PAYLOAD_ORIENTATION_MASK = 0x7u << BOOKORBIT_SYNC_PAYLOAD_ORIENTATION_SHIFT;
// BOOKORBIT_SYNC payload: the sync checks a book being opened from a list (Check when opening).
// It joins a saved network on its own, follows the Smart sync rules, and opens the book
// whatever happens; only a choice a person must make is shown.
constexpr uint32_t BOOKORBIT_SYNC_PAYLOAD_OPEN_CHECK = 1u << 20;
// BOOKORBIT_SLEEP_SYNC payload: Power was still held when the device went to sleep (a
// long-press sleep), so that press belongs to the sleep gesture and must be released
// before a press can wake the device out of the sync.
constexpr uint32_t BOOKORBIT_SLEEP_SYNC_PAYLOAD_POWER_HELD = 1u << 0;
// BOOKORBIT_SLEEP_SYNC payload: the sleep screen is the Quick Resume frame, which the sync
// displays again from the saved file rather than drawing it (see SleepScreenPass).
constexpr uint32_t BOOKORBIT_SLEEP_SYNC_PAYLOAD_QUICK_RESUME = 1u << 1;
// BOOKORBIT_SLEEP_SYNC payload: the Library index matched the card when the device went to
// sleep. The restart drops that knowledge, which upstream otherwise carries from sleep to
// wake (see library::ScanSleepToken), so the sleep sync hands it over to its own sleep.
constexpr uint32_t BOOKORBIT_SLEEP_SYNC_PAYLOAD_LIBRARY_CURRENT = 1u << 2;
// BOOKORBIT_HOME_REFRESH payload: the same for the Home tile's sync, whose device scan
// would otherwise rebuild a Library index that still matches the card.
constexpr uint32_t BOOKORBIT_HOME_REFRESH_PAYLOAD_LIBRARY_CURRENT = 1u << 0;

constexpr bool isNetworkBootTargetValue(const uint32_t value) {
  switch (static_cast<NetworkBootTarget>(value)) {
    case NetworkBootTarget::OTA:
    case NetworkBootTarget::OPDS:
    case NetworkBootTarget::FILE_TRANSFER:
    case NetworkBootTarget::MANAGE_FONTS:
    case NetworkBootTarget::DOWNLOAD_ASSETS:
    case NetworkBootTarget::BOOKORBIT_SYNC:
    case NetworkBootTarget::BOOKORBIT_SLEEP_SYNC:
    case NetworkBootTarget::BOOKORBIT_DOWNLOAD:
    case NetworkBootTarget::BOOKORBIT_CATALOG:
    case NetworkBootTarget::BOOKORBIT_HOME_REFRESH:
    case NetworkBootTarget::DOWNLOAD_DICTIONARY:
    case NetworkBootTarget::DOWNLOAD_LANGUAGE:
      return true;
  }
  return false;
}

static_assert(isNetworkBootTargetValue(static_cast<uint32_t>(NetworkBootTarget::OTA)) &&
                  isNetworkBootTargetValue(static_cast<uint32_t>(NetworkBootTarget::OPDS)) &&
                  isNetworkBootTargetValue(static_cast<uint32_t>(NetworkBootTarget::FILE_TRANSFER)) &&
                  isNetworkBootTargetValue(static_cast<uint32_t>(NetworkBootTarget::MANAGE_FONTS)) &&
                  isNetworkBootTargetValue(static_cast<uint32_t>(NetworkBootTarget::DOWNLOAD_ASSETS)) &&
                  isNetworkBootTargetValue(static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_SYNC)) &&
                  isNetworkBootTargetValue(static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_SLEEP_SYNC)) &&
                  isNetworkBootTargetValue(static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_DOWNLOAD)) &&
                  isNetworkBootTargetValue(static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_CATALOG)) &&
                  isNetworkBootTargetValue(static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_HOME_REFRESH)) &&
                  isNetworkBootTargetValue(static_cast<uint32_t>(NetworkBootTarget::DOWNLOAD_DICTIONARY)) &&
                  isNetworkBootTargetValue(static_cast<uint32_t>(NetworkBootTarget::DOWNLOAD_LANGUAGE)),
              "Every network boot target must pass RTC target validation");

bool silentRestart();  // home screen
// Where a home-target restart lands: Home, or a main destination the R3 navigation picked
// on a screen that has to restart to leave (the BookOrbit catalog, with Wi-Fi up).
enum class SilentLanding : uint32_t { Home = 0, Library = 1, Settings = 2, BookOrbit = 3 };
bool silentRestartToLanding(SilentLanding landing);
bool silentRestartToReader(bool cleanImageBaseOnEntry = false);  // currently-open EPUB (APP_STATE.openEpubPath)
// Reboots immediately after an activity releases exclusive raw storage.
bool restartToHomeAfterStorageHandoff();
bool silentRestartToNetwork(NetworkBootTarget target, uint32_t payload = 0);
bool silentRestartToManageFonts();

// The sleep sync (NetworkBootTarget::BOOKORBIT_SLEEP_SYNC) runs while the device looks
// asleep, so Power is its only input: the press that would wake the device.
bool sleepSyncWakeRequested();
// Abandons the sleep sync for that press and boots the way a power-button wake would.
void wakeFromSleepSync();
// Ends the sleep sync by entering the deep sleep it postponed (or waking, if Power
// was pressed meanwhile). The sleep screen is still on the panel and is left as is.
void completeSleepAfterSleepSync();

// The token a silent restart leaves in RTC memory for the next boot (SilentRestart.cpp).
// Only the restart paths and setup() in main.cpp arm or read it.
constexpr uint32_t SILENT_REBOOT_TARGET_HOME = 0;
constexpr uint32_t SILENT_REBOOT_TARGET_READER = 1;
// SILENT_REBOOT_TARGET_READER payload: rebuild the reader's clean image base on entry.
constexpr uint32_t SILENT_REBOOT_READER_CLEAN_IMAGE_BASE = 1U << 0;
// Restart: a silent restart to the target. SleepSyncWake: Power was pressed during the
// BookOrbit sleep sync, so the next boot is the power-button wake it stands for.
enum class SilentRebootKind : uint8_t { Restart, SleepSyncWake };
// What setup() learns from the token. target and payload are 0 unless the boot is a
// silent restart to a valid target.
struct SilentRebootToken {
  bool isSilentReboot = false;
  bool isSleepSyncWake = false;
  bool hasRestartFrontlight = false;
  bool restartFrontlightOn = false;
  bool isValidTarget = false;
  uint32_t target = 0;
  uint32_t payload = 0;
};
void armSilentRebootToken(SilentRebootKind kind, uint32_t target, uint32_t payload, bool frontlightOn);
void clearSilentRebootToken();
// True while a silent-restart token is armed (not a sleep-sync wake).
bool silentRebootTokenArmed();
// Reads and clears the token, so a panic later in setup() cannot loop into a silent reboot.
SilentRebootToken takeSilentRebootToken();
#ifdef SIMULATOR
void restoreSilentRebootTokenAfterSimulatorRestart();
#endif
// Silent restarts since the last cold boot (Diagnostics). startSilentRestartCount() runs
// once at boot and returns the count so far; countSilentRestart() adds one restart.
uint32_t startSilentRestartCount(bool coldBoot);
void countSilentRestart();
// The wake route a silent restart reports in the diagnostics journal and power.csv.
const char* silentRestartRouteName(uint32_t target);

void clearSilentRestartReaderPageBuild();
void armSilentRestartReaderPageBuild(const std::string& bookPath, uint16_t spineIndex, uint16_t targetPage,
                                     bool autoPageTurnActive);
bool consumeSilentRestartReaderPageBuild(const std::string& bookPath, uint16_t& spineIndex, uint16_t& targetPage,
                                         bool& autoPageTurnActive);
