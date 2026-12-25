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

#ifndef SIMULATOR
#include <esp_heap_caps.h>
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
#include "GlobalInputRouter.h"
#include "HyphenationPackStore.h"
#include "KOReaderCredentialStore.h"
#include "MappedInputManager.h"
#include "OpdsServerStore.h"
#include "RecentBooksStore.h"
#include "SdCardFontSystem.h"
#include "SilentRestart.h"
#include "SleepSequence.h"
#include "UiFonts.h"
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
#include "platform/BootDiagnostics.h"
#include "platform/UsbSerialJtagHandoff.h"
#include "reading/ReadingStatsUtils.h"
#include "reading/StatsBackup.h"
#include "util/PluginBundle.h"
#include "util/SleepTimer.h"
#ifdef SIMULATOR
#include <SimulatorLifecycle.h>

#include "simulator/SimulatorHomeKeyInput.h"
#include "simulator/SimulatorSmokeTest.h"
#endif
#include "util/BatteryDiagnosticLog.h"
#include "util/BookUpdateMigration.h"
#include "util/BootRescue.h"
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
// A held power button can span deep-sleep wake and the first main-loop frame.
// Do not treat that wake gesture as an in-session shortcut until it has been released.
static bool powerButtonReleasedSinceWake = false;
// Wake can continue once its hold has been verified. Swallow the release that
// ends that wake gesture so it cannot become an in-session button action.
static bool wakePowerReleasePending = false;

static void logBootHeap(const char* stage) {
  LOG_DBG("BOOTMEM", "%s: free=%u maxAlloc=%u", stage, ESP.getFreeHeap(), ESP.getMaxAllocHeap());
}

// Retain only a successfully reconciled Library across real deep-sleep wakes and
// across this firmware's own silent restarts (network boots, heap-defrag and
// page-build restarts), which would otherwise rescan the whole card on the next
// Library visit. Consume the pair on every boot, including resets that preserve
// RTC memory.
RTC_NOINIT_ATTR library::ScanSleepToken libraryScanSleepToken;

// Crashes in a row at start-up (util/BootRescue.h).
static RTC_NOINIT_ATTR BootRescue::CrashRecord bootCrashRecord;
static unsigned long bootDoneAt = 0;
static bool bootProvenWorking = false;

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
  metrics::add(metrics::Counter::SilentRestarts, startSilentRestartCount(resetReason == ESP_RST_POWERON));
}
constexpr uint32_t NETWORK_RENDER_TASK_STACK_BYTES = 8192;
// FreeType's anti-aliased rasterizer reserves a 16 KiB scratch pool on its
// caller's stack. Scalable fonts are S3-only, so leave C3's constrained reader
// stack unchanged and give S3 reader renders room for their normal call frames.
constexpr uint32_t READER_RENDER_TASK_STACK_BYTES = FREEINK_MCU_S3 || FREEINK_MCU_S31 ? 24576 : 16384;

// How the device is coming back to life, resolved once at boot. Both resume
// flows suppress the splash and leave the panel holding its pre-boot frame; a
// plain boot shows the splash. See setup() for the resolution.
using BootResume = SleepWakePolicy::Resume;

static std::atomic<bool> storageTransitionAborted{false};

void queueStorageSaveAlert() {
  LOG_ERR("MAIN", "SD save failed; automatic storage transition cancelled");
  snprintf(APP_STATE.pendingAlertTitle, sizeof(APP_STATE.pendingAlertTitle), "%s", tr(STR_SD_CARD));
  snprintf(APP_STATE.pendingAlertBody, sizeof(APP_STATE.pendingAlertBody), "%s\n%s", tr(STR_ERROR_GENERAL_FAILURE),
           tr(STR_CHECK_SERIAL_OUTPUT));
  APP_STATE.pendingAlertGoHomeOnBack.store(false, std::memory_order_relaxed);
  APP_STATE.hasPendingAlert.store(true, std::memory_order_release);
  storageTransitionAborted.store(true, std::memory_order_relaxed);
}

bool syncStorageBeforeTransition() {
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
    clearSilentRebootToken();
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
  armSilentRebootToken(SilentRebootKind::Restart, target, payload, Frontlight.isOn());
  // Counted only once the restart can no longer be cancelled (Diagnostics > silent restarts).
  countSilentRestart();
  if (restoreUsbSerial) handoffUsbOtgToSerialJtag();
  ESP.restart();
  return true;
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

  insertUiFonts(renderer);
  // Network screens can return Home without another reboot. Keep the lookup
  // callback available for the next reader, without loading font data here.
  sdFontSystem.begin(renderer, loadReaderResources);
  if (!loadReaderResources) {
    LOG_DBG("MAIN", "Deferring SD reader fonts for minimal network boot");
  }
  // Startup notices and minimal-network screens use translated UI text too.
  filenameFontSystem.ensureLoaded(renderer);
}

