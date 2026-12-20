#include <Arduino.h>
#include <BitmapHelpers.h>
#include <BoardConfig.h>
#include <DiagnosticsMetrics.h>
#include <FilePublication.h>
#include <FontCacheManager.h>
#include <FontDecompressor.h>
#include <FreeInkUIGfxRenderer.h>
#include <FreeInkUIIcon.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalDisplay.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <HalScreenCalibration.h>
#include <HalStorage.h>
#include <HalSystem.h>
#include <HalTiltSensor.h>
#include <I18n.h>
#include <InflateStream.h>
#include <LibraryBuilder.h>
#include <LibraryScanSleepToken.h>
#include <Logging.h>
#include <Memory.h>
#include <OrbitInkHalFrontlight.h>
#include <SPI.h>
#include <StoragePaths.h>
#include <TrustedTime.h>
#include <UiFontPack.generated.h>
#include <WallClock.h>
#include <builtinFonts/all.h>
#include <uzlib.h>

#include <cstdlib>
#include <new>

#include "AppCapabilities.h"
#include "platform/metalio/WifiPolicy.h"
#include "sync/ProgressBookIterator.h"
#include "util/BatteryLevel.h"
#include "util/DataFolderMigration.h"
#include "util/LocalTime.h"
#include "util/PluginEvents.h"
#include "util/TouchPresence.h"

#ifdef SIMULATOR
using esp_reset_reason_t = int;
using esp_sleep_wakeup_cause_t = int;
enum : int {
  ESP_RST_UNKNOWN = 0,
  ESP_RST_POWERON,
  ESP_RST_EXT,
  ESP_RST_SW,
  ESP_RST_PANIC,
  ESP_RST_INT_WDT,
  ESP_RST_TASK_WDT,
  ESP_RST_WDT,
  ESP_RST_DEEPSLEEP,
  ESP_RST_BROWNOUT,
  ESP_RST_SDIO,
  ESP_RST_USB,
  ESP_RST_JTAG,
  ESP_RST_EFUSE,
  ESP_RST_PWR_GLITCH,
  ESP_RST_CPU_LOCKUP
};
enum : int {
  ESP_SLEEP_WAKEUP_UNDEFINED = 0,
  ESP_SLEEP_WAKEUP_ALL,
  ESP_SLEEP_WAKEUP_EXT0,
  ESP_SLEEP_WAKEUP_EXT1,
  ESP_SLEEP_WAKEUP_TIMER,
  ESP_SLEEP_WAKEUP_TOUCHPAD,
  ESP_SLEEP_WAKEUP_ULP,
  ESP_SLEEP_WAKEUP_GPIO,
  ESP_SLEEP_WAKEUP_UART,
  ESP_SLEEP_WAKEUP_WIFI,
  ESP_SLEEP_WAKEUP_COCPU,
  ESP_SLEEP_WAKEUP_COCPU_TRAP_TRIG,
  ESP_SLEEP_WAKEUP_BT
};
inline esp_reset_reason_t esp_reset_reason() { return ESP_RST_UNKNOWN; }
inline esp_sleep_wakeup_cause_t esp_sleep_get_wakeup_cause() { return ESP_SLEEP_WAKEUP_UNDEFINED; }
#else
#include <esp_heap_caps.h>
#include <esp_sleep.h>
#include <esp_system.h>
#endif

#include <algorithm>
#include <array>
#include <cstring>
#include <string>

#ifndef SIMULATOR
#include <nvs.h>
#ifndef SIMULATOR
#include <esp_rtc_time.h>
#endif
#endif

#include "AppVersion.h"
#include "BookOrbitCredentialStore.h"
#include "BookOrbitStatsQueue.h"
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "DeviceCapabilities.h"
#include "FilenameFontSystem.h"
#include "GlobalActions.h"
#include "HyphenationPackStore.h"
#include "KOReaderCredentialStore.h"
#include "MappedInputManager.h"
#include "OpdsServerStore.h"
#include "RecentBooksStore.h"
#include "SdCardFontSystem.h"
#include "SilentRestart.h"
#include "WifiCredentialStore.h"
#include "activities/Activity.h"
#include "activities/ActivityManager.h"
#include "activities/boot_sleep/ImageFolderIndex.h"
#include "activities/boot_sleep/SleepActivity.h"
#include "activities/home/BookActions.h"
#include "activities/network/BookOrbitHomeRefreshActivity.h"
#include "activities/reader/EpubReaderUtils.h"
#include "activities/reader/KOReaderSyncActivity.h"
#include "activities/reader/ReaderUtils.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "activities/reader/StatsBackup.h"
#include "activities/reader/bookorbit/BookOrbitSyncActivity.h"
#include "activities/settings/AssetDownloadActivity.h"
#include "activities/settings/BookOrbitSettingsActivity.h"
#include "activities/settings/FontDownloadActivity.h"
#include "activities/settings/KOReaderAuthActivity.h"
#include "activities/settings/KOReaderSettingsActivity.h"
#include "activities/settings/OtaUpdateActivity.h"
#include "activities/settings/SdFirmwareUpdateActivity.h"
#include "components/UITheme.h"
#include "components/icons/tablerFilledIcons.h"
#include "diagnostics/Diagnostics.h"
#include "fontIds.h"
#include "network/ServerTrust.h"
#include "network/UsbSerialFileTransfer.h"
#include "platform/UsbSerialJtagHandoff.h"
#include "util/PluginBundle.h"
#include "util/SleepTimer.h"
#ifdef SIMULATOR
#include <SimulatorLifecycle.h>

#include "simulator/SimulatorHomeKeyInput.h"
#include "simulator/SimulatorSmokeTest.h"
#endif
#include "util/BatteryDiagnosticLog.h"
#include "util/BookUpdateMigration.h"
#include "util/ButtonNavigator.h"
#include "util/ButtonShortcutController.h"
#include "util/Dictionary.h"
#include "util/DictionaryRegistry.h"
#include "util/FrontlightSchedule.h"
#include "util/PowerButtonWakeWatcher.h"
#include "util/ScreenshotUtil.h"
#include "util/SleepWakePolicy.h"

GfxRenderer renderer(display);
MappedInputManager mappedInputManager(gpio, renderer);
ActivityManager activityManager(renderer, mappedInputManager);
FontDecompressor fontDecompressor;
SdCardFontSystem sdFontSystem;
DictionaryRegistry dictionaryRegistry;
FontCacheManager fontCacheManager(renderer.getFontMap(), renderer.getSdCardFonts());
static unsigned long allowSleepAt = 0;
static ButtonShortcutController buttonShortcutController;
static unsigned long lastX4ProHomeKeyTapAt = 0;
static bool x4ProHomeKeyTapPending = false;
// A held power button can span deep-sleep wake and the first main-loop frame.
// Do not treat that wake gesture as an in-session shortcut until it has been released.
static bool powerButtonReleasedSinceWake = false;
// Wake can continue once its hold has been verified. Swallow the release that
// ends that wake gesture so it cannot become an in-session button action.
static bool wakePowerReleasePending = false;

namespace {
constexpr unsigned long X4PRO_HOME_KEY_DOUBLE_TAP_MS = 300;

struct QuickLockBadgeBackdrop {
  static constexpr int SIZE = 40;
  // A 40 px square can straddle at most six 1-bit framebuffer bytes per row.
  static constexpr size_t MAX_BYTES = 6 * SIZE;

  std::array<uint8_t, MAX_BYTES> pixels{};
  int x = 0;
  int y = 0;
  size_t size = 0;
  GfxRenderer::Orientation orientation = GfxRenderer::Portrait;
  bool valid = false;

  void save(GfxRenderer& renderer, const int savedX, const int savedY) {
    x = savedX;
    y = savedY;
    orientation = renderer.getOrientation();
    size = renderer.getRegionByteSize(x, y, SIZE, SIZE);
    valid = size > 0 && size <= pixels.size() && renderer.copyRegionToBuffer(x, y, SIZE, SIZE, pixels.data(), size);
  }

  bool restore(GfxRenderer& renderer) {
    if (!valid || renderer.getOrientation() != orientation) return false;
    valid = false;
    return renderer.copyBufferToRegion(x, y, SIZE, SIZE, pixels.data(), size);
  }
};

QuickLockBadgeBackdrop quickLockBadgeBackdrop;
}  // namespace

static void logBootHeap(const char* stage) {
  LOG_DBG("BOOTMEM", "%s: free=%u maxAlloc=%u", stage, ESP.getFreeHeap(), ESP.getMaxAllocHeap());
}

