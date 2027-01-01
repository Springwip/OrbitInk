#include <HalDisplay.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <Logging.h>
#include <TraceTiming.h>
#include <XteinkDetect.h>

#include "HalSpiBus.h"

#if !defined(SIMULATOR)
#include <nvs.h>

#if FREEINK_DEVICE_METALIO_EINK4_PLUS
#include <driver/EpdiyDriver.h>
#endif

#include "VcomNvs.h"
#endif

namespace {
// Some SDK revisions omit the optional Quick Resume baseline restore API.
// Keep this check dependent on the display type so those revisions still build.
template <typename Display>
bool restoreVisibleFrameIfSupported(Display& display) {
  if constexpr (requires { display.restoreVisibleFrame(); }) {
    return display.restoreVisibleFrame();
  }
  // Older SDK revisions rely on the normal wake refresh instead.
  return false;
}

template <typename Display>
void setReaderRefreshIfSupported(Display& display, bool reading) {
  if constexpr (requires { display.setReaderRefresh(reading); }) display.setReaderRefresh(reading);
}

template <typename Display>
bool retainedGrayscaleOverlayIfSupported(Display& display, uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                                         bool restore) {
  if constexpr (requires { display.displayRetainedGrayscaleOverlay(x, y, width, height, restore); }) {
    return display.displayRetainedGrayscaleOverlay(x, y, width, height, restore);
  }
  return false;
}
}  // namespace

// Global HalDisplay instance
HalDisplay display;

HalDisplay::HalDisplay() : einkDisplay(EPD_SCLK, EPD_MOSI, EPD_CS, EPD_DC, EPD_RST, EPD_BUSY) {}

HalDisplay::~HalDisplay() {}

void HalDisplay::startBegin() {}

void HalDisplay::beginHardware() {
  HalSpiBus::Lock spiLock;
#ifndef SIMULATOR
  freeink::applyXteinkDisplayController();
#endif
  einkDisplay.begin();
  hardwareReady = true;
}

void HalDisplay::begin(bool seamless) {
#ifndef SIMULATOR
  if (beginDone) {
    xSemaphoreTake(beginDone, portMAX_DELAY);
    beginDone = nullptr;
  }
#endif
  if (!hardwareReady) beginHardware();
  HalSpiBus::Lock spiLock;
  if (seamless) {
    // Defuse the SDK's X3 _x3InitialFullSyncsRemaining counter (no-op on X4)
    // so the first paint isn't promoted to FULL (~770ms). Skips the wakeup-
    // gated requestResync() below for the same reason.
    einkDisplay.skipInitialResync();
    return;
  }
  // Request resync after specific wakeup events to ensure clean display state.
  const auto wakeupReason = gpio.getWakeupReason();
  if (wakeupReason == HalGPIO::WakeupReason::PowerButton || wakeupReason == HalGPIO::WakeupReason::AfterFlash ||
      wakeupReason == HalGPIO::WakeupReason::Other) {
    einkDisplay.requestResync();
  }
}

void HalDisplay::clearScreen(uint8_t color) const { einkDisplay.clearScreen(color); }

void HalDisplay::drawImage(const uint8_t* imageData, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                           bool fromProgmem) const {
  einkDisplay.drawImage(imageData, x, y, w, h, fromProgmem);
}

void HalDisplay::drawImageTransparent(const uint8_t* imageData, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                                      bool fromProgmem) const {
  einkDisplay.drawImageTransparent(imageData, x, y, w, h, fromProgmem);
}

EInkDisplay::RefreshMode convertRefreshMode(HalDisplay::RefreshMode mode) {
#if ORBITINK_COMPLETE_REFRESHES
  // The black and white reference build (metalio_eink4plus-bw): the full table, for every frame.
  if (mode == HalDisplay::FAST_REFRESH) return EInkDisplay::HALF_REFRESH;
#endif
  switch (mode) {
    case HalDisplay::FULL_REFRESH:
      return EInkDisplay::FULL_REFRESH;
    case HalDisplay::HALF_REFRESH:
      return EInkDisplay::HALF_REFRESH;
    case HalDisplay::FAST_REFRESH:
    default:
      return EInkDisplay::FAST_REFRESH;
  }
}