// Serial logging, with the USB CDC queues that Web Serial transfers rely on.
static void beginSerialLog() {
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
}

// Adopts the RTC chip's time when it can be trusted, then starts trusted time.
static void adoptBootClock([[maybe_unused]] const esp_reset_reason_t rawResetReason) {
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
}

// Whether this wake goes on booting: a wake on USB power goes back to sleep, except on
// the A4 and the Metalio 4 Plus.
static bool continueAfterWakeRoute(const HalGPIO::WakeupReason wakeupReason) {
  switch (wakeupReason) {
    case HalGPIO::WakeupReason::PowerButton:
      break;
    case HalGPIO::WakeupReason::AfterUSBPower:
#if FREEINK_DEVICE_EEGO_A4 || FREEINK_DEVICE_METALIO_EINK4_PLUS
      // Native-USB resets after flashing can report POWERON. Keep A4 awake
      // so a flash or USB Drive exit cannot immediately send it back to sleep.
      // The Metalio 4 Plus never starts on USB alone: its power key was pressed.
      LOG_INF("BOOT", "AfterUSBPower route: continuing boot");
      break;
#endif
      LOG_INF("BOOT", "AfterUSBPower route: returning to sleep");
      powerManager.startDeepSleep(gpio);
      return false;
    case HalGPIO::WakeupReason::AfterFlash:
      // After flashing, just proceed to boot
      LOG_INF("BOOT", "AfterFlash route: continuing boot");
      break;
    case HalGPIO::WakeupReason::Other:
    default:
      LOG_INF("BOOT", "Other wake route: continuing boot");
      break;
  }
  return true;
}

// The SD card, the data folder migration, interrupted transfers and server trust. False
// when the boot ends on an error screen.
static bool initStorage(const bool recoveryFirmwareMode, const bool isSilentReboot, const bool useReaderRenderStack) {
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
    return false;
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
    return false;
  }
  if (!FilePublication::recoverAtBoot()) LOG_ERR("MAIN", "Interrupted SD transfer needs recovery");
  // Server certificate checks: bundle roots, roots learned before this sleep, SD card roots.
  server_trust::begin();
  logBootHeap("storage ready");
  return true;
}

// Settings and session state, with what depends on them first.
static void loadSettingsAndState() {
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
}

// Language, hyphenation, theme, and the stores a network boot reads before Wi-Fi.
static void loadBootStores(const bool isNetworkResume, const uint32_t snapshotTarget) {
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
}

// Whether the light comes back on with this boot.
static bool frontlightOnAtBoot(const bool isSilentReboot, const bool isValidSilentTarget,
                               const bool hasRestartFrontlight, const bool restartFrontlightOn) {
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
  return restoreLightOn;
}

// Whether a power-button wake resumes without the boot splash.
static bool wakeSkipsSplash(const bool isSleepWake) {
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
  return skipSplashOnWake;
}

// Opens the screen a minimal network boot was started for. False when it could not start.
static bool launchNetworkBootTarget(const uint32_t snapshotTarget, const uint32_t snapshotPayload) {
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
  return launched;
}

