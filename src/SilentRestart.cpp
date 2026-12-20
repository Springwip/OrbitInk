#include "SilentRestart.h"

#include <uzlib.h>

#ifdef SIMULATOR
#include <Arduino.h>
#include <SimulatorLifecycle.h>
#elif defined(ARDUINO)
#include <esp_attr.h>
#endif

#ifndef RTC_NOINIT_ATTR
#define RTC_NOINIT_ATTR  // Native tests: plain memory.
#endif

// The RTC words a silent restart leaves for the next boot. RTC_NOINIT survives
// ESP.restart() and deep sleep but not power loss, so on a cold boot they hold garbage and
// every reader checks a magic value first.
namespace {
RTC_NOINIT_ATTR uint32_t silentRebootMagic;
RTC_NOINIT_ATTR uint32_t silentRebootTarget;
RTC_NOINIT_ATTR uint32_t silentRebootPayload;
RTC_NOINIT_ATTR uint32_t silentReaderPageBuildMagic;
RTC_NOINIT_ATTR uint32_t silentReaderPageBuildBookHash;
RTC_NOINIT_ATTR uint32_t silentReaderPageBuildPackedTarget;
RTC_NOINIT_ATTR uint32_t silentReaderPageBuildFlags;
// Silent restarts since the last cold boot (Diagnostics), valid while the magic matches.
RTC_NOINIT_ATTR uint32_t silentRestartCountMagic;
RTC_NOINIT_ATTR uint32_t silentRestartCount;

constexpr uint32_t SILENT_RESTART_COUNT_MAGIC = 0x53524331;  // "SRC1"
constexpr uint32_t SILENT_REBOOT_MAGIC = 0xC1EAB007;
// Common restart flags share the target word so destination payloads stay intact.
constexpr uint32_t SILENT_REBOOT_FRONTLIGHT_VALID = 1U << 31;
constexpr uint32_t SILENT_REBOOT_FRONTLIGHT_ON = 1U << 30;
// Written in place of SILENT_REBOOT_MAGIC by wakeFromSleepSync(): the next boot is the
// power-button wake the sleep sync gave way to, not a silent restart.
constexpr uint32_t SLEEP_SYNC_WAKE_MAGIC = 0xC1EAB027;
constexpr uint32_t SILENT_READER_PAGE_BUILD_MAGIC = 0xC1EAB017;
constexpr uint32_t SILENT_READER_PAGE_BUILD_AUTO_TURN = 1U << 0;

uint32_t silentRestartBookHash(const std::string& bookPath) {
  return uzlib_crc32(bookPath.data(), static_cast<unsigned int>(bookPath.size()), 0);
}
}  // namespace

void armSilentRebootToken(const SilentRebootKind kind, const uint32_t target, const uint32_t payload,
                          const bool frontlightOn) {
  silentRebootTarget = target | SILENT_REBOOT_FRONTLIGHT_VALID;
  if (frontlightOn) silentRebootTarget |= SILENT_REBOOT_FRONTLIGHT_ON;
  silentRebootPayload = payload;
  silentRebootMagic = kind == SilentRebootKind::SleepSyncWake ? SLEEP_SYNC_WAKE_MAGIC : SILENT_REBOOT_MAGIC;
#ifdef SIMULATOR
  SimulatorLifecycle::setSilentRebootToken(silentRebootMagic, silentRebootTarget, silentRebootPayload);
#endif
}

void clearSilentRebootToken() {
  silentRebootMagic = 0;
  silentRebootTarget = 0;
  silentRebootPayload = 0;
}

bool silentRebootTokenArmed() { return silentRebootMagic == SILENT_REBOOT_MAGIC; }

SilentRebootToken takeSilentRebootToken() {
  SilentRebootToken token;
  token.isSilentReboot = silentRebootMagic == SILENT_REBOOT_MAGIC;
  token.isSleepSyncWake = silentRebootMagic == SLEEP_SYNC_WAKE_MAGIC;
  token.hasRestartFrontlight = (silentRebootTarget & SILENT_REBOOT_FRONTLIGHT_VALID) != 0;
  token.restartFrontlightOn = (silentRebootTarget & SILENT_REBOOT_FRONTLIGHT_ON) != 0;
  const uint32_t target = silentRebootTarget & ~(SILENT_REBOOT_FRONTLIGHT_VALID | SILENT_REBOOT_FRONTLIGHT_ON);
  // Validate the target too: RTC_NOINIT memory is uninitialized on cold boot.
  token.isValidTarget = target <= SILENT_REBOOT_TARGET_READER || isNetworkBootTargetValue(target);
  token.target = (token.isSilentReboot && token.isValidTarget) ? target : 0;
  token.payload = (token.isSilentReboot && token.isValidTarget) ? silentRebootPayload : 0;
  clearSilentRebootToken();
  return token;
}