namespace {
// The Metalio E-Ink 4 Plus's driver treats full and half refreshes alike: a full one asks for more.
void askDeepClean([[maybe_unused]] const HalDisplay::RefreshMode mode) {
#if !defined(SIMULATOR) && FREEINK_DEVICE_METALIO_EINK4_PLUS
  if (mode == HalDisplay::FULL_REFRESH) freeink::epdiyCleanDeeply();
#endif
}

// Held through a refresh. The CPU feeds the 4 Plus's panel line by line, whoever asks for the
// frame: at the low clock every line comes late and the frame is cut.
class PanelSpeed {
#if !defined(SIMULATOR) && FREEINK_DEVICE_METALIO_EINK4_PLUS
 public:
  PanelSpeed() {
    if (!powerManager.fullSpeed())
      LOG_ERR("GFX", "Refresh with the CPU at %lu MHz", static_cast<unsigned long>(getCpuFrequencyMhz()));
  }

 private:
  HalPowerManager::Lock lock_;
#else
 public:
  PanelSpeed() {}
#endif
};
}  // namespace

void HalDisplay::displayBuffer(HalDisplay::RefreshMode mode, bool turnOffScreen) {
  trace::Span traceSpan(trace::Phase::Refresh);
  const PanelSpeed panelSpeed;
  HalSpiBus::Lock spiLock;
  askDeepClean(mode);

  einkDisplay.displayBuffer(convertRefreshMode(mode), turnOffScreen);
}

bool HalDisplay::displayGray16Image(const uint8_t* levels, const RefreshMode mode, const bool turnOffScreen) {
  const PanelSpeed panelSpeed;
  trace::Span traceSpan(trace::Phase::Refresh);
  HalSpiBus::Lock spiLock;
  askDeepClean(mode);
  return einkDisplay.displayGray16Image(levels, turnOffScreen, mode == RefreshMode::FAST_REFRESH);
}

bool HalDisplay::settleGreys([[maybe_unused]] const bool mayClean) {
  const PanelSpeed panelSpeed;
#if !defined(SIMULATOR) && FREEINK_DEVICE_METALIO_EINK4_PLUS
  trace::Span traceSpan(trace::Phase::Refresh);
  HalSpiBus::Lock spiLock;
  // A frame that failed is drawn again first; if it fails once more, the greys wait too.
  if (freeink::epdiyRedrawFailed()) return true;
  return health().failedFrames == 0 && freeink::epdiySettleGrays(mayClean);
#else
  return false;
#endif
}

HalDisplay::Health HalDisplay::health() const {
#if !defined(SIMULATOR) && FREEINK_DEVICE_METALIO_EINK4_PLUS
  const freeink::EpdiyStatus status = freeink::epdiyStatus();
  return {status.ready, status.failedFrames, status.totalFailed, status.lastError};
#else
  return {};
#endif
}

void HalDisplay::prepareRefresh() {
#if !defined(SIMULATOR) && FREEINK_DEVICE_METALIO_EINK4_PLUS
  freeink::epdiyPowerOnAhead();
#endif
}

void HalDisplay::displayProgressFrame() {
#if !defined(SIMULATOR) && FREEINK_DEVICE_EEGO_A4
  trace::Span traceSpan(trace::Phase::Refresh);
  HalSpiBus::Lock spiLock;
  // The whole panel: the A4 driver sends the complete frame either way.
  einkDisplay.displayWindow(0, 0, DISPLAY_WIDTH, DISPLAY_HEIGHT);
#else
  displayBuffer(RefreshMode::FAST_REFRESH);
#endif
}

bool HalDisplay::canRefreshBesideGrays() const { return einkDisplay.canUpdateGrayscaleWindow(); }