// Picks the first screen: rescue, crash report, network target, silent-restart landing,
// Home, or the book that was open.
static void routeFirstScreen(const bool recoveryFirmwareMode, const bool rebootedFromPanic, const BootResume resume,
                             const uint32_t snapshotTarget, const uint32_t snapshotPayload,
                             const bool cleanImageBaseOnEntry, const bool allowFastInitialReaderRefresh,
                             const bool quickResumeFrameVisible) {
  if (recoveryFirmwareMode) {
    // Skip normal home/reader routing: jump straight into the SD firmware picker.
    activityManager.replaceActivity(
        std::make_unique<SdFirmwareUpdateActivity>(renderer, mappedInputManager, /*recoveryMode=*/true));
  } else if (rebootedFromPanic) {
    // If we rebooted from a panic, go to crash report screen to show the panic info
    activityManager.goToCrashReport();
  } else if (resume == BootResume::Network) {
    const bool launched = launchNetworkBootTarget(snapshotTarget, snapshotPayload);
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
}

void setup() {
#ifdef SIMULATOR
  restoreSilentRebootTokenAfterSimulatorRestart();
#endif
  BoardConfig::holdPowerRails();
#ifdef ORBITINK_PSRAM_MALLOC_THRESHOLD
  // Before any other allocation: plain allocations of this size and above go to PSRAM first
  // (platformio.ini says why, and on which reader).
  heap_caps_malloc_extmem_enable(ORBITINK_PSRAM_MALLOC_THRESHOLD);
#endif

  const esp_reset_reason_t rawResetReason = esp_reset_reason();
  // First thing after the reset reason: a crash anywhere later in this boot must count.
  const uint32_t crashesInARow = BootRescue::noteBoot(bootCrashRecord, isCrashReset(rawResetReason));
  startDiagnosticsCounters(rawResetReason);
  if (rawResetReason != ESP_RST_DEEPSLEEP && !(rawResetReason == ESP_RST_SW && silentRebootTokenArmed())) {
    ProgressBookIterator::resetLegacyLookups();
  }
  const esp_sleep_wakeup_cause_t rawWakeupCause = esp_sleep_get_wakeup_cause();
  if (libraryScanSleepToken.consume(rawResetReason == ESP_RST_DEEPSLEEP ||
                                    (rawResetReason == ESP_RST_SW && silentRebootTokenArmed()))) {
    library::restoreLibraryIndexAfterSleep();
  }

  beginSerialLog();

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
  const SilentRebootToken token = takeSilentRebootToken();
  const bool isSilentReboot = token.isSilentReboot;
  // Power was pressed during the BookOrbit sleep sync: this boot is the wake it stands for.
  const bool isSleepSyncWake = token.isSleepSyncWake;
  const bool hasRestartFrontlight = token.hasRestartFrontlight;
  const bool restartFrontlightOn = token.restartFrontlightOn;
  const bool isValidSilentTarget = token.isValidTarget;
  const uint32_t snapshotTarget = token.target;
  const uint32_t snapshotPayload = token.payload;
  const bool cleanImageBaseOnEntry =
      snapshotTarget == SILENT_REBOOT_TARGET_READER && (snapshotPayload & SILENT_REBOOT_READER_CLEAN_IMAGE_BASE) != 0;
  const bool isNetworkResume = snapshotTarget >= static_cast<uint32_t>(NetworkBootTarget::OTA);
  sleepSyncBoot = snapshotTarget == static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_SLEEP_SYNC);
  // Network screens need the reader-sized render stack on S3, including OTA
  // and KOReader Auth after their Wi-Fi child completes. C3 retains the smaller
  // network stack to preserve internal RAM.
  const bool useReaderRenderStack = !isNetworkResume || FREEINK_MCU_S3 || FREEINK_MCU_S31;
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
  const bool wokenByPower = wakeupReason == HalGPIO::WakeupReason::PowerButton;
  // Only the Power wake check above has read the keys so far.
  if (!isSilentReboot && !wokenByPower) gpio.update();
  const bool recoveryFirmwareMode =
      BootRescue::crashedTooOften(crashesInARow) ||
      (!BoardConfig::isPaperMono() &&
       BootRescue::keysAskForRescue(isSilentReboot, wokenByPower, gpio.isPressed(HalGPIO::BTN_POWER),
                                    mappedInputManager.isPressed(MappedInputManager::Button::Up)));
#else
  const bool recoveryFirmwareMode = BootRescue::crashedTooOften(crashesInARow);
#endif

  halTiltSensor.begin();
  halClock.begin();
  adoptBootClock(rawResetReason);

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
  if (!continueAfterWakeRoute(wakeupReason)) return;

  if (!initStorage(recoveryFirmwareMode, isSilentReboot, useReaderRenderStack)) return;
  display.startBegin();

  HalSystem::checkPanic();

  loadSettingsAndState();
  // Needs SETTINGS for the clock's UTC offset, so it cannot run any earlier.
  Diagnostics::recordStart(sleepSyncBoot                             ? "SleepSync"
                           : isSleepSyncWake                         ? "SleepSyncWake"
                           : (isSilentReboot && isValidSilentTarget) ? silentRestartRouteName(snapshotTarget)
                                                                     : wakeupRouteName(wakeupReason));
  const bool isSleepWake = wakeupReason == HalGPIO::WakeupReason::PowerButton;
  loadBootStores(isNetworkResume, snapshotTarget);
  const bool restoreLightOn =
      frontlightOnAtBoot(isSilentReboot, isValidSilentTarget, hasRestartFrontlight, restartFrontlightOn);
  LOG_DBG("LIGHT", "Frontlight boot state: %s (silent=%d)", restoreLightOn ? "on" : "off", isSilentReboot ? 1 : 0);
  Frontlight.begin(SETTINGS.frontlightBrightness, SETTINGS.frontlightWarmth, restoreLightOn);

  if (recoveryFirmwareMode) {
    LOG_INF("MAIN", "Recovery firmware mode (%s)",
            BootRescue::crashedTooOften(crashesInARow) ? "repeated crashes at boot" : "UP + POWER held at boot");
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
  const bool skipSplashOnWake = wakeSkipsSplash(isSleepWake);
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

  routeFirstScreen(recoveryFirmwareMode, rebootedFromPanic, resume, snapshotTarget, snapshotPayload,
                   cleanImageBaseOnEntry, allowFastInitialReaderRefresh, quickResumeFrameVisible);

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
  bootDoneAt = millis();
  allowSleepAt = bootDoneAt + 2000;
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

  if (!bootProvenWorking && loopStartTime - bootDoneAt >= BootRescue::WORKING_AFTER_MS) {
    bootProvenWorking = true;
    BootRescue::store(bootCrashRecord, 0);
  }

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