// Fonts
// Inter UI faces keep their glyph, interval and kerning tables in flash, but
// their bitmaps ship deflated (scripts/build_ui_font_pack.py, lossless) and are
// inflated into PSRAM by inflateUiFonts() before the first draw. withoutBitmap()
// runs at compile time, so the raw bitmap arrays are never linked, and the
// bitmap-less EpdFontData stays in flash until inflateUiFonts() points each
// EpdFont at a PSRAM copy that carries the inflated bitmap.
constexpr EpdFontData withoutBitmap(EpdFontData data) {
  data.bitmap = nullptr;
  return data;
}
struct UiFontPackFace {
  EpdFont* font;
  const uint8_t* deflate;
  size_t deflateBytes;
  size_t bytes;
  uint32_t hash;
  const char* name;
};
#define UI_FONT_PACK_DATA(face) constexpr EpdFontData face##Packed = withoutBitmap(face);
#define UI_FONT_PACK_FACE(font, face) \
  UiFontPackFace { &font, face##BitmapDeflate, sizeof(face##BitmapDeflate), face##BitmapBytes, face##BitmapHash, #face }

#if ORBITINK_UI_DENSITY_HIGH
// 297 ppi panel: every UI font one step up (8->11, 10->14, 12->16 pt) under the
// same font IDs, so the themes keep their roles and only the glyphs grow.
UI_FONT_PACK_DATA(inter_11_regular)
UI_FONT_PACK_DATA(inter_14_regular)
UI_FONT_PACK_DATA(inter_14_bold)
UI_FONT_PACK_DATA(inter_16_regular)
UI_FONT_PACK_DATA(inter_16_bold)
EpdFont smallFont(&inter_11_regularPacked);
EpdFontFamily smallFontFamily(&smallFont);

const EpdFont uiSymbols10Font(&ui_symbols_14);

EpdFont ui10RegularFont(&inter_14_regularPacked);
EpdFont ui10BoldFont(&inter_14_boldPacked);
EpdFontFamily ui10FontFamily(&ui10RegularFont, &ui10BoldFont, nullptr, nullptr, &uiSymbols10Font);

EpdFont ui12RegularFont(&inter_16_regularPacked);
EpdFont ui12BoldFont(&inter_16_boldPacked);
EpdFontFamily ui12FontFamily(&ui12RegularFont, &ui12BoldFont, nullptr, nullptr, &uiSymbols10Font);

EpdFont displayFont(&display_24_bold);
EpdFont titleFont(&title_18_bold);
EpdFont serifFont(&serif_24_bold);
EpdFont serifItalicFont(&serif_16_italic);
// Digits only: the big day number of the Agenda sleep screen.
EpdFont serifDigitsFont(&serif_digits_112);

const UiFontPackFace uiFontPackFaces[] = {
    UI_FONT_PACK_FACE(smallFont, inter_11_regular), UI_FONT_PACK_FACE(ui10RegularFont, inter_14_regular),
    UI_FONT_PACK_FACE(ui10BoldFont, inter_14_bold), UI_FONT_PACK_FACE(ui12RegularFont, inter_16_regular),
    UI_FONT_PACK_FACE(ui12BoldFont, inter_16_bold)};
#else
UI_FONT_PACK_DATA(inter_8_regular)
UI_FONT_PACK_DATA(inter_10_regular)
UI_FONT_PACK_DATA(inter_10_bold)
UI_FONT_PACK_DATA(inter_12_regular)
UI_FONT_PACK_DATA(inter_12_bold)
EpdFont smallFont(&inter_8_regularPacked);
EpdFontFamily smallFontFamily(&smallFont);

const EpdFont uiSymbols10Font(&ui_symbols_10);

EpdFont ui10RegularFont(&inter_10_regularPacked);
EpdFont ui10BoldFont(&inter_10_boldPacked);
EpdFontFamily ui10FontFamily(&ui10RegularFont, &ui10BoldFont, nullptr, nullptr, &uiSymbols10Font);

EpdFont ui12RegularFont(&inter_12_regularPacked);
EpdFont ui12BoldFont(&inter_12_boldPacked);
EpdFontFamily ui12FontFamily(&ui12RegularFont, &ui12BoldFont, nullptr, nullptr, &uiSymbols10Font);

EpdFont displayFont(&display_19_bold);
EpdFont titleFont(&title_14_bold);
EpdFont serifFont(&serif_19_bold);
EpdFont serifItalicFont(&serif_12_italic);
EpdFont serifDigitsFont(&serif_digits_80);

const UiFontPackFace uiFontPackFaces[] = {
    UI_FONT_PACK_FACE(smallFont, inter_8_regular), UI_FONT_PACK_FACE(ui10RegularFont, inter_10_regular),
    UI_FONT_PACK_FACE(ui10BoldFont, inter_10_bold), UI_FONT_PACK_FACE(ui12RegularFont, inter_12_regular),
    UI_FONT_PACK_FACE(ui12BoldFont, inter_12_bold)};
#endif
// Design-system roles (docs/interface-concept/design-system.md): DISPLAY is the number role
// (Inter Bold, tabular figures), TITLE the book-title role (ChareInk7 Bold); both Latin only,
// the same face for both styles.
EpdFontFamily displayFontFamily(&displayFont, &displayFont);
EpdFontFamily titleFontFamily(&titleFont, &titleFont);
// SERIF is the heading role (ChareInk7 Bold, OFL). The italic face is not a design-system
// role; it stays only until its last caller is converted. Each face fills every style.
EpdFontFamily serifFontFamily(&serifFont, &serifFont);
EpdFontFamily serifItalicFontFamily(&serifItalicFont, &serifItalicFont, &serifItalicFont, &serifItalicFont);
EpdFontFamily serifDigitsFontFamily(&serifDigitsFont, &serifDigitsFont);

uint32_t uiFontPackHash(const uint8_t* data, const size_t size) {
  uint32_t value = 2166136261u;
  for (size_t i = 0; i < size; ++i) value = (value ^ data[i]) * 16777619u;
  return value;
}

// Inflated UI faces live for the whole run (the UI always draws with them):
// one block per face holds a copy of its EpdFontData followed by the bitmap.
// PSRAM first; internal RAM only where there is no PSRAM (simulator) or as a
// last resort. A face that still cannot be inflated borrows a working face,
// so menus stay readable instead of drawing nothing.
void inflateUiFonts() {
  static bool done = false;
  if (done) return;
  done = true;
  const unsigned long started = millis();
  constexpr size_t header = (sizeof(EpdFontData) + 3u) & ~size_t(3u);
  size_t total = 0;
  const EpdFontData* working = nullptr;
  bool failed[std::size(uiFontPackFaces)] = {};
  InflateStream stream;
  for (size_t i = 0; i < std::size(uiFontPackFaces); ++i) {
    const UiFontPackFace& face = uiFontPackFaces[i];
    uint8_t* block = nullptr;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
    // Owned for the life of the firmware run; never freed.
    block = static_cast<uint8_t*>(heap_caps_malloc(header + face.bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!block) block = static_cast<uint8_t*>(heap_caps_malloc(header + face.bytes, MALLOC_CAP_DEFAULT));
#else
    block = static_cast<uint8_t*>(std::malloc(header + face.bytes));  // Owned for the whole simulator run.
#endif
    uint8_t* bitmap = block ? block + header : nullptr;
    bool ok = block != nullptr && stream.init(false);
    if (ok) {
      stream.setSource(face.deflate, face.deflateBytes);
      ok = stream.read(bitmap, face.bytes) && uiFontPackHash(bitmap, face.bytes) == face.hash;
    }
    if (!ok) {
      LOG_ERR("MAIN", "UI font %s could not be inflated", face.name);
      failed[i] = true;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
      heap_caps_free(block);
#else
      std::free(block);
#endif
      continue;
    }
    auto* data = new (block) EpdFontData(*face.font->data);
    data->bitmap = bitmap;
    face.font->data = data;
    total += header + face.bytes;
    if (!working) working = data;
  }
  for (size_t i = 0; i < std::size(uiFontPackFaces); ++i)
    if (failed[i] && working) uiFontPackFaces[i].font->data = working;
  LOG_INF("MAIN", "UI fonts inflated: %u bytes in %lu ms", static_cast<unsigned>(total), millis() - started);
}

const char* resetReasonName(const esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON:
      return "POWERON";
    case ESP_RST_EXT:
      return "EXT";
    case ESP_RST_SW:
      return "SW";
    case ESP_RST_PANIC:
      return "PANIC";
    case ESP_RST_INT_WDT:
      return "INT_WDT";
    case ESP_RST_TASK_WDT:
      return "TASK_WDT";
    case ESP_RST_WDT:
      return "WDT";
    case ESP_RST_DEEPSLEEP:
      return "DEEPSLEEP";
    case ESP_RST_BROWNOUT:
      return "BROWNOUT";
    case ESP_RST_SDIO:
      return "SDIO";
    case ESP_RST_USB:
      return "USB";
    case ESP_RST_JTAG:
      return "JTAG";
    case ESP_RST_EFUSE:
      return "EFUSE";
    case ESP_RST_PWR_GLITCH:
      return "PWR_GLITCH";
    case ESP_RST_CPU_LOCKUP:
      return "CPU_LOCKUP";
    case ESP_RST_UNKNOWN:
    default:
      return "UNKNOWN";
  }
}

const char* wakeupCauseName(const esp_sleep_wakeup_cause_t cause) {
  switch (cause) {
    case ESP_SLEEP_WAKEUP_UNDEFINED:
      return "UNDEFINED";
    case ESP_SLEEP_WAKEUP_ALL:
      return "ALL";
    case ESP_SLEEP_WAKEUP_EXT0:
      return "EXT0";
    case ESP_SLEEP_WAKEUP_EXT1:
      return "EXT1";
    case ESP_SLEEP_WAKEUP_TIMER:
      return "TIMER";
    case ESP_SLEEP_WAKEUP_TOUCHPAD:
      return "TOUCHPAD";
    case ESP_SLEEP_WAKEUP_ULP:
      return "ULP";
    case ESP_SLEEP_WAKEUP_GPIO:
      return "GPIO";
    case ESP_SLEEP_WAKEUP_UART:
      return "UART";
    case ESP_SLEEP_WAKEUP_WIFI:
      return "WIFI";
    case ESP_SLEEP_WAKEUP_COCPU:
      return "COCPU";
    case ESP_SLEEP_WAKEUP_COCPU_TRAP_TRIG:
      return "COCPU_TRAP";
    case ESP_SLEEP_WAKEUP_BT:
      return "BT";
    default:
      return "UNKNOWN";
  }
}

const char* wakeupRouteName(const HalGPIO::WakeupReason reason) {
  switch (reason) {
    case HalGPIO::WakeupReason::PowerButton:
      return "PowerButton";
    case HalGPIO::WakeupReason::AfterFlash:
      return "AfterFlash";
    case HalGPIO::WakeupReason::AfterUSBPower:
      return "AfterUSBPower";
    case HalGPIO::WakeupReason::Other:
    default:
      return "Other";
  }
}

// The wake route a silent restart reports in the diagnostics journal and power.csv:
// these restarts are the firmware's own (memory reclaim, network boots), not wakes.
static const char* silentRestartRouteName(const uint32_t target) {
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

void logMemoryStats(const char* phase) {
#if defined(BOARD_HAS_PSRAM)
  LOG_INF("MEM", "%s: heap free=%u total=%u min=%u maxAlloc=%u psram free=%u total=%u min=%u maxAlloc=%u", phase,
          ESP.getFreeHeap(), ESP.getHeapSize(), ESP.getMinFreeHeap(), ESP.getMaxAllocHeap(), ESP.getFreePsram(),
          ESP.getPsramSize(), ESP.getMinFreePsram(), ESP.getMaxAllocPsram());
#else
  LOG_INF("MEM", "%s: heap free=%u total=%u min=%u maxAlloc=%u", phase, ESP.getFreeHeap(), ESP.getHeapSize(),
          ESP.getMinFreeHeap(), ESP.getMaxAllocHeap());
#endif
}

// Retain only a successfully reconciled Library across real deep-sleep wakes and
// across this firmware's own silent restarts (network boots, heap-defrag and
// page-build restarts), which would otherwise rescan the whole card on the next
// Library visit. Consume the pair on every boot, including resets that preserve
// RTC memory.
RTC_NOINIT_ATTR library::ScanSleepToken libraryScanSleepToken;

// Definitions for SilentRestart.h. RTC_NOINIT survives ESP.restart() but not power loss.
RTC_NOINIT_ATTR uint32_t silentRebootMagic;
RTC_NOINIT_ATTR uint32_t silentRebootTarget;
RTC_NOINIT_ATTR uint32_t silentRebootPayload;
RTC_NOINIT_ATTR uint32_t silentReaderPageBuildMagic;
RTC_NOINIT_ATTR uint32_t silentReaderPageBuildBookHash;
RTC_NOINIT_ATTR uint32_t silentReaderPageBuildPackedTarget;
RTC_NOINIT_ATTR uint32_t silentReaderPageBuildFlags;
// Silent restarts since the last cold boot (Diagnostics), valid while the magic matches.
static constexpr uint32_t SILENT_RESTART_COUNT_MAGIC = 0x53524331;  // "SRC1"
RTC_NOINIT_ATTR uint32_t silentRestartCountMagic;
RTC_NOINIT_ATTR uint32_t silentRestartCount;

#ifndef SIMULATOR
// Counts every allocation the heap refuses, whoever asked. Runs in the failing caller's
// context: one atomic add, no log, no allocation.
static void countFailedAllocation(const size_t size, const uint32_t caps, const char*) {
  metrics::noteAllocFailure(size, caps);
}
#endif

// Diagnostics counters that start at boot: heap refusals from now on, and the silent
// restarts since the last power-on. RTC memory is garbage after a power-on, so the count
// restarts there; it survives software restarts and deep sleep.
static void startDiagnosticsCounters(const esp_reset_reason_t resetReason) {
#ifndef SIMULATOR
  heap_caps_register_failed_alloc_callback(countFailedAllocation);
#endif
  if (resetReason == ESP_RST_POWERON || silentRestartCountMagic != SILENT_RESTART_COUNT_MAGIC) {
    silentRestartCountMagic = SILENT_RESTART_COUNT_MAGIC;
    silentRestartCount = 0;
  }
  metrics::add(metrics::Counter::SilentRestarts, silentRestartCount);
}
constexpr uint32_t SILENT_REBOOT_MAGIC = 0xC1EAB007;
constexpr uint32_t SILENT_REBOOT_TARGET_HOME = 0;
constexpr uint32_t SILENT_REBOOT_TARGET_READER = 1;
// Common restart flags share the target word so destination payloads stay intact.
constexpr uint32_t SILENT_REBOOT_FRONTLIGHT_VALID = 1U << 31;
constexpr uint32_t SILENT_REBOOT_FRONTLIGHT_ON = 1U << 30;
constexpr uint32_t SILENT_REBOOT_READER_CLEAN_IMAGE_BASE = 1U << 0;
// Written in place of SILENT_REBOOT_MAGIC by wakeFromSleepSync(): the next boot is the
// power-button wake the sleep sync gave way to, not a silent restart.
constexpr uint32_t SLEEP_SYNC_WAKE_MAGIC = 0xC1EAB027;
constexpr uint32_t SILENT_READER_PAGE_BUILD_MAGIC = 0xC1EAB017;
constexpr uint32_t SILENT_READER_PAGE_BUILD_AUTO_TURN = 1U << 0;
constexpr uint32_t NETWORK_RENDER_TASK_STACK_BYTES = 8192;
// FreeType's anti-aliased rasterizer reserves a 16 KiB scratch pool on its
// caller's stack. Scalable fonts are S3-only, so leave C3's constrained reader
// stack unchanged and give S3 reader renders room for their normal call frames.
constexpr uint32_t READER_RENDER_TASK_STACK_BYTES = FREEINK_MCU_S3 ? 24576 : 16384;

// How the device is coming back to life, resolved once at boot. Both resume
// flows suppress the splash and leave the panel holding its pre-boot frame; a
// plain boot shows the splash. See setup() for the resolution.
using BootResume = SleepWakePolicy::Resume;

// Latched true once enterDeepSleep() commits to sleeping, before it tears down
// the current activity. WiFi activities call silentRestart() in onExit() to
// clear heap fragmentation on the way out, but deep sleep is a full chip reset
// on wake and already clears the heap, so rebooting here would just power the
// device back up against the user's sleep gesture. Cleared only if a failed
// storage shutdown cancels sleep before peripheral power is cut.
static bool deepSleepInProgress = false;

// The boot that runs the BookOrbit sleep sync (NetworkBootTarget::BOOKORBIT_SLEEP_SYNC).
// It must end in sleep, so it never starts another sleep sync.
static bool sleepSyncBoot = false;
static PowerButtonWakeWatcher sleepSyncWakeWatcher;
// Set from BOOKORBIT_SLEEP_SYNC_PAYLOAD_QUICK_RESUME.
static bool sleepSyncAfterQuickResumeSleep = false;
// Defined after enterDeepSleep().
static void powerDownForDeepSleep(bool monochromeSleepFrame);
static bool shouldSyncBookOrbitBeforeSleep();
static void restartIntoSleepSync(bool powerHeldAtSleep, bool isQuickResumeSleep);

static void clearSilentRestartReaderPageBuild();
static std::atomic<bool> storageTransitionAborted{false};

static void queueStorageSaveAlert() {
  LOG_ERR("MAIN", "SD save failed; automatic storage transition cancelled");
  snprintf(APP_STATE.pendingAlertTitle, sizeof(APP_STATE.pendingAlertTitle), "%s", tr(STR_SD_CARD));
  snprintf(APP_STATE.pendingAlertBody, sizeof(APP_STATE.pendingAlertBody), "%s\n%s", tr(STR_ERROR_GENERAL_FAILURE),
           tr(STR_CHECK_SERIAL_OUTPUT));
  APP_STATE.pendingAlertGoHomeOnBack.store(false, std::memory_order_relaxed);
  APP_STATE.hasPendingAlert.store(true, std::memory_order_release);
  storageTransitionAborted.store(true, std::memory_order_relaxed);
}

static bool syncStorageBeforeTransition() {
#ifdef SIMULATOR
  // The simulator uses its own POSIX HAL, without the SDK volume API. Keep a
  // fault-injection seam to exercise transition cancellation on the real UI.
  const char* failure = std::getenv("ORBITINK_FAIL_STORAGE_SYNC");
  return !failure || strcmp(failure, "1") != 0;
#else
  return !Storage.ready() || Storage.syncFilesystem();
#endif
}

static bool restartWithSilentToken(const uint32_t target, const uint32_t payload, const bool restoreUsbSerial = false) {
  if (deepSleepInProgress) return false;
  std::optional<RenderLock> lock;
  if (!RenderLock::heldByCurrentTask()) lock.emplace();
  if (target == static_cast<uint32_t>(NetworkBootTarget::KOREADER_SYNC)) renderer.clearScreen();
  GUI.drawPopup(renderer, tr(STR_LOADING));
  delay(50);
  // Reading events held after a refused append live in RAM: last attempt before the reset.
  if (!BookOrbitStatsQueue::flushDeferred()) BookOrbitStatsQueue::dropDeferred("silent restart");
  // Logged before the flush below so the journal says why the next boot is a SW reset.
  LOG_INF("DIAG", "Silent restart to %s (payload 0x%08lx)", silentRestartRouteName(target),
          static_cast<unsigned long>(payload));
  // The last popup can read SD fonts. Flush after it, while rendering is
  // quiescent; a successfully detached USB volume must never be reopened here.
  DiagnosticsLog::flush();
  if (!syncStorageBeforeTransition()) {
    silentRebootMagic = 0;
    silentRebootTarget = 0;
    silentRebootPayload = 0;
    clearSilentRestartReaderPageBuild();
    queueStorageSaveAlert();
    return false;
  }
#ifdef SIMULATOR
  if (isNetworkBootTargetValue(target) && simulatorInterceptNetworkRestart(target, payload)) return true;
#endif
  // Carry the Library index's freshness across the restart, like deep sleep does.
  // A storage handoff (USB Drive) let a host rewrite the card: always rescan then.
  libraryScanSleepToken.save(!restoreUsbSerial && !library::libraryIndexNeedsRefresh());
  silentRebootTarget = target | SILENT_REBOOT_FRONTLIGHT_VALID;
  if (Frontlight.isOn()) silentRebootTarget |= SILENT_REBOOT_FRONTLIGHT_ON;
  silentRebootPayload = payload;
  silentRebootMagic = SILENT_REBOOT_MAGIC;
#ifdef SIMULATOR
  SimulatorLifecycle::setSilentRebootToken(silentRebootMagic, silentRebootTarget, silentRebootPayload);
#endif
  // Counted only once the restart can no longer be cancelled (Diagnostics > silent restarts).
  if (silentRestartCountMagic == SILENT_RESTART_COUNT_MAGIC) ++silentRestartCount;
  if (restoreUsbSerial) handoffUsbOtgToSerialJtag();
  ESP.restart();
  return true;
}

static uint32_t silentRestartBookHash(const std::string& bookPath) {
  return uzlib_crc32(bookPath.data(), static_cast<unsigned int>(bookPath.size()), 0);
}

static void clearSilentRestartReaderPageBuild() {
  silentReaderPageBuildMagic = 0;
  silentReaderPageBuildBookHash = 0;
  silentReaderPageBuildPackedTarget = 0;
  silentReaderPageBuildFlags = 0;
}

static bool silentRestartToHome(const uint32_t payload, const char* const description,
                                const bool restoreUsbSerial = false) {
  if (deepSleepInProgress) return false;
  clearSilentRestartReaderPageBuild();
  LOG_DBG("MAIN", "Silent restart (%s)", description);
  return restartWithSilentToken(SILENT_REBOOT_TARGET_HOME, payload, restoreUsbSerial);
}

bool silentRestart() { return silentRestartToHome(0, "target=home"); }

bool silentRestartToLanding(const SilentLanding landing) {
  return silentRestartToHome(static_cast<uint32_t>(landing), "target=home landing");
}

bool restartToHomeAfterStorageHandoff() { return silentRestartToHome(0, "target=home after storage handoff", true); }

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

bool silentRestartToReader(const bool cleanImageBaseOnEntry) {
  LOG_DBG("MAIN", "Silent restart (target=reader cleanImageBase=%d)", cleanImageBaseOnEntry ? 1 : 0);
  return restartWithSilentToken(SILENT_REBOOT_TARGET_READER,
                                cleanImageBaseOnEntry ? SILENT_REBOOT_READER_CLEAN_IMAGE_BASE : 0);
}

bool silentRestartToNetwork(const NetworkBootTarget target, const uint32_t payload) {
  if (deepSleepInProgress) return false;
  clearSilentRestartReaderPageBuild();
  uint32_t bootPayload = payload;
  if (target == NetworkBootTarget::BOOKORBIT_HOME_REFRESH && !library::libraryIndexNeedsRefresh()) {
    bootPayload |= BOOKORBIT_HOME_REFRESH_PAYLOAD_LIBRARY_CURRENT;
  }
  LOG_DBG("MAIN", "Silent restart (target=network/%lu payload=%lu)", static_cast<unsigned long>(target),
          static_cast<unsigned long>(bootPayload));
  return restartWithSilentToken(static_cast<uint32_t>(target), bootPayload);
}

bool silentRestartToManageFonts() { return silentRestartToNetwork(NetworkBootTarget::MANAGE_FONTS); }

static uint32_t encodeKOReaderSyncOrientation(const uint8_t orientation) {
  return orientation < CrossPointSettings::ORIENTATION_COUNT ? static_cast<uint32_t>(orientation) + 1 : 0;
}

static uint8_t decodeKOReaderSyncOrientation(const uint32_t payload) {
  return payload > 0 && payload <= CrossPointSettings::ORIENTATION_COUNT ? static_cast<uint8_t>(payload - 1)
                                                                         : CrossPointSettings::ORIENTATION_COUNT;
}

bool isGlobalPowerButtonAction(const CrossPointSettings::SHORT_PWRBTN action) {
  return isPowerButtonActionAvailableOutsideReader(action);
}

bool startGlobalSyncProgress(const bool networkBootReady, const uint8_t readerOrientation) {
  if (activityManager.hasActivityNamed(KOReaderSyncActivity::NAME)) {
    LOG_DBG("MAIN", "Ignoring KOReader sync shortcut while sync is already active");
    return true;
  }

  if (!KOREADER_STORE.hasCredentials()) {
    if (networkBootReady) return false;
    // KOReader Sync points at the BookOrbit server, which BookOrbit Sync already serves:
    // sync through BookOrbit rather than open a settings page where sync is off.
    if (KOREADER_STORE.sharesReservedServer()) return startGlobalBookOrbitSync();
    activityManager.pushActivity(std::make_unique<KOReaderSettingsActivity>(renderer, mappedInputManager));
    return true;
  }

  std::string epubPath = APP_STATE.openEpubPath;
  if (epubPath.empty() || !FsHelpers::hasEpubExtension(epubPath) || !Storage.exists(epubPath.c_str())) {
    if (networkBootReady) return false;
    LOG_DBG("MAIN", "No syncable EPUB open, opening KOReader settings instead");
    activityManager.pushActivity(std::make_unique<KOReaderSettingsActivity>(renderer, mappedInputManager));
    return true;
  }

  if (!networkBootReady) {
    return silentRestartToNetwork(NetworkBootTarget::KOREADER_SYNC, encodeKOReaderSyncOrientation(readerOrientation));
  }

  const DocumentMatchMethod matchMethod = KOREADER_STORE.getMatchMethod();
  auto syncActivity = makeUniqueNoThrow<KOReaderSyncActivity>(renderer, mappedInputManager, std::move(epubPath),
                                                              matchMethod, readerOrientation);
  if (!syncActivity) {
    LOG_ERR("MAIN", "OOM: KOReader sync activity (free=%u maxAlloc=%u)", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    return false;
  }
  activityManager.replaceActivity(std::move(syncActivity));
  return true;
}

// Mirrors startGlobalSyncProgress() for the BookOrbit provider (kept separate, like the
// sync activities themselves, so BookOrbit support cannot regress the KOReader path).
// networkBootReady mirrors the KOReader flow: false is a live request, which restarts
// into a minimal network boot like KOReader does; true is the resume after that
// restart. The payload is the BOOKORBIT_SYNC restart payload. sleepSync starts the
// sync that runs behind the sleep screen; it always comes from its own network boot.
bool startGlobalBookOrbitSync(const bool networkBootReady, const uint32_t payload, const bool sleepSync) {
  if (!BOOKORBIT_STORE.hasCredentials()) {
    if (networkBootReady) return false;
    activityManager.pushActivity(std::make_unique<BookOrbitSettingsActivity>(renderer, mappedInputManager));
    return true;
  }

  const std::string epubPath = APP_STATE.openEpubPath;
  if (epubPath.empty() || !FsHelpers::hasEpubExtension(epubPath) || !Storage.exists(epubPath.c_str())) {
    if (networkBootReady) return false;
    LOG_DBG("MAIN", "No syncable EPUB open, opening BookOrbit settings instead");
    activityManager.pushActivity(std::make_unique<BookOrbitSettingsActivity>(renderer, mappedInputManager));
    return true;
  }

  // Restart before loading anything: the epub load below would only be thrown away, and
  // BookOrbitSyncActivity::onEnter() would order this same restart anyway. The position
  // comes from saved progress here, so the restart payload carries no paragraph anchor.
  if (!networkBootReady) {
    silentRestartToNetwork(NetworkBootTarget::BOOKORBIT_SYNC);
    return true;
  }

  // A catalog update this book has not finished (see ReaderActivity::loadEpub): the sync must
  // see the state under the new copy's hash, and no highlight whose chapter changed.
  if (BookUpdateMigration::pending(epubPath)) BookUpdateMigration::begin(epubPath, /*renderCacheIsOld=*/false);
  auto epub = std::make_shared<Epub>(epubPath, ORBITINK_DATA_DIR);
  if (!epub->load(true, SETTINGS.embeddedStyle == 0)) {
    LOG_ERR("MAIN", "Failed to load EPUB for global BookOrbit sync: %s", epubPath.c_str());
    if (sleepSync) return false;
    activityManager.pushActivity(std::make_unique<BookOrbitSettingsActivity>(renderer, mappedInputManager));
    return true;
  }
  BookUpdateMigration::finish(*epub);

  epub->setupCacheDir();

  int spineIndex = 0;
  int pageNumber = 0;
  int totalPagesInSpine = 1;
  EpubReaderUtils::Progress progress;
  if (EpubReaderUtils::loadProgress(*epub, progress, "MAIN")) {
    spineIndex = progress.spineIndex;
    pageNumber = progress.pageNumber;
    if (progress.hasPageCount) {
      totalPagesInSpine = std::max(1, progress.pageCount);
    }
  }

  if (spineIndex < 0 || spineIndex >= epub->getSpineItemsCount()) {
    spineIndex = 0;
  }

  CrossPointPosition localPos = {spineIndex, pageNumber, totalPagesInSpine};
  // A saved total is exact at the end of the book (EpubReaderActivity::saveProgress).
  localPos.totalPagesExact = progress.hasPageCount;
  if (progress.hasVisibleTextOffset) {
    localPos.visibleTextOffset = progress.visibleTextOffset;
    localPos.hasVisibleTextOffset = true;
  }
  std::optional<uint16_t> paragraphIndex;
  if ((payload & BOOKORBIT_SYNC_PAYLOAD_HAS_PARAGRAPH) != 0) {
    paragraphIndex = static_cast<uint16_t>(payload & 0xFFFFu);
    localPos.paragraphIndex = *paragraphIndex;
    localPos.hasParagraphIndex = true;
  }
  KOReaderPosition localKoPos = ProgressMapper::toKOReader(epub, localPos);
  const int tocIdx = epub->getTocIndexForSpineIndex(spineIndex);
  std::string localChapterName = (tocIdx >= 0) ? epub->getTocItem(tocIdx).title : "";

  // One-based in the payload; 0 means the sync ran without a reader orientation
  // override and follows the global setting (see SilentRestart.h).
  const uint32_t orientationBits =
      (payload & BOOKORBIT_SYNC_PAYLOAD_ORIENTATION_MASK) >> BOOKORBIT_SYNC_PAYLOAD_ORIENTATION_SHIFT;
  const uint8_t readerOrientation = orientationBits > 0 && orientationBits <= CrossPointSettings::ORIENTATION_COUNT
                                        ? static_cast<uint8_t>(orientationBits - 1)
                                        : CrossPointSettings::ORIENTATION_COUNT;

  auto syncActivity = makeUniqueNoThrow<BookOrbitSyncActivity>(
      renderer, mappedInputManager, epubPath, spineIndex, pageNumber, totalPagesInSpine, std::move(localKoPos),
      std::move(localChapterName), paragraphIndex, networkBootReady, readerOrientation, sleepSync);
  if (!syncActivity) {
    LOG_ERR("MAIN", "OOM: BookOrbit sync activity (free=%u maxAlloc=%u)", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    return false;
  }
  if ((payload & BOOKORBIT_SYNC_PAYLOAD_OPEN_CHECK) != 0) syncActivity->setOpenCheck();
  activityManager.replaceActivity(std::move(syncActivity));
  return true;
}

CrossPointSettings::SHORT_PWRBTN getPowerButtonAction() {
  static bool longPowerButtonHandled = false;

  if (mappedInputManager.wasReleased(MappedInputManager::Button::Power)) {
    if (longPowerButtonHandled) {
      longPowerButtonHandled = false;
      return CrossPointSettings::SHORT_PWRBTN::IGNORE;
    }

    return mappedInputManager.getHeldTime() < SETTINGS.getPowerButtonLongPressDuration()
               ? static_cast<CrossPointSettings::SHORT_PWRBTN>(SETTINGS.shortPwrBtn)
               : static_cast<CrossPointSettings::SHORT_PWRBTN>(SETTINGS.longPwrBtn);
  }

  if (longPowerButtonHandled || !mappedInputManager.isPressed(MappedInputManager::Button::Power) ||
      mappedInputManager.getHeldTime() < SETTINGS.getPowerButtonLongPressDuration()) {
    return CrossPointSettings::SHORT_PWRBTN::IGNORE;
  }

  const auto action = static_cast<CrossPointSettings::SHORT_PWRBTN>(SETTINGS.longPwrBtn);
  if (!isGlobalPowerButtonAction(action)) {
    return CrossPointSettings::SHORT_PWRBTN::IGNORE;
  }

  longPowerButtonHandled = true;
  return action;
}

void notifyQuickLockChanged() {
  const bool locked = buttonShortcutController.isQuickLocked();
  x4ProHomeKeyTapPending = false;
  mappedInputManager.clearInjectedReleases();
  LOG_DBG("MAIN", "Quick Lock %s", locked ? "enabled" : "disabled");
  if (locked) {
    APP_STATE.quickLockRestoreFrontlight = Frontlight.isOn();
    Frontlight.setOn(false);
    activityManager.notifyInputLockChanged(true);
    int top = 0;
    int right = 0;
    int bottom = 0;
    int left = 0;
    renderer.getOrientedViewableTRBL(&top, &right, &bottom, &left);
    const int x = std::max(left, renderer.getScreenWidth() - right - QuickLockBadgeBackdrop::SIZE);
    const int y = std::max(top, renderer.getScreenHeight() - bottom - QuickLockBadgeBackdrop::SIZE);
    // ActivityManager applies Night Mode at the display boundary, so direct
    // framebuffer writes retain the normal palette.
    constexpr bool background = false;
    constexpr bool foreground = true;
    RenderLock lock;
    quickLockBadgeBackdrop.save(renderer, x, y);
    renderer.fillRect(x, y, QuickLockBadgeBackdrop::SIZE, QuickLockBadgeBackdrop::SIZE, background);
    freeink::ui::GfxRendererTarget target(renderer);
    target.bitmap(freeink::ui::Rect{x + (QuickLockBadgeBackdrop::SIZE - icon_tabler_lock_28.w) / 2,
                                    y + (QuickLockBadgeBackdrop::SIZE - icon_tabler_lock_28.h) / 2,
                                    icon_tabler_lock_28.w, icon_tabler_lock_28.h},
                  freeink::ui::bitmapFromIcon(icon_tabler_lock_28), freeink::ui::BitmapMode::Center,
                  freeink::ui::Paint::solid(foreground ? freeink::ui::Color::Black : freeink::ui::Color::White));
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  } else {
    bool restoredBadgeBackdrop = false;
    {
      RenderLock lock;
      restoredBadgeBackdrop = quickLockBadgeBackdrop.restore(renderer);
      if (restoredBadgeBackdrop) renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    }
    if (APP_STATE.quickLockRestoreFrontlight) {
      Frontlight.setOn(true);
      APP_STATE.quickLockRestoreFrontlight = false;
    }
    if (!restoredBadgeBackdrop) (void)activityManager.requestUpdateAndWait();
    activityManager.notifyInputLockChanged(false);
  }
}

bool handleGlobalPowerButtonAction(const CrossPointSettings::SHORT_PWRBTN action,
                                   const QuickLockTrigger quickLockTrigger) {
  switch (action) {
    case CrossPointSettings::SHORT_PWRBTN::SLEEP:
    case CrossPointSettings::SHORT_PWRBTN::SLEEP_ONLY:
      enterDeepSleep();
      return true;
    case CrossPointSettings::SHORT_PWRBTN::WAKE_ONLY:
      return true;
    case CrossPointSettings::SHORT_PWRBTN::QUICK_LOCK:
      if (quickLockTrigger == QuickLockTrigger::None) {
        LOG_ERR("MAIN", "Quick Lock requested without an input trigger");
        return false;
      }
      buttonShortcutController.toggleQuickLock(mappedInputManager.buttonSampleTime(), quickLockTrigger,
                                               quickLockTrigger == QuickLockTrigger::LongPower);
      notifyQuickLockChanged();
      return true;
    case CrossPointSettings::SHORT_PWRBTN::FORCE_REFRESH: {
      // Reader redraws must replace overlays before the panel refreshes.
      if (activityManager.requestManualReaderRefresh()) {
        return true;
      }
      RenderLock lock;
      renderer.displayBuffer(manualScreenRefreshMode());
      return true;
    }
    case CrossPointSettings::SHORT_PWRBTN::SCREENSHOT: {
      if (activityManager.canSnapshotForSleepOverlay()) {
        return false;
      }
      RenderLock lock;
      ScreenshotUtil::takeScreenshot(renderer);
      return true;
    }
    case CrossPointSettings::SHORT_PWRBTN::SYNC_PROGRESS:
      if (activityManager.canSnapshotForSleepOverlay()) {
        return false;
      }
      // Also covers the reader's children (clip selection, dictionary...): the
      // reader beneath them still holds its epub and section, so pushing a sync
      // on top would bring WiFi up with far too little heap. The reader runs
      // this shortcut itself, with its release choreography, when it is current.
      if (activityManager.isReaderActivity()) {
        return false;
      }
      return startGlobalSyncProgress();
    case CrossPointSettings::SHORT_PWRBTN::BOOKORBIT_SYNC:
      if (activityManager.canSnapshotForSleepOverlay()) {
        return false;
      }
      // Same reader-children guard as SYNC_PROGRESS above.
      if (activityManager.isReaderActivity()) {
        return false;
      }
      return startGlobalBookOrbitSync();
    case CrossPointSettings::SHORT_PWRBTN::FILE_TRANSFER:
      if (activityManager.canSnapshotForSleepOverlay()) {
        return false;
      }
      activityManager.goToFileTransfer();
      return true;
    case CrossPointSettings::SHORT_PWRBTN::CALIBRE_WIRELESS:
      if (activityManager.canSnapshotForSleepOverlay()) {
        return false;
      }
      activityManager.goToCalibreWireless();
      return true;
    case CrossPointSettings::SHORT_PWRBTN::JOIN_NETWORK:
      if (activityManager.canSnapshotForSleepOverlay()) {
        return false;
      }
      activityManager.goToJoinNetworkFileTransfer();
      return true;
    case CrossPointSettings::SHORT_PWRBTN::CREATE_HOTSPOT:
      if (activityManager.canSnapshotForSleepOverlay()) {
        return false;
      }
      activityManager.goToHotspotFileTransfer();
      return true;
    case CrossPointSettings::SHORT_PWRBTN::LIBRARY:
      activityManager.goToLibrary();
      return true;
    case CrossPointSettings::SHORT_PWRBTN::TOGGLE_FRONTLIGHT: {
      if (!Frontlight.present()) return false;
      const bool lightOn = !Frontlight.isOn();
      Frontlight.setOn(lightOn);
      SETTINGS.frontlightOn = lightOn ? 1 : 0;
      activityManager.persistGlobalSettings();
      LOG_INF("LIGHT", "Frontlight toggled %s by shortcut", lightOn ? "on" : "off");
      return true;
    }
    case CrossPointSettings::SHORT_PWRBTN::TOGGLE_PAGE_TURN_GESTURES:
      if (!gpio.hasTouch()) return false;
      SETTINGS.disablePageTurnGestures = !SETTINGS.disablePageTurnGestures;
      activityManager.persistGlobalSettings();
      activityManager.requestUpdate();
      return true;
    case CrossPointSettings::SHORT_PWRBTN::TOGGLE_TOUCHSCREEN:
      if (!gpio.hasTouch()) return false;
      SETTINGS.disableReaderTouchscreen = SETTINGS.disableReaderTouchscreen ? 0 : 1;
      activityManager.persistGlobalSettings();
      LOG_INF("TOUCH", "Touchscreen %s by shortcut", SETTINGS.disableReaderTouchscreen ? "disabled" : "enabled");
      BookActions::showTouchscreenToast(renderer);
      activityManager.requestUpdate();
      return true;
    default:
      return false;
  }
  return false;
}

bool dispatchShortcutAction(const CrossPointSettings::SHORT_PWRBTN action) {
  if (action == CrossPointSettings::SHORT_PWRBTN::READING_STATS && !SETTINGS.shouldTrackReadingStats()) return false;
  // An EPUB reader may have a per-book orientation that is restored during
  // teardown. Let it hand off Sync Progress before the global restart drops
  // that transient setting.
  if (action == CrossPointSettings::SHORT_PWRBTN::SYNC_PROGRESS && activityManager.handleShortcutAction(action)) {
    return true;
  }
  return handleGlobalPowerButtonAction(action) || activityManager.handleShortcutAction(action);
}

ButtonShortcutController::ChordAction configuredChordAction() {
  const auto rawAction = SETTINGS.powerChordAction;
  if (rawAction >= CrossPointSettings::POWER_CHORD_ACTION_COUNT) {
    return ButtonShortcutController::ChordAction::Disabled;
  }
  return static_cast<ButtonShortcutController::ChordAction>(rawAction);
}

ButtonShortcutController::ChordAction configuredSideButtonChordAction() {
  const auto rawAction = SETTINGS.sideButtonChordAction;
  if (rawAction >= CrossPointSettings::POWER_CHORD_ACTION_COUNT) {
    return ButtonShortcutController::ChordAction::Disabled;
  }
  return static_cast<ButtonShortcutController::ChordAction>(rawAction);
}

CrossPointSettings::SHORT_PWRBTN chordPowerAction(const ButtonShortcutController::ChordAction action) {
  using Chord = ButtonShortcutController::ChordAction;
  using Power = CrossPointSettings::SHORT_PWRBTN;
  switch (action) {
    case Chord::Sleep:
      return Power::SLEEP;
    case Chord::PageTurn:
      return Power::PAGE_TURN;
    case Chord::PreviousPage:
      return Power::PREVIOUS_PAGE;
    case Chord::ToggleBookmark:
      return Power::TOGGLE_BOOKMARK;
    case Chord::ReadingStats:
      return Power::READING_STATS;
    case Chord::MarkFinished:
      return Power::MARK_FINISHED;
    case Chord::ForceRefresh:
      return Power::FORCE_REFRESH;
    case Chord::ToggleFont:
      return Power::TOGGLE_FONT;
    case Chord::ToggleGuideDots:
      return Power::TOGGLE_GUIDE_DOTS;
    case Chord::ToggleFocusReading:
      return Power::TOGGLE_FOCUS_READING;
    case Chord::CyclePageTurn:
      return Power::CYCLE_PAGE_TURN;
    case Chord::SyncProgress:
      return Power::SYNC_PROGRESS;
    case Chord::NearbyPositionSync:
      return Power::NEARBY_POSITION_SYNC;
    case Chord::Library:
      return Power::LIBRARY;
    case Chord::HomeReader:
      return Power::HOME_READER;
    case Chord::BackHome:
      return Power::BACK_HOME;
    case Chord::SelectChapter:
      return Power::SELECT_CHAPTER;
    case Chord::RotateFlip:
      return Power::ROTATE_FLIP;
    case Chord::BookOrbitSync:
      return Power::BOOKORBIT_SYNC;
    case Chord::FileTransfer:
      return Power::FILE_TRANSFER;
    case Chord::CalibreWireless:
      return Power::CALIBRE_WIRELESS;
    case Chord::JoinNetwork:
      return Power::JOIN_NETWORK;
    case Chord::CreateHotspot:
      return Power::CREATE_HOTSPOT;
    case Chord::ToggleDarkMode:
      return Power::TOGGLE_DARK_MODE;
    case Chord::Footnotes:
      return Power::FOOTNOTES;
    case Chord::FileBrowser:
      return Power::FILE_BROWSER;
    case Chord::CreateClipping:
      return Power::CREATE_CLIPPING;
    case Chord::LookupWord:
      return Power::LOOKUP_WORD;
    case Chord::ToggleHomeButton:
      return Power::TOGGLE_HOME_BUTTON_IN_READER;
    case Chord::QuickActions:
      return Power::QUICK_ACTIONS;
    case Chord::ToggleFrontlight:
      return Power::TOGGLE_FRONTLIGHT;
    case Chord::TogglePageTurnGestures:
      return Power::TOGGLE_PAGE_TURN_GESTURES;
    case Chord::ToggleTouchscreen:
      return Power::TOGGLE_TOUCHSCREEN;
    default:
      return Power::IGNORE;
  }
}

bool dispatchButtonShortcut(const ButtonShortcutController::Result& result) {
  switch (result.event) {
    case ButtonShortcutController::Event::None:
      return false;
    case ButtonShortcutController::Event::QuickLockChanged:
      notifyQuickLockChanged();
      return true;
    case ButtonShortcutController::Event::Screenshot: {
      RenderLock lock;
      ScreenshotUtil::takeScreenshot(renderer);
      return true;
    }
    case ButtonShortcutController::Event::PageTurn:
      mappedInputManager.injectRelease(MappedInputManager::Button::Right);
      break;
    case ButtonShortcutController::Event::ConfiguredAction:
      return dispatchShortcutAction(chordPowerAction(result.action));
    case ButtonShortcutController::Event::TouchscreenEscapeHatch:
      return activityManager.openReaderSettingsForTouchscreenEscapeHatch();
  }

  activityManager.loop();
  mappedInputManager.clearInjectedReleases();
  return true;
}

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

// Home key shortcuts. The "X4Pro" names come from upstream, but the EEGO A4 has the same
// capacitive Home key (BoardConfig EEGO_A4 touch.hasHomeKey = true): this code is live there.
bool executeX4ProHomeButtonAction(const uint8_t action,
                                  const QuickLockTrigger quickLockTrigger = QuickLockTrigger::None) {
  switch (action) {
    case CrossPointSettings::HOME_BUTTON_BACK_HOME:
      return activityManager.handleHomeButtonBackOrHome();
    case CrossPointSettings::HOME_BUTTON_TOGGLE_FRONTLIGHT: {
      const bool lightOn = !Frontlight.isOn();
      Frontlight.setOn(lightOn);
      SETTINGS.frontlightOn = lightOn ? 1 : 0;
      activityManager.persistGlobalSettings();
      LOG_INF("LIGHT", "Frontlight toggled %s by Home key", lightOn ? "on" : "off");
      return true;
    }
    case CrossPointSettings::HOME_BUTTON_READER_MENU:
      return activityManager.openReaderMenuFromShortcut();
    default:
      break;
  }

  if (action >= CrossPointSettings::SHORT_PWRBTN_COUNT) {
    return false;
  }

  const auto powerAction = static_cast<CrossPointSettings::SHORT_PWRBTN>(action);
  if (powerAction == CrossPointSettings::SHORT_PWRBTN::SYNC_PROGRESS) {
    dispatchShortcutAction(powerAction);
    return true;
  }
  if (handleGlobalPowerButtonAction(powerAction, quickLockTrigger)) {
    return true;
  }
  activityManager.handleShortcutAction(powerAction);
  return true;
}

bool wasX4ProHomeKeyTapped() {
#ifdef SIMULATOR
  return simulatorHomeKeyInput.wasTapped();
#else
  return gpio.wasHomeKeyTapped();
#endif
}

bool wasX4ProHomeKeyLongPressed() {
#ifdef SIMULATOR
  return simulatorHomeKeyInput.wasLongPressed();
#else
  return gpio.wasHomeKeyLongPressed();
#endif
}

bool unlockX4ProHomeQuickLock(const QuickLockTrigger trigger) {
  if (!buttonShortcutController.tryUnlockWithTrigger(mappedInputManager.buttonSampleTime(), trigger)) {
    return false;
  }
  notifyQuickLockChanged();
  return true;
}

bool handleX4ProHomeKeyQuickLockUnlock() {
  if (!mappedInputManager.hasHomeKey()) {
    return false;
  }

  const QuickLockTrigger trigger = buttonShortcutController.quickLockTrigger();
  if (trigger == QuickLockTrigger::HomeTap) {
    return wasX4ProHomeKeyTapped() && unlockX4ProHomeQuickLock(trigger);
  }
  if (trigger == QuickLockTrigger::HomeLongPress) {
    return wasX4ProHomeKeyLongPressed() && unlockX4ProHomeQuickLock(trigger);
  }
  if (trigger != QuickLockTrigger::HomeDoubleTap) {
    return false;
  }

  const unsigned long now = millis();
  if (x4ProHomeKeyTapPending && now - lastX4ProHomeKeyTapAt > X4PRO_HOME_KEY_DOUBLE_TAP_MS) {
    x4ProHomeKeyTapPending = false;
  }
  if (!wasX4ProHomeKeyTapped()) {
    return false;
  }
  if (!x4ProHomeKeyTapPending) {
    lastX4ProHomeKeyTapAt = now;
    x4ProHomeKeyTapPending = true;
    return true;
  }

  x4ProHomeKeyTapPending = false;
  return unlockX4ProHomeQuickLock(trigger);
}

bool handleX4ProHomeKeyShortcuts() {
  if (!mappedInputManager.hasHomeKey()) {
    return false;
  }

  // A modal owns Home too. Clear a pending single tap so a gesture started
  // while Quick Actions is open cannot fire after the popup closes.
  if (activityManager.blocksGlobalInput()) {
    const bool hadPendingTap = x4ProHomeKeyTapPending;
    x4ProHomeKeyTapPending = false;
    mappedInputManager.clearDeferredHomeGesture();
    return hadPendingTap || wasX4ProHomeKeyTapped() || wasX4ProHomeKeyLongPressed();
  }

  // Reader menus set the touchscreen override while they are active, which
  // intentionally lets Home work there. On a page, consume every Home edge
  // and discard a deferred single tap so nothing fires after it is re-enabled.
  if (mappedInputManager.isHomeButtonLockedInReader()) {
    const bool hadPendingTap = x4ProHomeKeyTapPending;
    x4ProHomeKeyTapPending = false;
    mappedInputManager.clearDeferredHomeGesture();
    return hadPendingTap || wasX4ProHomeKeyTapped() || wasX4ProHomeKeyLongPressed();
  }

  // A lower-bezel swipe can report a capacitive Home tap as well. Let the
  // screen gesture win and cancel any delayed single-tap interpretation so it
  // cannot navigate Home after the list has already handled the swipe.
  if (mappedInputManager.wasSwipe() != MappedInputManager::SwipeDir::None) {
    x4ProHomeKeyTapPending = false;
    mappedInputManager.clearDeferredHomeGesture();
    return false;
  }

  const unsigned long now = millis();
  bool completedPendingTap = false;
  if (x4ProHomeKeyTapPending && now - lastX4ProHomeKeyTapAt > X4PRO_HOME_KEY_DOUBLE_TAP_MS) {
    // A single-tap action must wait briefly so the reader does not navigate
    // away before a second capacitive-key tap can be recognized.
    x4ProHomeKeyTapPending = false;
    if (SETTINGS.homeButtonTapAction == CrossPointSettings::HOME_BUTTON_BACK_HOME) {
      // Keep reader menus and other overlays on their existing local Home route.
      mappedInputManager.queueDeferredHomeGesture();
    } else {
      executeX4ProHomeButtonAction(SETTINGS.homeButtonTapAction, QuickLockTrigger::HomeTap);
      completedPendingTap = true;
    }
  }

  if (wasX4ProHomeKeyLongPressed()) {
    // A hold is a separate gesture, not the second half of a double tap.
    x4ProHomeKeyTapPending = false;
    if (SETTINGS.homeButtonLongPressAction == CrossPointSettings::HOME_BUTTON_READER_MENU) {
      return completedPendingTap;
    }
    executeX4ProHomeButtonAction(SETTINGS.homeButtonLongPressAction, QuickLockTrigger::HomeLongPress);
    return true;
  }

  if (!wasX4ProHomeKeyTapped()) return completedPendingTap;

  if (!x4ProHomeKeyTapPending) {
    lastX4ProHomeKeyTapAt = now;
    x4ProHomeKeyTapPending = true;
    return true;
  }

  x4ProHomeKeyTapPending = false;
  executeX4ProHomeButtonAction(SETTINGS.homeButtonDoubleTapAction, QuickLockTrigger::HomeDoubleTap);
  return true;
}
}  // namespace
constexpr char SLEEP_FRAME_FILE[] = ORBITINK_DATA_DIR "/sleep_frame.bin";

static void saveSleepFrameBuffer() {
  HalFile file;
  if (!Storage.openFileForWrite("SLP", SLEEP_FRAME_FILE, file)) return;
  file.write(renderer.getFrameBuffer(), renderer.getBufferSize());
  file.close();
}

static bool loadSleepFrameBuffer() {
  HalFile file;
  if (!Storage.openFileForRead("SLP", SLEEP_FRAME_FILE, file)) return false;
  const size_t bufferSize = display.getBufferSize();
  const size_t bytesRead = file.read(display.getFrameBuffer(), bufferSize);
  file.close();
  if (bytesRead != bufferSize) {
    Storage.remove(SLEEP_FRAME_FILE);
    return false;
  }
  Storage.remove(SLEEP_FRAME_FILE);
  return true;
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

  putTiltSensorToSleepForDeepSleep();
  display.deepSleep();
  mirrorWakeShortPressToNvs();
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
// The caller sets the token. requireFlush: give up, clearing the token, when the SD card
// cannot be flushed first, as restartWithSilentToken() does.
static bool restartForSleepSync(const bool requireFlush) {
  // Keep the lines that explain this restart: the journal is otherwise lost with RAM.
  DiagnosticsLog::flush();
  if (!syncStorageBeforeTransition()) {
    LOG_ERR("SLP", "SD card not flushed before the BookOrbit sleep sync restart");
    if (requireFlush) {
      silentRebootMagic = 0;
      silentRebootTarget = 0;
      silentRebootPayload = 0;
      return false;
    }
  }
  silentRebootTarget |= SILENT_REBOOT_FRONTLIGHT_VALID;
  if (Frontlight.isOn()) silentRebootTarget |= SILENT_REBOOT_FRONTLIGHT_ON;
#ifdef SIMULATOR
  SimulatorLifecycle::setSilentRebootToken(silentRebootMagic, silentRebootTarget, silentRebootPayload);
#endif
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
  silentRebootTarget = static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_SLEEP_SYNC);
  silentRebootPayload = (powerHeldAtSleep ? BOOKORBIT_SLEEP_SYNC_PAYLOAD_POWER_HELD : 0) |
                        (isQuickResumeSleep ? BOOKORBIT_SLEEP_SYNC_PAYLOAD_QUICK_RESUME : 0) |
                        (library::libraryIndexNeedsRefresh() ? 0 : BOOKORBIT_SLEEP_SYNC_PAYLOAD_LIBRARY_CURRENT);
  silentRebootMagic = SILENT_REBOOT_MAGIC;
  restartForSleepSync(true);
}

static bool startBookOrbitSleepSync(const uint32_t payload) {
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
  silentRebootTarget = 0;
  silentRebootPayload = 0;
  silentRebootMagic = SLEEP_SYNC_WAKE_MAGIC;
  // A wake the user asked for: restart even if the card would not flush.
  restartForSleepSync(false);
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
  // device actually went to sleep at (see WallClock), and so does the plugins' trusted time.
  trustedtime::note();
  WallClock::checkpoint();
  powerDownForDeepSleep(monochromeSleepFrame);
}

void setupDisplayAndFonts(const bool seamless, const bool loadReaderResources, const bool useReaderRenderStack) {
#ifdef SIMULATOR
  (void)seamless;
  display.begin();
#else
  display.begin(seamless);
  {
    // Images dither to the gray levels this panel shows (BitmapHelpers.h).
    uint8_t levels[4];
    display.imageGrayLevels(levels);
    setPanelGrayLevels(levels);
  }
#endif
  renderer.begin();
  // Screens are laid out for the default calibration; a wider saved border
  // becomes a logical viewport (GfxRenderer::updateViewport()).
  renderer.setDesignInsets(HalScreenCalibration::defaults());
  renderer.setViewableInsets(HalScreenCalibration::load());
  display.setInverted(SETTINGS.screenInverted != 0);
  // FreeInkUI headers need more than 4 KB once the render loop and nested
  // screen builders share the task stack. Some S3 network flows can render a
  // parent screen before their deferred Wi-Fi child is promoted, so their
  // caller selects the reader-sized stack. Lightweight network targets use
  // 8 KB; reader rendering retains its 16 KB budget.
  activityManager.begin(useReaderRenderStack ? READER_RENDER_TASK_STACK_BYTES : NETWORK_RENDER_TASK_STACK_BYTES);

  inflateUiFonts();

  // Initialize font decompressor for compressed reader fonts
  if (!fontDecompressor.init()) {
    LOG_ERR("MAIN", "Font decompressor init failed");
  }
  fontCacheManager.setFontDecompressor(&fontDecompressor);
  renderer.setFontCacheManager(&fontCacheManager);

  renderer.insertFont(UI_10_FONT_ID, ui10FontFamily);
  renderer.insertFont(UI_12_FONT_ID, ui12FontFamily);
  renderer.insertFont(SMALL_FONT_ID, smallFontFamily);
  renderer.insertFont(DISPLAY_FONT_ID, displayFontFamily);
  renderer.insertFont(TITLE_FONT_ID, titleFontFamily);
  renderer.insertFont(SERIF_FONT_ID, serifFontFamily);
  renderer.insertFont(SERIF_ITALIC_FONT_ID, serifItalicFontFamily);
  renderer.insertFont(SERIF_DIGITS_FONT_ID, serifDigitsFontFamily);
  // Network screens can return Home without another reboot. Keep the lookup
  // callback available for the next reader, without loading font data here.
  sdFontSystem.begin(renderer, loadReaderResources);
  if (!loadReaderResources) {
    LOG_DBG("MAIN", "Deferring SD reader fonts for minimal network boot");
  }
  // Startup notices and minimal-network screens use translated UI text too.
  filenameFontSystem.ensureLoaded(renderer);
}

void setup() {
#ifdef SIMULATOR
  SimulatorLifecycle::restoreSilentRebootToken(silentRebootMagic, silentRebootTarget, silentRebootPayload);
#endif
  BoardConfig::holdPowerRails();

  const esp_reset_reason_t rawResetReason = esp_reset_reason();
  startDiagnosticsCounters(rawResetReason);
  if (rawResetReason != ESP_RST_DEEPSLEEP &&
      !(rawResetReason == ESP_RST_SW && silentRebootMagic == SILENT_REBOOT_MAGIC)) {
    ProgressBookIterator::resetLegacyLookups();
  }
  const esp_sleep_wakeup_cause_t rawWakeupCause = esp_sleep_get_wakeup_cause();
  if (libraryScanSleepToken.consume(rawResetReason == ESP_RST_DEEPSLEEP ||
                                    (rawResetReason == ESP_RST_SW && silentRebootMagic == SILENT_REBOOT_MAGIC))) {
    library::restoreLibraryIndexAfterSleep();
  }

#ifdef ENABLE_SERIAL_LOG
#ifdef CROSSPOINT_WAIT_FOR_USB_SERIAL
  // Development builds preserve reliable early CDC logs; release builds let
  // enumeration proceed asynchronously so users do not pay this startup cost.
  delay(250);
#endif
  // Web Serial sends file data in 256-byte chunks and waits for a 1-byte ACK.
  // Native USB CDC needs a larger queue because TinyUSB can deliver several
  // chunks before the cooperative transfer loop runs.
  logSerial.setRxBufferSize(1024);
#if ARDUINO_USB_MODE
  logSerial.setTxBufferSize(1024);
#endif
  Serial.begin(115200);
#if !defined(SIMULATOR) && LOG_SERIAL_HAS_TX_TIMEOUT
  logSerial.setTxTimeoutMs(1);  // This is a load-bearing 1. Do not modify.
#endif
#endif

  HalSystem::begin();
  // checkPanic() clears the watchdog capture marker after a successful SD
  // dump, so retain the boot classification for the later activity route.
  const bool rebootedFromPanic = HalSystem::isRebootFromPanic();
  // rtcUpMs counts from power-on, so on a POWERON reset it is the cold-boot latency
  // up to this line.
#ifdef SIMULATOR
  const unsigned long long rtcUpMs = 0;
#else
  const unsigned long long rtcUpMs = esp_rtc_get_time_us() / 1000;
#endif
  LOG_INF("BOOT", "Reset diagnostic: reset=%d(%s) sleepWake=%d(%s) rtcUpMs=%llu", static_cast<int>(rawResetReason),
          resetReasonName(rawResetReason), static_cast<int>(rawWakeupCause), wakeupCauseName(rawWakeupCause), rtcUpMs);

  // Read-and-clear so a panic later in setup() doesn't loop into silent reboot.
  // Validate the target too — RTC_NOINIT memory is uninitialized on cold boot.
  const bool isSilentReboot = (silentRebootMagic == SILENT_REBOOT_MAGIC);
  // Power was pressed during the BookOrbit sleep sync: this boot is the wake it stands for.
  const bool isSleepSyncWake = (silentRebootMagic == SLEEP_SYNC_WAKE_MAGIC);
  const bool hasRestartFrontlight = (silentRebootTarget & SILENT_REBOOT_FRONTLIGHT_VALID) != 0;
  const bool restartFrontlightOn = (silentRebootTarget & SILENT_REBOOT_FRONTLIGHT_ON) != 0;
  silentRebootTarget &= ~(SILENT_REBOOT_FRONTLIGHT_VALID | SILENT_REBOOT_FRONTLIGHT_ON);
  const bool isValidSilentTarget =
      silentRebootTarget <= SILENT_REBOOT_TARGET_READER || isNetworkBootTargetValue(silentRebootTarget);
  const uint32_t snapshotTarget = (isSilentReboot && isValidSilentTarget) ? silentRebootTarget : 0;
  const uint32_t snapshotPayload = (isSilentReboot && isValidSilentTarget) ? silentRebootPayload : 0;
  const bool cleanImageBaseOnEntry =
      snapshotTarget == SILENT_REBOOT_TARGET_READER && (snapshotPayload & SILENT_REBOOT_READER_CLEAN_IMAGE_BASE) != 0;
  const bool isNetworkResume = snapshotTarget >= static_cast<uint32_t>(NetworkBootTarget::OTA);
  sleepSyncBoot = snapshotTarget == static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_SLEEP_SYNC);
  // Network screens need the reader-sized render stack on S3, including OTA
  // and KOReader Auth after their Wi-Fi child completes. C3 retains the smaller
  // network stack to preserve internal RAM.
  const bool useReaderRenderStack = !isNetworkResume || FREEINK_MCU_S3;
  silentRebootMagic = 0;
  silentRebootTarget = 0;
  silentRebootPayload = 0;
  if (!isSilentReboot || snapshotTarget != SILENT_REBOOT_TARGET_READER) {
    clearSilentRestartReaderPageBuild();
  }

  gpio.begin();
  TouchPresence::checkAtBoot();          // n° 25 (b): Metalio 4 Plus only
  metalio_wifi::installStationPolicy();  // n° 27 (2): Metalio 4 Plus only
  // Sticky shares Confirm and Power on one GPIO. Emit Power first so the
  // configured shortcut wins; MappedInputManager mirrors it back to Confirm
  // only on screens that explicitly allow the fallback.
  gpio.setSharedConfirmPowerShortPressEmitsPower(true);
  powerManager.begin();

  const auto wakeupReason = isSleepSyncWake ? HalGPIO::WakeupReason::PowerButton : gpio.getWakeupReason();
#ifndef SIMULATOR
  const bool shortPressWakes = readWakeShortPressFromNvs();
  const bool keepLatchInSleep = readWakeKeepLatchFromNvs();
  // The sleep sync's watcher has already judged a sleep-sync wake's press.
  if (wakeupReason == HalGPIO::WakeupReason::PowerButton && !isSleepSyncWake &&
      !gpio.verifyPowerButtonWakeup(shortPressWakes, CrossPointSettings::POWER_BUTTON_LONG_PRESS_MS)) {
    LOG_DBG("MAIN", "Power-button wake not held through verification, sleeping");
    powerManager.startDeepSleep(gpio, keepLatchInSleep);
  }
#endif

#ifndef SIMULATOR
  const bool recoveryFirmwareMode = wakeupReason == HalGPIO::WakeupReason::PowerButton && !BoardConfig::isPaperMono() &&
                                    mappedInputManager.isPressed(MappedInputManager::Button::Up);
#else
  const bool recoveryFirmwareMode = false;
#endif

  halTiltSensor.begin();
  halClock.begin();
#ifndef SIMULATOR
  halClock.setNtpHooks(&WallClock::now, &WallClock::markNtpSynced);
  // Convert the RTC's UTC calendar without depending on the display timezone.
  uint16_t rtcYear;
  uint8_t rtcMonth, rtcDay, rtcHour, rtcMinute, rtcSecond;
  if (halClock.getReadingDateTime(rtcYear, rtcMonth, rtcDay, rtcHour, rtcMinute, rtcSecond)) {
    const int64_t rtcEpoch = HalClock::utcEpoch(rtcYear, rtcMonth, rtcDay, rtcHour, rtcMinute, rtcSecond);
    // Field check for the clock running minutes ahead between two NTP syncs (EEGO A4,
    // 0.1.0-alpha.1): this line says which clock ran ahead across the sleep or restart that
    // preceded this boot. A present chip wins over a system clock that drifted ahead of it.
    const int64_t systemEpoch = static_cast<int64_t>(time(nullptr));
    // Without an RTC chip, getReadingDateTime() returns the system clock itself: "chip absent"
    // then means the time after a deep sleep came from the ESP32's RC-clocked RTC timer.
    LOG_INF("CLK", "Boot clocks: system %lld, RTC chip %lld (system %+lld s, chip %s), reset %s",
            (long long)systemEpoch, (long long)rtcEpoch, (long long)(systemEpoch - rtcEpoch),
            halClock.isAvailable() ? "present" : "absent", resetReasonName(rawResetReason));
    trustedtime::adopt(rtcEpoch, halClock.isAvailable());
  } else {
    // The chip did not answer, or it answered with its low-voltage flag set (PCF8563 VL: its
    // time was lost, n° 25), or no chip and no set clock: its time is not adopted, and the
    // time after a deep sleep comes from the ESP32's own RTC timer, whose RC oscillator can
    // drift by percents. The next NTP sync writes the chip, which clears the flag.
    LOG_ERR("CLK", "Boot clocks: system %lld, RTC chip unreadable or its time lost (chip %s), reset %s",
            static_cast<long long>(time(nullptr)), halClock.isAvailable() ? "present" : "absent",
            resetReasonName(rawResetReason));
  }
#endif
  trustedtime::init();

#ifdef SIMULATOR
  LOG_INF("MAIN", "Device: Simulator");
#else
  LOG_INF("MAIN", "Device: %s", BoardConfig::ACTIVE.name);
#endif

  LOG_INF("BOOT", "Wake route: %s", wakeupRouteName(wakeupReason));
  wakePowerReleasePending = wakeupReason == HalGPIO::WakeupReason::PowerButton;
  if (wakePowerReleasePending) {
    mappedInputManager.suppressNextPowerRelease();
    mappedInputManager.suppressNextPowerConfirmRelease();
  }
  switch (wakeupReason) {
    case HalGPIO::WakeupReason::PowerButton:
      break;
    case HalGPIO::WakeupReason::AfterUSBPower:
#if FREEINK_DEVICE_EEGO_A4
      // Native-USB resets after flashing can report POWERON. Keep A4 awake
      // so a flash or USB Drive exit cannot immediately send it back to sleep.
      LOG_INF("BOOT", "AfterUSBPower route: continuing EEGO A4 boot");
      break;
#endif
      LOG_INF("BOOT", "AfterUSBPower route: returning to sleep");
      powerManager.startDeepSleep(gpio);
      return;
    case HalGPIO::WakeupReason::AfterFlash:
      // After flashing, just proceed to boot
      LOG_INF("BOOT", "AfterFlash route: continuing boot");
      break;
    case HalGPIO::WakeupReason::Other:
    default:
      LOG_INF("BOOT", "Other wake route: continuing boot");
      break;
  }

  // SD Card Initialization
  // We need 6 open files concurrently when parsing a new chapter
  if (!Storage.begin()) {
    auto description = StrId::STR_SD_START_FAILED;
#ifndef SIMULATOR
    switch (Storage.startupError()) {
      case HalStorage::StartupError::CardNotDetected:
      case HalStorage::StartupError::CardCommunicationFailure:
        description = StrId::STR_SD_NO_RESPONSE;
        break;
      case HalStorage::StartupError::VolumeMountFailed:
        description = StrId::STR_SD_MOUNT_FAILED;
        break;
      default:
        break;
    }
#endif
    LOG_ERR("MAIN", "SD card initialization failed: %s", I18n::getInstance().get(description));
    setupDisplayAndFonts(isSilentReboot, false, useReaderRenderStack);
    activityManager.goToFullScreenMessage(StrId::STR_SD_START_ERROR, description);
    return;
  }
  // Before anything reads or writes the data folder (MIG-2): the folders of an older
  // layout become /.orbitink here, or a cut migration is finished. The rescue mode (Up +
  // Power) skips it (BOOT-1): it must stay reachable on a card the migration cannot handle,
  // and an older firmware it installs gets the old layout back through switchBootImage.
  if (recoveryFirmwareMode) {
    LOG_INF("MIGR", "Rescue mode: data folder migration skipped");
  } else if (data_folders::migrateAtBoot().outcome == storage_migration::Outcome::Failed) {
    setupDisplayAndFonts(isSilentReboot, false, useReaderRenderStack);
    activityManager.goToFullScreenMessage(StrId::STR_DATA_FOLDER_ERROR, StrId::STR_DATA_FOLDER_ERROR_HINT);
    return;
  }
  if (!FilePublication::recoverAtBoot()) LOG_ERR("MAIN", "Interrupted SD transfer needs recovery");
  // Server certificate checks: bundle roots, roots learned before this sleep, SD card roots.
  server_trust::begin();
  logBootHeap("storage ready");
  display.startBegin();

  HalSystem::checkPanic();

  if (!PluginBundle::recoverPending()) LOG_ERR("PLUG", "Plugin install recovery pending");
  // I2C light capabilities must be known before settings validate saved gestures.
  // Apply brightness and wake policy only after the saved settings are loaded.
  Frontlight.initializeHardware();
  SETTINGS.loadFromFile();
  LocalTime::refresh();  // a summer-time change during sleep shows at once
  Diagnostics::applySettings();
#if FREEINK_DEVICE_EEGO_A4
  // Up + Down resets EEGO, so every boot must restore touch as the recovery path.
  SETTINGS.disableReaderTouchscreen = 0;
#endif
  pluginevents::refreshSubscriptions();
  Storage.installDateTimeCallback(&SETTINGS.clockUtcOffsetQ);
  // Restore an approximate wall clock on cold boot (RTC-less devices) and track the
  // power era used to correct queued reading-stats timestamps at sync time.
  WallClock::initAtBoot();
  APP_STATE.loadFromFile();
#ifdef SIMULATOR
  prepareSimulatorSmokeState();
#endif
  mirrorWakeShortPressToNvs();
  // Needs SETTINGS for the clock's UTC offset, so it cannot run any earlier.
  Diagnostics::recordStart(sleepSyncBoot                             ? "SleepSync"
                           : isSleepSyncWake                         ? "SleepSyncWake"
                           : (isSilentReboot && isValidSilentTarget) ? silentRestartRouteName(snapshotTarget)
                                                                     : wakeupRouteName(wakeupReason));
  const bool isSleepWake = wakeupReason == HalGPIO::WakeupReason::PowerButton;
  I18N.begin(SETTINGS.languageCode);
  HyphenationPackStore::begin();
  // Normal boot store deferral adapted from Sichroteph/YACP commit
  // 20af8aee8d3e1d560456753b08d1f52e5488621f (MIT). Accessors load these
  // stores when Home, reader bookkeeping, or sync actually need them.
  // KOReader Sync never targets the server BookOrbit Sync already sends positions to.
  KOREADER_STORE.setReservedServer([] { return BOOKORBIT_STORE.getBaseUrl(); });
  if (!isNetworkResume) {
    Dictionary::isValidDictionary();
  } else {
    // Network sessions load the stores they read before Wi-Fi claims the heap.
    if (snapshotTarget == static_cast<uint32_t>(NetworkBootTarget::KOREADER_SYNC) ||
        snapshotTarget == static_cast<uint32_t>(NetworkBootTarget::KOREADER_AUTH) ||
        snapshotTarget == static_cast<uint32_t>(NetworkBootTarget::FILE_TRANSFER)) {
      KOREADER_STORE.loadFromFile();
    }
    if (snapshotTarget == static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_SYNC) ||
        snapshotTarget == static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_SLEEP_SYNC) ||
        snapshotTarget == static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_DOWNLOAD) ||
        snapshotTarget == static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_CATALOG) ||
        snapshotTarget == static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_HOME_REFRESH) ||
        snapshotTarget == static_cast<uint32_t>(NetworkBootTarget::FILE_TRANSFER)) {
      BOOKORBIT_STORE.loadFromFile();
    }
  }
  UITheme::getInstance().reload();
  ButtonNavigator::setMappedInputManager(mappedInputManager);
  logBootHeap("boot state ready");
  // Silent restarts are invisible recovery steps, so they always retain the
  // current light state rather than applying wake or schedule policy.
  const bool wasLightOnBeforeSleep =
      isSilentReboot && isValidSilentTarget && hasRestartFrontlight ? restartFrontlightOn : SETTINGS.frontlightOn != 0;
  const bool preserveLightAcrossRestart = FrontlightSchedule::shouldPreserveLightAcrossRestart(isSilentReboot);
  bool restoreLightOn = FrontlightSchedule::shouldRestoreLightOnStart(
      preserveLightAcrossRestart, SETTINGS.frontlightRestoreOnWake != 0, wasLightOnBeforeSleep);
  if (FrontlightSchedule::shouldApplyOnWakeSchedule(preserveLightAcrossRestart, SETTINGS.frontlightRestoreOnWake != 0,
                                                    wasLightOnBeforeSleep) &&
      FrontlightSchedule::hasCompleteWindow(SETTINGS.frontlightScheduleEnabled != 0, SETTINGS.frontlightScheduleStart,
                                            SETTINGS.frontlightScheduleEnd)) {
    uint8_t utcHour = 0;
    uint8_t utcMinute = 0;
    if (halClock.getTime(utcHour, utcMinute)) {
      const uint16_t localTimeOfDay = FrontlightSchedule::localTimeOfDay(utcHour, utcMinute, SETTINGS.clockUtcOffsetQ);
      restoreLightOn = FrontlightSchedule::containsTimeOfDay(SETTINGS.frontlightScheduleStart,
                                                             SETTINGS.frontlightScheduleEnd, localTimeOfDay);
    } else {
      restoreLightOn = false;
    }
  }
  // The sleep sync runs while the device looks asleep; the light went out with it.
  if (sleepSyncBoot) restoreLightOn = false;
  LOG_DBG("LIGHT", "Frontlight boot state: %s (silent=%d)", restoreLightOn ? "on" : "off", isSilentReboot ? 1 : 0);
  Frontlight.begin(SETTINGS.frontlightBrightness, SETTINGS.frontlightWarmth, restoreLightOn);

  if (recoveryFirmwareMode) {
    LOG_INF("MAIN", "Recovery firmware mode (UP + POWER held at boot)");
  }

  LOG_DBG("MAIN", "Starting OrbitInk version %s", AppVersion::version());
  logMemoryStats("Boot");

  // Resolve the single boot-presentation decision. Skipping the splash also
  // skips the panel-clearing pass and the X3 initial-full-sync arming (see
  // HalDisplay::begin), so the first paint is FAST_REFRESH (~500ms) over the
  // retained frame and input dispatches against a visible UI.
  if (APP_STATE.quickLockResumePending) {
    // A timeout wake starts an unlocked session. Keep this separate from the
    // persisted short Power-button wake policy used before settings load.
    APP_STATE.quickLockResumePending = false;
    APP_STATE.quickLockRestoreFrontlight = false;
    APP_STATE.saveToFile();
  }
  // A boot-screen folder or an explicitly selected BMP opts a reader into
  // seeing its boot image after a power-button wake as well as a cold boot.
  // Without either, retain the fast splashless resume path.
  bool hasBootScreenDirectory = false;
  bool hasPinnedBootScreen = false;
  if (SETTINGS.customBootscreenEnabled && isSleepWake && !APP_STATE.showBootScreen) {
    std::string bootScreenDirectory;
    hasBootScreenDirectory = ImageFolderIndex::resolveBootScreenDirectory(bootScreenDirectory);
    hasPinnedBootScreen = !APP_STATE.favoriteBootImagePath.empty() &&
                          FsHelpers::hasBmpExtension(APP_STATE.favoriteBootImagePath) &&
                          Storage.exists(APP_STATE.favoriteBootImagePath.c_str());
  }
  const bool skipSplashOnWake =
      isSleepWake && !APP_STATE.showBootScreen && !hasBootScreenDirectory && !hasPinnedBootScreen;
  const BootResume resume = isNetworkResume    ? BootResume::Network
                            : isSilentReboot   ? BootResume::Silent
                            : skipSplashOnWake ? BootResume::SplashlessWake
                                               : BootResume::Splash;
  const bool shouldRestoreSleepFrame = resume == BootResume::SplashlessWake && Storage.exists(SLEEP_FRAME_FILE);
  bool allowFastInitialReaderRefresh = false;
  // A retained page is useful opening feedback even when a fast refresh is unavailable.
  bool quickResumeFrameVisible = false;

  setupDisplayAndFonts(SleepWakePolicy::shouldInitializeSeamlessly(resume, false, false), resume != BootResume::Network,
                       useReaderRenderStack);
  logBootHeap("display and font resolver ready");

  switch (resume) {
    case BootResume::Silent:
      // Splash skipped: the routing block below picks the target activity; the
      // panel keeps showing the pre-reboot popup until that first paint lands.
      break;
    case BootResume::Network:
      LOG_INF("BOOT", "Minimal network boot ready: target=%lu free=%u maxAlloc=%u",
              static_cast<unsigned long>(snapshotTarget), ESP.getFreeHeap(), ESP.getMaxAllocHeap());
      break;
    case BootResume::SplashlessWake:
      // One-shot flag: re-arm the splash for the next ordinary boot. Save
      // before any painting so a hang in the blocking paint path can't strand
      // us in a splashless-with-no-frame loop on the next boot.
      APP_STATE.showBootScreen = true;
      APP_STATE.saveToFile();
      if (shouldRestoreSleepFrame && loadSleepFrameBuffer()) {
        quickResumeFrameVisible = true;
#ifndef SIMULATOR
        if (display.restoreVisibleFrame()) {
          // Quick Resume left this exact frame on the glass. Rebuild the panel's
          // old-image plane so the first Home/reader paint only drives changed
          // pixels, including removal of the sleep moon.
          allowFastInitialReaderRefresh = true;
        }
#endif
      }
      break;
    case BootResume::Splash:
      activityManager.goToBoot();
      break;
  }

  if (recoveryFirmwareMode) {
    // Skip normal home/reader routing: jump straight into the SD firmware picker.
    activityManager.replaceActivity(
        std::make_unique<SdFirmwareUpdateActivity>(renderer, mappedInputManager, /*recoveryMode=*/true));
  } else if (rebootedFromPanic) {
    // If we rebooted from a panic, go to crash report screen to show the panic info
    activityManager.goToCrashReport();
  } else if (resume == BootResume::Network) {
    bool launched = false;
    switch (static_cast<NetworkBootTarget>(snapshotTarget)) {
      case NetworkBootTarget::OTA: {
        auto otaActivity = makeUniqueNoThrow<OtaUpdateActivity>(renderer, mappedInputManager);
        if (otaActivity) {
          activityManager.replaceActivity(std::move(otaActivity));
          launched = true;
        } else {
          LOG_ERR("MAIN", "OOM: OTA activity after minimal boot (free=%u maxAlloc=%u)", ESP.getFreeHeap(),
                  ESP.getMaxAllocHeap());
        }
        break;
      }
      case NetworkBootTarget::OPDS:
        launched = activityManager.goToOpdsServer(snapshotPayload, true);
        break;
      case NetworkBootTarget::PLUGINS:
        launched = activityManager.goToPlugins(true);
        break;
      case NetworkBootTarget::KOREADER_SYNC:
        launched = startGlobalSyncProgress(true, decodeKOReaderSyncOrientation(snapshotPayload));
        break;
      case NetworkBootTarget::BOOKORBIT_SYNC:
        launched = startGlobalBookOrbitSync(true, snapshotPayload);
        break;
      case NetworkBootTarget::BOOKORBIT_SLEEP_SYNC:
        launched = startBookOrbitSleepSync(snapshotPayload);
        break;
      case NetworkBootTarget::BOOKORBIT_DOWNLOAD:
        launched = activityManager.goToBookOrbitCatalog(/*networkBootReady=*/true, /*resumeDownload=*/true);
        break;
      case NetworkBootTarget::BOOKORBIT_CATALOG:
        launched = activityManager.goToBookOrbitCatalog(/*networkBootReady=*/true);
        break;
      case NetworkBootTarget::BOOKORBIT_HOME_REFRESH: {
        if ((snapshotPayload & BOOKORBIT_HOME_REFRESH_PAYLOAD_LIBRARY_CURRENT) != 0) {
          library::restoreLibraryIndexAfterSleep();
        }
        auto refresh = makeUniqueNoThrow<BookOrbitHomeRefreshActivity>(renderer, mappedInputManager);
        if (refresh) {
          activityManager.replaceActivity(std::move(refresh));
          launched = true;
        } else {
          LOG_ERR("MAIN", "OOM: BookOrbit Home refresh after minimal boot (free=%u maxAlloc=%u)", ESP.getFreeHeap(),
                  ESP.getMaxAllocHeap());
        }
        break;
      }
      case NetworkBootTarget::KOREADER_AUTH: {
        const auto mode =
            snapshotPayload == 1 ? KOReaderAuthActivity::Mode::SIGN_UP : KOReaderAuthActivity::Mode::AUTHENTICATE;
        auto authActivity = makeUniqueNoThrow<KOReaderAuthActivity>(renderer, mappedInputManager, mode);
        if (authActivity) {
          activityManager.replaceActivity(std::move(authActivity));
          launched = true;
        } else {
          LOG_ERR("MAIN", "OOM: KOReader auth activity after minimal boot (free=%u maxAlloc=%u)", ESP.getFreeHeap(),
                  ESP.getMaxAllocHeap());
        }
        break;
      }
      case NetworkBootTarget::FILE_TRANSFER:
        launched = activityManager.resumeFileTransferFromNetworkBoot(snapshotPayload);
        break;
      case NetworkBootTarget::DOWNLOAD_ASSETS: {
        if (!AssetDownloadActivity::validBootPayload(snapshotPayload)) break;
        auto assets = makeUniqueNoThrow<AssetDownloadActivity>(renderer, mappedInputManager, snapshotPayload);
        if (assets) {
          activityManager.replaceActivity(std::move(assets));
          launched = true;
        } else {
          LOG_ERR("MAIN", "OOM: asset downloads after minimal boot");
        }
        break;
      }
      case NetworkBootTarget::MANAGE_FONTS: {
        auto fontsActivity = makeUniqueNoThrow<FontDownloadActivity>(renderer, mappedInputManager);
        if (fontsActivity) {
          activityManager.replaceActivity(std::move(fontsActivity));
          launched = true;
        } else {
          LOG_ERR("MAIN", "OOM: Manage Fonts activity after minimal boot (free=%u maxAlloc=%u)", ESP.getFreeHeap(),
                  ESP.getMaxAllocHeap());
        }
        break;
      }
    }
    if (!launched && sleepSyncBoot) {
      // Nothing could be synced after all: complete the sleep it was postponing.
      LOG_ERR("MAIN", "BookOrbit sleep sync could not start; sleeping");
      completeSleepAfterSleepSync();
    } else if (!launched) {
      LOG_ERR("MAIN", "Minimal network boot target failed; returning home");
      silentRestart();
    }
  } else if (resume == BootResume::Silent && snapshotTarget == SILENT_REBOOT_TARGET_HOME &&
             snapshotPayload == static_cast<uint32_t>(SilentLanding::Library)) {
    activityManager.goToLibraryTab();
  } else if (resume == BootResume::Silent && snapshotTarget == SILENT_REBOOT_TARGET_HOME &&
             snapshotPayload == static_cast<uint32_t>(SilentLanding::Settings)) {
    activityManager.goToSettings();
  } else if (resume == BootResume::Silent && snapshotTarget == SILENT_REBOOT_TARGET_HOME &&
             snapshotPayload == static_cast<uint32_t>(SilentLanding::BookOrbit)) {
    activityManager.goToBookOrbitHub();
  } else if (resume == BootResume::Silent && snapshotTarget == SILENT_REBOOT_TARGET_HOME &&
             APP_STATE.pendingOverlayResume.returnsToBookList()) {
    if (APP_STATE.pendingOverlayResume.origin == PendingOverlayOrigin::Library) {
      activityManager.goToLibrary();
    } else {
      activityManager.goToFileBrowser(APP_STATE.pendingOverlayResume.fileBrowserPath);
    }
  } else if (resume == BootResume::Silent && snapshotTarget == SILENT_REBOOT_TARGET_READER &&
             !APP_STATE.openEpubPath.empty()) {
    activityManager.goToReader(APP_STATE.openEpubPath, false, false, cleanImageBaseOnEntry);
  } else if (resume == BootResume::Silent) {
    // target == home (or reader with no open book): land on home — don't fall
    // through to the sleep-wake "resume reader" logic, which fires on stale
    // openEpubPath + lastSleepFromReader from a prior session.
    // HALF refresh: the same single-pass clean transition used by network screens.
    activityManager.goHome(HomeMenuItem::NONE, HalDisplay::HALF_REFRESH);
  } else if (APP_STATE.openEpubPath.empty() || !APP_STATE.lastSleepFromReader ||
             mappedInputManager.isPressed(MappedInputManager::Button::Back) || APP_STATE.readerActivityLoadCount > 0) {
    // Boot to home screen if no book is open, last sleep was not from reader, back button is held, or reader activity
    // crashed (indicated by readerActivityLoadCount > 0)
    // After the boot logo, Home's first paint is a clean refresh: a fast one left the logo's
    // grays printed through the dark reading card (beta.3 A4 report D3).
    activityManager.goHome(HomeMenuItem::NONE,
                           resume == BootResume::Splash ? HalDisplay::HALF_REFRESH : HalDisplay::FAST_REFRESH);
  } else {
    // Clear app state to avoid getting into a boot loop if the epub doesn't load
    const auto path = APP_STATE.openEpubPath;
    APP_STATE.openEpubPath = "";
    APP_STATE.readerActivityLoadCount++;
    APP_STATE.saveToFile();
    activityManager.goToReader(path, false, allowFastInitialReaderRefresh, false, quickResumeFrameVisible);
  }

  // The sleep sync paints nothing: the sleep screen stays on the panel.
  if ((resume == BootResume::Silent || resume == BootResume::Network) && !sleepSyncBoot) {
    // Block until the first paint physically completes. refreshDisplay()
    // waits on the panel BUSY pin so when this returns the user can see the
    // new activity. Without the wait, an edge captured by gpio.update()
    // during boot dispatches against an invisible Home and the default
    // selectorIndex=0 opens the most-recent book.
    activityManager.requestUpdateAndWait();
    // Absorb any button held at this point into currentState as a non-edge:
    // two gpio.update() calls separated by > InputManager's 5ms debounce
    // transition the held bit through lastDebounceTime into currentState
    // without setting pressedEvents, so the first loop()'s own gpio.update()
    // sees state == currentState and emits nothing.
    gpio.update();
    delay(10);
    gpio.update();
  }