bool HalDisplay::refreshBesideGrays(const uint16_t x, const uint16_t y, const uint16_t w, const uint16_t h) {
  const PanelSpeed panelSpeed;
  trace::Span traceSpan(trace::Phase::Refresh);
  HalSpiBus::Lock spiLock;
  return einkDisplay.displayGrayscaleWindow(x, y, w, h);
}

void HalDisplay::setInverted(bool inverted) {
  HalSpiBus::Lock spiLock;
  einkDisplay.setInverted(inverted);
}

bool HalDisplay::restoreVisibleFrame() {
#ifdef SIMULATOR
  return false;
#else
  HalSpiBus::Lock spiLock;
  return restoreVisibleFrameIfSupported(einkDisplay);
#endif
}

void HalDisplay::displayBufferAsync(HalDisplay::RefreshMode mode) {
  const PanelSpeed panelSpeed;
  einkDisplay.displayBufferAsyncNoShadow(convertRefreshMode(mode));
}

void HalDisplay::waitRefreshComplete() {
  trace::Span traceSpan(trace::Phase::Refresh);
  einkDisplay.waitRefreshComplete();
}

bool HalDisplay::supportsAsyncRefresh() const { return einkDisplay.supportsAsyncRefresh(); }

// The Metalio E-Ink 4 Plus grays: text antialiasing and pictures in the reader. The SDK
// checked them on a real device, OrbitInk has not yet. Set to 0 for black and white.
#ifndef ORBITINK_METALIO_GRAYSCALE
#define ORBITINK_METALIO_GRAYSCALE 1
#endif

HalDisplay::GrayscaleCapabilities HalDisplay::grayscaleCapabilities(GrayscaleMode mode) const {
#if ORBITINK_DEVICE_METALIO_EINK4PLUS && !ORBITINK_METALIO_GRAYSCALE
  return {};
#endif
  return einkDisplay.grayscaleCapabilities(mode);
}

bool HalDisplay::supportsAsyncGrayscaleBase() const { return grayscaleCapabilities().asyncBase; }

bool HalDisplay::displayGrayscaleBase(GrayscaleMode mode, RefreshMode fallback, bool turnOffScreen) {
  const PanelSpeed panelSpeed;
  trace::Span traceSpan(trace::Phase::Refresh);
  HalSpiBus::Lock spiLock;
  askDeepClean(fallback);
  return einkDisplay.displayGrayscaleBase(mode, convertRefreshMode(fallback), turnOffScreen);
}

void HalDisplay::refreshDisplay(HalDisplay::RefreshMode mode, bool turnOffScreen) {
  const PanelSpeed panelSpeed;
  trace::Span traceSpan(trace::Phase::Refresh);
  HalSpiBus::Lock spiLock;

  einkDisplay.refreshDisplay(convertRefreshMode(mode), turnOffScreen);
}

void HalDisplay::setReaderRefresh(bool reading) {
#ifndef SIMULATOR
  // Drivers without reader-specific waveforms ignore the hint.
  setReaderRefreshIfSupported(einkDisplay, reading);
#else
  (void)reading;
#endif
}

void HalDisplay::setOverlayFullTone(bool fullTone) { einkDisplay.setOverlayFullTone(fullTone); }

bool HalDisplay::displayRetainedGrayscaleOverlay(uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                                                 bool restore) {
  trace::Span traceSpan(trace::Phase::Refresh);
  HalSpiBus::Lock spiLock;
  return retainedGrayscaleOverlayIfSupported(einkDisplay, x, y, width, height, restore);
}

bool HalDisplay::isInverted() const { return einkDisplay.isInverted(); }

void HalDisplay::deepSleep() {
  const PanelSpeed panelSpeed;
  HalSpiBus::Lock spiLock;
  einkDisplay.deepSleep();
}