#ifdef SIMULATOR
void restoreSilentRebootTokenAfterSimulatorRestart() {
  SimulatorLifecycle::restoreSilentRebootToken(silentRebootMagic, silentRebootTarget, silentRebootPayload);
}
#endif

uint32_t startSilentRestartCount(const bool coldBoot) {
  if (coldBoot || silentRestartCountMagic != SILENT_RESTART_COUNT_MAGIC) {
    silentRestartCountMagic = SILENT_RESTART_COUNT_MAGIC;
    silentRestartCount = 0;
  }
  return silentRestartCount;
}

void countSilentRestart() {
  if (silentRestartCountMagic == SILENT_RESTART_COUNT_MAGIC) ++silentRestartCount;
}

void clearSilentRestartReaderPageBuild() {
  silentReaderPageBuildMagic = 0;
  silentReaderPageBuildBookHash = 0;
  silentReaderPageBuildPackedTarget = 0;
  silentReaderPageBuildFlags = 0;
}

void armSilentRestartReaderPageBuild(const std::string& bookPath, const uint16_t spineIndex, const uint16_t targetPage,
                                     const bool autoPageTurnActive) {
  silentReaderPageBuildBookHash = silentRestartBookHash(bookPath);
  silentReaderPageBuildPackedTarget = (static_cast<uint32_t>(spineIndex) << 16) | targetPage;
  silentReaderPageBuildFlags = autoPageTurnActive ? SILENT_READER_PAGE_BUILD_AUTO_TURN : 0;
  silentReaderPageBuildMagic = SILENT_READER_PAGE_BUILD_MAGIC;
}

bool consumeSilentRestartReaderPageBuild(const std::string& bookPath, uint16_t& spineIndex, uint16_t& targetPage,
                                         bool& autoPageTurnActive) {
  const bool matches = silentReaderPageBuildMagic == SILENT_READER_PAGE_BUILD_MAGIC &&
                       silentReaderPageBuildBookHash == silentRestartBookHash(bookPath);
  const uint32_t packedTarget = silentReaderPageBuildPackedTarget;
  const uint32_t flags = silentReaderPageBuildFlags;
  clearSilentRestartReaderPageBuild();
  if (!matches) {
    autoPageTurnActive = false;
    return false;
  }

  spineIndex = static_cast<uint16_t>(packedTarget >> 16);
  targetPage = static_cast<uint16_t>(packedTarget & 0xFFFFU);
  autoPageTurnActive = (flags & SILENT_READER_PAGE_BUILD_AUTO_TURN) != 0;
  return true;
}

// The wake route a silent restart reports in the diagnostics journal and power.csv:
// these restarts are the firmware's own (memory reclaim, network boots), not wakes.
const char* silentRestartRouteName(const uint32_t target) {
  switch (target) {
    case 0:
      return "RestartHome";
    case 1:
      return "RestartReader";
    case static_cast<uint32_t>(NetworkBootTarget::OTA):
      return "RestartOTA";
    case static_cast<uint32_t>(NetworkBootTarget::OPDS):
      return "RestartOPDS";
    case static_cast<uint32_t>(NetworkBootTarget::KOREADER_SYNC):
    case static_cast<uint32_t>(NetworkBootTarget::KOREADER_AUTH):
      return "RestartKOReader";
    case static_cast<uint32_t>(NetworkBootTarget::FILE_TRANSFER):
      return "RestartTransfer";
    case static_cast<uint32_t>(NetworkBootTarget::MANAGE_FONTS):
    case static_cast<uint32_t>(NetworkBootTarget::DOWNLOAD_ASSETS):
    case static_cast<uint32_t>(NetworkBootTarget::PLUGINS):
      return "RestartDownloads";
    case static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_SYNC):
      return "RestartSync";
    case static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_DOWNLOAD):
    case static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_CATALOG):
      return "RestartCatalog";
    case static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_HOME_REFRESH):
      return "RestartHomeRefresh";
    default:
      return "Restart";
  }
}