#ifndef SIMULATOR
  gpio.startButtonCapture();
#endif
  allowSleepAt = millis() + 2000;
}

// Adapted from Justin Mitchell, CrossPoint #4494. The A4 driver keeps panel
// power on for 500 ms after a completed refresh, regardless of input activity.
static void idleDisplayWhileAwake() {
#if FREEINK_DEVICE_EEGO_A4
  RenderLock lock(RenderLock::Mode::Try);
  if (lock.ownsLock()) display.controllerIdle();
#endif
}

// Idle input wait at low clock. Buttons wake it at once through their ISR; touch
// has no interrupt on e.g. the EEGO A4, so touch boards poll more often. Kept here
// rather than in HalPowerManager, which the simulator replaces with its own.
static constexpr uint32_t IDLE_INPUT_WAIT_MS = 20;

void loop() {
  static unsigned long maxLoopDuration = 0;
  const unsigned long loopStartTime = millis();
  static unsigned long lastMemPrint = 0;

  // The BookOrbit sleep sync runs whole inside its activity's first loop() and ends in
  // deep sleep or in a wake restart. None of the routing below applies to a device the
  // user sees asleep: the wake watcher alone answers Power.
  if (sleepSyncBoot) {
    activityManager.loop();
    return;
  }
  Diagnostics::service();
  LocalTime::serviceLoop();
  TouchPresence::serviceLoop();
#ifndef SIMULATOR
  // A background SNTP sync set the system clock: set the chip too, since boot prefers it.
  if (trustedtime::takeSynced()) halClock.writeChipFromSystemClock();
#endif
  // Keep release suppression in the mapped-input layer in sync with every
  // hardware input frame. A shortcut may open an activity that never queries
  // the originating button, so its one-shot release guard must still expire.
  mappedInputManager.update();
#ifdef SIMULATOR
  simulatorHomeKeyInput.update();
#endif
  if (activityManager.requiresExclusiveStorageLoop()) {
    // USB Drive owns the USB PHY and raw SD card. Keep the normal serial
    // transfer handler suspended with the other filesystem users.
    activityManager.loop();
    idleDisplayWhileAwake();
#ifdef SIMULATOR
    // Let storage-handoff smoke checks advance while normal app work is paused.
    runSimulatorSmokeTestTick();
#endif
    if (activityManager.preventAutoSleep()) {
      powerManager.setPowerSaving(false);
      delay(10);
    } else {
      // No host is active, so a slower loop is safe. The activity itself times
      // out the raw-storage handoff rather than entering deep sleep detached.
      powerManager.setPowerSaving(true);
      delay(50);
    }
    return;
  }

  if (!buttonShortcutController.isQuickLocked()) {
    halTiltSensor.update(SETTINGS.tiltPageTurn, SETTINGS.tiltPageTurnDirection, SETTINGS.orientation,
                         activityManager.isReaderActivity(), SETTINGS.tiltSensitivity);
  }

  // ROM logging works even when Arduino Serial reports no connected listener.
  if ((Serial || FREEINK_LOG_TRANSPORT == FREEINK_LOG_TRANSPORT_ROM_PRINTF) && millis() - lastMemPrint >= 10000) {
    logMemoryStats("Periodic");
    lastMemPrint = millis();
  }

  const auto usbResult = buttonShortcutController.isQuickLocked()
                             ? UsbSerialFileTransfer::ProcessResult::None
                             : UsbSerialFileTransfer::process(activityManager.isHomeActivity());
  if (usbResult == UsbSerialFileTransfer::ProcessResult::ScreenshotRequested) {
    RenderLock lock;
    const uint32_t bufferSize = display.getBufferSize();
    logSerial.printf("SCREENSHOT_START:%d\n", bufferSize);
    uint8_t* buf = display.getFrameBuffer();
    logSerial.write(buf, bufferSize);
    logSerial.printf("SCREENSHOT_END\n");
  }

  // Notify the active activity before global shortcut and gesture routes consume
  // the input and skip its loop() for this frame.
  const bool userInputReceived =
      gpio.wasAnyPressed() || gpio.wasAnyReleased() || gpio.wasTouchActivity() || halTiltSensor.hadActivity();
  // Match upstream after all input sources have been sampled, before shortcut returns.
  idleDisplayWhileAwake();

  // Check for any user activity (button press or release) or active background work
  static unsigned long lastActivityTime = millis();
  const bool transitionWasAborted = storageTransitionAborted.exchange(false, std::memory_order_relaxed);
  if (userInputReceived || activityManager.preventAutoSleep() || transitionWasAborted ||
      usbResult == UsbSerialFileTransfer::ProcessResult::SyncActivity) {
    lastActivityTime = millis();         // Reset inactivity timer
    powerManager.setPowerSaving(false);  // Restore normal CPU frequency on user activity
  }
  if (userInputReceived) {
    activityManager.notifyUserInput();
  }

  // Let wake continue as soon as its hold has been verified. The release can
  // arrive after setup, so consume that one input frame rather than making it
  // a page turn, refresh, or other short power-button action.
  if (wakePowerReleasePending && !gpio.isPressed(HalGPIO::BTN_POWER)) {
    wakePowerReleasePending = false;
    return;
  }

  const bool modalOwnsInput = activityManager.blocksGlobalInput();

  // Keep Power + Down screenshot-only. The configurable chord below uses Up,
  // so it cannot replace or double-fire this one. The controller consumes both
  // release orders even when an open modal blocks the screenshot itself.
  const bool screenshotActionBlocked = modalOwnsInput || buttonShortcutController.isQuickLocked();
  const auto screenshotChordResult = buttonShortcutController.updatePowerDown(
      gpio.isPressed(HalGPIO::BTN_POWER), gpio.isPressed(HalGPIO::BTN_DOWN), screenshotActionBlocked);
  if (screenshotChordResult.event == ButtonShortcutController::Event::Screenshot) {
    RenderLock lock;
    ScreenshotUtil::takeScreenshot(renderer);
  }
  if (screenshotChordResult.consumeInput) {
    return;
  }

#if !FREEINK_DEVICE_EEGO_A4
  const bool touchscreenEscapeHatch = !modalOwnsInput && !buttonShortcutController.isQuickLocked() && gpio.hasTouch() &&
                                      SETTINGS.disableReaderTouchscreen && activityManager.isReaderActivity();
  const auto sideButtonShortcutResult = buttonShortcutController.updateUpDown(
      mappedInputManager.buttonSampleTime(), gpio.isPressed(HalGPIO::BTN_UP), gpio.isPressed(HalGPIO::BTN_DOWN),
      configuredSideButtonChordAction(), touchscreenEscapeHatch, modalOwnsInput);
  if (dispatchButtonShortcut(sideButtonShortcutResult) || sideButtonShortcutResult.consumeInput) {
    lastActivityTime = millis();
    return;
  }
#endif

  const bool powerPressed = gpio.isPressed(HalGPIO::BTN_POWER);
  const bool chordButtonPressed = gpio.isPressed(HalGPIO::BTN_UP);
  const bool shortPowerRelease = gpio.wasReleased(HalGPIO::BTN_POWER) &&
                                 gpio.getPowerButtonHeldTime() < SETTINGS.getPowerButtonLongPressDuration();
  const bool quickLockOnShortPower =
      shortPowerRelease && SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::QUICK_LOCK;
  const auto shortcutResult = buttonShortcutController.update(
      mappedInputManager.buttonSampleTime(), powerPressed, chordButtonPressed, shortPowerRelease, quickLockOnShortPower,
      configuredChordAction(), modalOwnsInput);
  if (dispatchButtonShortcut(shortcutResult)) {
    lastActivityTime = millis();
    return;
  }

  if (buttonShortcutController.isQuickLocked()) {
    const bool longPowerPressed =
        powerPressed && gpio.getPowerButtonHeldTime() >= SETTINGS.getPowerButtonLongPressDuration();
    if (buttonShortcutController.tryUnlockLongPower(mappedInputManager.buttonSampleTime(), longPowerPressed)) {
      notifyQuickLockChanged();
      lastActivityTime = millis();
      return;
    }
    if (buttonShortcutController.tryUnlockSide(
            mappedInputManager.buttonSampleTime(), mappedInputManager.isPressed(MappedInputManager::Button::Up),
            mappedInputManager.wasPressed(MappedInputManager::Button::Up),
            mappedInputManager.wasReleased(MappedInputManager::Button::Up),
            SETTINGS.sideButtonUpLong != CrossPointSettings::IGNORE,
            mappedInputManager.isPressed(MappedInputManager::Button::Down),
            mappedInputManager.wasPressed(MappedInputManager::Button::Down),
            mappedInputManager.wasReleased(MappedInputManager::Button::Down),
            SETTINGS.sideButtonDownLong != CrossPointSettings::IGNORE, ReaderUtils::SKIP_HOLD_MS)) {
      notifyQuickLockChanged();
      lastActivityTime = millis();
      return;
    }
    if (buttonShortcutController.tryUnlockFront(
            mappedInputManager.buttonSampleTime(), mappedInputManager.isPressed(MappedInputManager::Button::Left),
            mappedInputManager.wasPressed(MappedInputManager::Button::Left),
            mappedInputManager.wasReleased(MappedInputManager::Button::Left),
            mappedInputManager.isPressed(MappedInputManager::Button::Right),
            mappedInputManager.wasPressed(MappedInputManager::Button::Right),
            mappedInputManager.wasReleased(MappedInputManager::Button::Right), ReaderUtils::SKIP_HOLD_MS)) {
      mappedInputManager.suppressNextFrontRelease(MappedInputManager::Button::Left);
      mappedInputManager.suppressNextFrontRelease(MappedInputManager::Button::Right);
      notifyQuickLockChanged();
      lastActivityTime = millis();
      return;
    }
    if (handleX4ProHomeKeyQuickLockUnlock()) {
      lastActivityTime = millis();
      return;
    }
    if (activityManager.handleQuickLockUnlock(buttonShortcutController.quickLockTrigger())) {
      lastActivityTime = millis();
      return;
    }
    const unsigned long sleepTimeoutMs = SETTINGS.getSleepTimeoutMs();
    if (sleepTimeoutMs > 0 && buttonShortcutController.shouldQuickLockSleep(millis(), sleepTimeoutMs)) {
      LOG_DBG("SLP", "Quick Lock timeout triggered after %lu ms", sleepTimeoutMs);
      APP_STATE.quickLockResumePending = true;
      enterDeepSleep(true);
      // The simulator's deep sleep returns, unlike hardware. Keep its next
      // test loop from treating the marker as a real reboot resume.
#ifdef SIMULATOR
      APP_STATE.quickLockResumePending = false;
#endif
      lastActivityTime = millis();
    }
    mappedInputManager.clearInjectedReleases();
    return;
  }

  // The entire chord is consumed until both buttons are released, so the
  // Power release cannot also run its ordinary short-press action.
  if (shortcutResult.consumeInput) return;

#ifdef SIMULATOR
  if (gpio.consumeSimulatorSleepRequest()) {
    enterDeepSleep();
    lastActivityTime = millis();
    return;
  }
#endif
  // Home-key taps are consumed until their single- or double-tap action is
  // known.
  if (handleX4ProHomeKeyShortcuts()) {
    // Simulator Home-key events bypass HalGPIO's raw touch activity signal.
    activityManager.notifyUserInput();
    return;
  }

  // Background work (a download, a sync) finishes first: the timer stays due meanwhile.
  if (!activityManager.preventAutoSleep() && SleepTimer::takeDue(millis())) {
    LOG_INF("SLP", "Sleep timer fired");
    enterDeepSleep(true);
    lastActivityTime = millis();  // the simulator's deep sleep returns
    return;
  }

  const unsigned long sleepTimeoutMs = SETTINGS.getSleepTimeoutMs();
  if (sleepTimeoutMs > 0 && millis() - lastActivityTime >= sleepTimeoutMs) {
    LOG_DBG("SLP", "Auto-sleep triggered after %lu ms of inactivity", sleepTimeoutMs);
    enterDeepSleep(true);
    // This should never be hit as `enterDeepSleep` calls esp_deep_sleep_start
    // In the simulator, deep sleep is a no-op and returns — reset the timer so
    // the main loop does not immediately re-trigger auto-sleep.
    lastActivityTime = millis();
    return;
  }

  // Do not feed the wake gesture into getPowerButtonAction(). In particular,
  // the release edge can otherwise run the configured short/long Power action
  // in the same loop that arms the post-wake guard.
  if (!powerButtonReleasedSinceWake) {
    if (!gpio.isPressed(HalGPIO::BTN_POWER)) {
      powerButtonReleasedSinceWake = true;
    }
  } else if (millis() >= allowSleepAt) {
    const auto powerAction = getPowerButtonAction();
    if (powerAction == CrossPointSettings::SHORT_PWRBTN::QUICK_LOCK) {
      const bool longPower = gpio.getPowerButtonHeldTime() >= SETTINGS.getPowerButtonLongPressDuration();
      if (handleGlobalPowerButtonAction(powerAction,
                                        longPower ? QuickLockTrigger::LongPower : QuickLockTrigger::ShortPower)) {
        lastActivityTime = millis();
        return;
      }
    } else if (dispatchShortcutAction(powerAction)) {
      lastActivityTime = millis();
      return;
    }
  }

  // Refresh the battery icon when USB is plugged or unplugged.
  // Placed after sleep guards so we never queue a render that won't be processed.
  if (gpio.wasUsbStateChanged()) {
    activityManager.requestUpdate();
  }

  // While on external power the percent climbs with no user interaction to
  // repaint it (gauge boards like the X4 Pro report SoC continuously), so poll
  // for a change once a minute. Off-charger the percent moves too slowly to
  // justify unsolicited e-ink refreshes.
#ifdef SIMULATOR
  const bool usbConnected = gpio.isUsbConnected();
#else
  const bool usbConnected = gpio.isUsbConnectedCached();
#endif
  if (usbConnected) {
    static unsigned long lastBatteryPollTime = 0UL;
    static uint16_t lastBatteryPercent = 0xFFFF;
    if (millis() - lastBatteryPollTime >= 60000UL) {
      lastBatteryPollTime = millis();
      const uint16_t percent = powerManager.getBatteryPercentage();
      if (lastBatteryPercent != 0xFFFF && percent != lastBatteryPercent) {
        activityManager.requestUpdate();
      }
      lastBatteryPercent = percent;
    }
  }

  // Background delivery must not hold up text entry or wait for a screen
  // refresh after input was sampled: a stale touch-down can become a false hold.
  if (!activityManager.isReaderActivity() && !activityManager.hasActivityNamed("KeyboardEntry")) {
    RenderLock lock(RenderLock::Mode::Try);
    if (lock.ownsLock()) pluginevents::pollOnline();
  }
  const unsigned long activityStartTime = millis();
  activityManager.loop();
  // A delayed Home event is valid for this activity dispatch only. If an
  // unrelated gesture took priority, do not carry it into the next activity.
  mappedInputManager.clearDeferredHomeGesture();
  const unsigned long activityDuration = millis() - activityStartTime;
  // A blocking activity (for example an OPDS download) is not idle time.
  lastActivityTime += activityDuration;

#ifdef SIMULATOR
  runSimulatorSmokeTestTick();
#endif

  const unsigned long loopDuration = millis() - loopStartTime;
  if (loopDuration > maxLoopDuration) {
    maxLoopDuration = loopDuration;
    if (maxLoopDuration > 50) {
      LOG_DBG("LOOP", "New max loop duration: %lu ms (activity: %lu ms)", maxLoopDuration, activityDuration);
      (void)activityDuration;
    }
  }

  // Add delay at the end of the loop to prevent tight spinning
  // When an activity requests skip loop delay (e.g., webserver running), use yield() for faster response
  // Otherwise, use longer delay to save power
  const auto waitForInput = [](const uint32_t timeoutMs) {
#ifdef SIMULATOR
    delay(timeoutMs);
#else
    // Wake before decoding/debouncing input, without raising the idle clock
    // or running the whole main loop more often while the device is untouched.
    if (gpio.waitForInput(timeoutMs)) powerManager.setPowerSaving(false);
#endif
  };
  const uint8_t inputPollDelayMs = activityManager.inputPollDelayMs();
  bool skipLoopDelay = false;
  {
    // Reader scheduling inspects state also owned by the render task. Never wait
    // here: the input loop must stay available while a page is being rendered.
    RenderLock lock(RenderLock::Mode::Try);
    if (!lock.ownsLock()) {
      // Continue polling at the activity's rate while its screen is drawn.
      waitForInput(inputPollDelayMs);
      return;
    }
    skipLoopDelay = activityManager.skipLoopDelay();
  }
  if (skipLoopDelay) {
    powerManager.setPowerSaving(false);  // Make sure we're at full performance when skipLoopDelay is requested
    yield();                             // Give FreeRTOS a chance to run tasks, but return immediately
  } else {
    if (millis() - lastActivityTime >= HalPowerManager::IDLE_POWER_SAVING_MS) {
      // If we've been inactive for a while, increase the delay to save power
      powerManager.setPowerSaving(true);  // Lower CPU frequency after extended inactivity
      waitForInput(IDLE_INPUT_WAIT_MS);
    } else {
      // Short delay to prevent tight loop while still being responsive
      waitForInput(inputPollDelayMs);
    }
  }
}