#if !defined(SIMULATOR) && FREEINK_DEVICE_EEGO_A4
namespace {
// The SDK's VCOM history, read and reset through lib/hal/VcomNvs.h (its layout and write
// order). A layout change reads as "incomplete" and the attempt budget below bounds the cost.
constexpr uint8_t SDK_VCOM_READINGS = vcom_nvs::READINGS;
using SdkVcomHistory = vcom_nvs::History;
using vcom_nvs::median3;

// OrbitInk's own count of measurements run. A failed run (about 9.3 s with the panel
// powered) records nothing, so stop after twice the readings needed.
constexpr char VCOM_ATTEMPTS_NAMESPACE[] = "orbitink_vcom";
constexpr char VCOM_ATTEMPTS_KEY[] = "attempts";
constexpr uint8_t MAX_VCOM_ATTEMPTS = 2 * SDK_VCOM_READINGS;

SdkVcomHistory sdkVcomHistory() {
  SdkVcomHistory history{};
  nvs_handle_t handle;
  if (nvs_open(vcom_nvs::SDK_NAMESPACE, NVS_READONLY, &handle) != ESP_OK) return history;
  if (!vcom_nvs::load(handle, history)) history = {};
  nvs_close(handle);
  return history;
}

uint8_t sdkVcomReadings() { return sdkVcomHistory().count; }

uint8_t vcomAttempts() {
  nvs_handle_t handle;
  if (nvs_open(VCOM_ATTEMPTS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK) return 0;
  uint8_t attempts = 0;
  if (nvs_get_u8(handle, VCOM_ATTEMPTS_KEY, &attempts) != ESP_OK) attempts = 0;
  nvs_close(handle);
  return attempts;
}

bool storeVcomAttempts(const uint8_t attempts) {
  nvs_handle_t handle;
  if (nvs_open(VCOM_ATTEMPTS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) return false;
  const bool stored = nvs_set_u8(handle, VCOM_ATTEMPTS_KEY, attempts) == ESP_OK && nvs_commit(handle) == ESP_OK;
  nvs_close(handle);
  return stored;
}
}  // namespace
#endif

bool HalDisplay::vcomCalibrationDue() const {
#if !defined(SIMULATOR) && FREEINK_DEVICE_EEGO_A4
  return sdkVcomReadings() < SDK_VCOM_READINGS && vcomAttempts() < MAX_VCOM_ATTEMPTS;
#else
  return false;
#endif
}

void HalDisplay::calibrateVcom() {
#if !defined(SIMULATOR) && FREEINK_DEVICE_EEGO_A4
  const uint8_t attempts = vcomAttempts() + 1;
  // Count the attempt first: a measurement that hangs or resets the board must not
  // be retried on every sleep.
  if (!storeVcomAttempts(attempts)) {
    LOG_ERR("DISP", "Could not record VCOM attempt; skipping measurement");
    return;
  }
  const uint8_t before = sdkVcomReadings();
  const unsigned long start = millis();
  {
    HalSpiBus::Lock spiLock;
    einkDisplay.refreshVcom();
  }
  const uint8_t after = sdkVcomReadings();
  if (after > before) {
    LOG_INF("DISP", "VCOM measured in %lu ms: %u/%u readings (attempt %u)", millis() - start, after, SDK_VCOM_READINGS,
            attempts);
  } else {
    LOG_ERR("DISP", "VCOM measurement rejected after %lu ms: %u/%u readings (attempt %u/%u)", millis() - start, after,
            SDK_VCOM_READINGS, attempts, MAX_VCOM_ATTEMPTS);
  }
#endif
}

#if !defined(SIMULATOR) && FREEINK_DEVICE_EEGO_A4
HalDisplay::VcomRecord HalDisplay::vcomRecord() const {
  const SdkVcomHistory history = sdkVcomHistory();
  VcomRecord record;
  record.readings = history.count;
  record.newest = history.count ? history.readings[0] : 0;
  record.inUse =
      history.count == SDK_VCOM_READINGS ? median3(history.readings[0], history.readings[1], history.readings[2]) : 0;
  record.attempts = vcomAttempts();
  return record;
}

uint8_t HalDisplay::calibrateVcomNow() {
  const unsigned long start = millis();
  uint8_t median = 0;
  {
    HalSpiBus::Lock spiLock;
    median = einkDisplay.calibrateVcom();
  }
  if (median) {
    LOG_INF("DISP", "VCOM calibrated in %lu ms: 0x%02X (median of 3)", millis() - start, median);
  } else {
    LOG_ERR("DISP", "VCOM calibration failed after %lu ms; the previous value stays", millis() - start);
  }
  return median;
}

bool HalDisplay::resetVcomToFactory() {
  // Attempts first: a cut between the two leaves either the old history (nothing changed
  // for the panel) or an empty one that the sleep-time measurement fills again.
  if (!storeVcomAttempts(0)) {
    LOG_ERR("DISP", "Could not reset the VCOM attempt count; history kept");
    return false;
  }
  nvs_handle_t handle;
  if (nvs_open(vcom_nvs::SDK_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) {
    LOG_ERR("DISP", "Could not open the VCOM history");
    return false;
  }
  const bool cleared = vcom_nvs::clear(handle);
  nvs_close(handle);
  if (cleared) {
    LOG_INF("DISP", "VCOM history cleared: stock value from the next start, measured again at sleep");
  } else {
    LOG_ERR("DISP", "Could not clear the VCOM history");
  }
  return cleared;
}
#endif

uint8_t* HalDisplay::getFrameBuffer() const { return einkDisplay.getFrameBuffer(); }

uint8_t* HalDisplay::lendFrameBufferStorage(uint32_t* sizeOut) { return einkDisplay.lendBuildStorage(sizeOut); }

void HalDisplay::returnFrameBufferStorage() { einkDisplay.returnBuildStorage(); }

void HalDisplay::copyGrayscaleBuffers(const uint8_t* lsbBuffer, const uint8_t* msbBuffer) {
  einkDisplay.copyGrayscaleBuffers(lsbBuffer, msbBuffer);
}

void HalDisplay::displayGrayscaleBase(RefreshMode fallback, bool turnOffScreen) {
  const PanelSpeed panelSpeed;
  HalSpiBus::Lock spiLock;
  askDeepClean(fallback);
  einkDisplay.displayGrayscaleBase(convertRefreshMode(fallback), turnOffScreen);
}

void HalDisplay::preconditionGrayscale() { einkDisplay.preconditionGrayscale(); }

void HalDisplay::preconditionGrayscale(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
  einkDisplay.preconditionGrayscale(x, y, w, h);
}

void HalDisplay::copyGrayscaleLsbBuffers(const uint8_t* lsbBuffer) { einkDisplay.copyGrayscaleLsbBuffers(lsbBuffer); }

void HalDisplay::copyGrayscaleMsbBuffers(const uint8_t* msbBuffer) { einkDisplay.copyGrayscaleMsbBuffers(msbBuffer); }

void HalDisplay::cleanupGrayscaleBuffers(const uint8_t* bwBuffer) { einkDisplay.cleanupGrayscaleBuffers(bwBuffer); }

void HalDisplay::displayGrayBuffer(bool turnOffScreen) {
  const PanelSpeed panelSpeed;
  HalSpiBus::Lock spiLock;
  einkDisplay.displayGrayBuffer(turnOffScreen);
}

namespace {
// Host work for one display call. It lives on that call's stack: clear the hook before leaving.
struct IdleWork {
  void (*run)(void* ctx);
  void* ctx;
  bool ran = false;

  static void hook(void* self) {
    auto* work = static_cast<IdleWork*>(self);
    work->ran = true;
    work->run(work->ctx);
  }
};
}  // namespace

bool HalDisplay::displayGrayBuffer(bool turnOffScreen, void (*idleWork)(void* ctx), void* ctx) {
  const PanelSpeed panelSpeed;
#if FREEINK_DEVICE_METALIO_EINK4_PLUS
  // Both cores and the PSRAM feed the panel during the refresh: the work waits for its end.
  displayGrayBuffer(turnOffScreen);
  if (!idleWork) return false;
  idleWork(ctx);
  return true;
#else
  IdleWork work{idleWork, ctx};
  HalSpiBus::Lock spiLock;
  // FreeInkDisplay clears the hook when this call returns, whichever way it returns.
  einkDisplay.setRefreshIdleHook(IdleWork::hook, &work);
  einkDisplay.displayGrayBuffer(turnOffScreen);
  return work.ran;
#endif
}

bool HalDisplay::displayBuffer(RefreshMode mode, void (*idleWork)(void* ctx), void* ctx) {
  trace::Span traceSpan(trace::Phase::Refresh);
  const PanelSpeed panelSpeed;
  IdleWork work{idleWork, ctx};
  HalSpiBus::Lock spiLock;
  askDeepClean(mode);
  einkDisplay.setRefreshIdleHook(IdleWork::hook, &work);
  einkDisplay.displayBuffer(convertRefreshMode(mode), false);
  einkDisplay.setRefreshIdleHook(nullptr, nullptr);
  return work.ran;
}

void HalDisplay::writeGrayscalePlaneStrip(bool lsbPlane, const uint8_t* rows, uint16_t yStart, uint16_t numRows) {
  HalSpiBus::Lock spiLock;
  einkDisplay.writeGrayscalePlaneStrip(lsbPlane ? EInkDisplay::GRAY_PLANE_LSB : EInkDisplay::GRAY_PLANE_MSB, rows,
                                       yStart, numRows);
}

bool HalDisplay::shouldSkipImageBlanking() const {
  // OrbitInk's extra white-image pass is redundant on UC8179. Its driver
  // always supports async display; the existing query also excludes inverted
  // output, a pending inversion transition, and an uninitialized driver.
  return BoardConfig::ACTIVE.displayController == BoardConfig::DisplayController::UC8179 &&
         einkDisplay.supportsAsyncRefresh();
}

bool HalDisplay::cleanRefreshCoversImages() const {
  // Uc8279cA4Driver::displayBw() sends old plane = new plane with the complete waveform.
  return BoardConfig::ACTIVE.displayController == BoardConfig::DisplayController::UC8279C;
}

bool HalDisplay::supportsStripGrayscale() const { return grayscaleCapabilities().stripUploads; }

const char* HalDisplay::getControllerName() const { return einkDisplay.getControllerName(); }

const char* HalDisplay::getPanelName() const { return einkDisplay.getPanelName(); }

uint16_t HalDisplay::getDisplayWidth() const { return einkDisplay.getDisplayWidth(); }

uint16_t HalDisplay::getDisplayHeight() const { return einkDisplay.getDisplayHeight(); }

uint16_t HalDisplay::getDisplayWidthBytes() const { return einkDisplay.getDisplayWidthBytes(); }

uint32_t HalDisplay::getBufferSize() const { return einkDisplay.getBufferSize(); }

bool HalDisplay::supportsDeferredGrayscaleBase() const {
#ifdef SIMULATOR
  return false;
#else
  return einkDisplay.supportsDeferredGrayscaleBase();
#endif
}

bool HalDisplay::displayGrayscaleBaseAsync(RefreshMode fallback) {
#ifdef SIMULATOR
  displayGrayscaleBase(fallback);
  return false;
#else
  HalSpiBus::Lock spiLock;
  return einkDisplay.displayGrayscaleBaseAsync(convertRefreshMode(fallback));
#endif
}

void HalDisplay::controllerIdle() {
#ifndef SIMULATOR
  HalSpiBus::Lock spiLock;
  einkDisplay.controllerIdle();
#endif
}

void HalDisplay::imageGrayLevels(uint8_t levels[4]) const { einkDisplay.imageGrayLevels(levels); }
