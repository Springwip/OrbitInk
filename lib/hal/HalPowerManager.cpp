#include "HalPowerManager.h"

#include <BoardConfig.h>
#include <Logging.h>
#include <PowerManager.h>
#include <WiFi.h>
#include <esp_sleep.h>
#include <soc/soc_caps.h>

#include <cassert>

#include "HalGPIO.h"

#if FREEINK_DRIVER_EPDIY
#include "HalDisplay.h"
#endif

#if FREEINK_DEVICE_EEGO_A4
#include <HalFrontlight.h>
#endif

HalPowerManager powerManager;  // Singleton instance

namespace {
void disableWiFiBeforeDeepSleep() {
  const wifi_mode_t wifiMode = WiFi.getMode();
  if (wifiMode == WIFI_MODE_NULL) {
    return;
  }

  LOG_DBG("PWR", "Disabling WiFi before deep sleep (mode=%d)", static_cast<int>(wifiMode));
  if (wifiMode & WIFI_MODE_AP) {
    WiFi.softAPdisconnect(true);
  }
  if (wifiMode & WIFI_MODE_STA) {
    WiFi.disconnect(true);
  }
  delay(30);
  WiFi.mode(WIFI_OFF);
  delay(30);
}
}  // namespace

// A change is checked, not trusted: a panel fed line by line at the low clock is cut on every frame.
static bool applyCpuClock(const int mhz) {
  for (int attempt = 0; attempt < 3; ++attempt) {
    if (setCpuFrequencyMhz(mhz) && static_cast<int>(getCpuFrequencyMhz()) == mhz) return true;
  }
  return false;
}

bool HalPowerManager::fullSpeed() const {
  return normalFreq > 0 && static_cast<int>(getCpuFrequencyMhz()) == normalFreq;
}

void HalPowerManager::begin() {
  if (BoardConfig::ACTIVE.batteryAdc >= 0) {
    pinMode(BoardConfig::ACTIVE.batteryAdc, INPUT);
  }
#if FREEINK_MCU_S31
  // The S31 boots at 240 MHz, too slow to feed the EPDiy panel stream (SDK
  // docs/metalio-eink4-plus-support.md). Runs before the display starts.
  constexpr uint32_t PANEL_CPU_MHZ = 320;
  if (!applyCpuClock(PANEL_CPU_MHZ))
    LOG_ERR("PWR", "CPU stays at %lu MHz", static_cast<unsigned long>(getCpuFrequencyMhz()));
#endif
  normalFreq = getCpuFrequencyMhz();
  modeMutex = xSemaphoreCreateMutex();
  assert(modeMutex != nullptr);
}

void HalPowerManager::setPowerSaving(bool enabled) {
  if (normalFreq <= 0) {
    return;  // invalid state
  }

  if (modeMutex != nullptr) {
    xSemaphoreTake(modeMutex, portMAX_DELAY);
  }

  // Wi-Fi can veto throttling, but it cannot veto restoring the normal clock.
  const bool throttle = enabled && lockCount == 0 && WiFi.getMode() == WIFI_MODE_NULL;
  if (throttle && !isLowPower) {
    LOG_DBG("PWR", "Going to low-power mode");
#if FREEINK_DRIVER_EPDIY
    // The CPU feeds this panel line by line: a refresh still running on its worker task
    // would fail at the low clock. No render can start meanwhile (it needs modeMutex).
    display.waitRefreshComplete();
#endif
    if (!applyCpuClock(LOW_POWER_FREQ)) {
      LOG_DBG("PWR", "Failed to set CPU frequency = %d MHz", LOW_POWER_FREQ);
      if (modeMutex != nullptr) {
        xSemaphoreGive(modeMutex);
      }
      return;
    }
    isLowPower = true;

  } else if (!throttle && isLowPower) {
    LOG_DBG("PWR", "Restoring normal CPU frequency");
    if (!applyCpuClock(normalFreq)) {
      // Still in low-power mode: the next Lock or the next loop tries again.
      LOG_ERR("PWR", "CPU stays at %lu MHz instead of %d", static_cast<unsigned long>(getCpuFrequencyMhz()),
              normalFreq);
      if (modeMutex != nullptr) {
        xSemaphoreGive(modeMutex);
      }
      return;
    }
    isLowPower = false;
  }

  if (modeMutex != nullptr) {
    xSemaphoreGive(modeMutex);
  }

  // Otherwise, no change needed
}

void HalPowerManager::startDeepSleep(HalGPIO& gpio, const bool keepPowerLatched) const {
#if FREEINK_DEVICE_EEGO_A4
  // The light and touch share I2C. Turn the light off before touch releases it.
  Frontlight.setOn(false);
  if (!gpio.prepareForDeepSleep()) LOG_ERR("PWR", "Touch sleep preparation failed");
#endif
  LOG_INF("PWR", "Deep sleep: power latch %s", keepPowerLatched ? "kept (clock keeps running)" : "released");
  disableWiFiBeforeDeepSleep();

#if FREEINK_DEVICE_METALIO_EINK4_PLUS
  // The power key sits on the I/O expander. Cut the power as the maker does (the clock chip
  // keeps the time); the next press is then a cold start. Order and fallback from the SDK
  // (docs/metalio-eink4-plus-support.md, "Startup and power").
#ifdef ENABLE_SERIAL_LOG
  logSerial.flush();
#endif
  freeink::metalioplus::powerOff();
  LOG_ERR("PWR", "Power switch did not answer, deep sleep instead");
#endif

#ifdef ENABLE_SERIAL_LOG
  // Tear down HWCDC so the host sees a clean disconnect and the peripheral
  // doesn't hold power domains that interfere with USB-powered GPIO wake.
  // logSerial is the raw HWCDC reference; Serial is the MySerialImpl proxy
  // (which doesn't expose end()). end() drops whatever is still queued, so send the
  // last lines first; flush() gives up at once when no host is attached.
  logSerial.flush();
  logSerial.end();
#endif

#if FREEINK_DEVICE_METALIO_EINK4_PLUS
  // The power cut above failed: sleep until the I/O expander reports a key.
  if (!freeink::metalioplus::prepareKeyWake()) freeink::metalioplus::waitForPowerKeyThenRestart();
  freeink::PowerManager::armWakeOnPins(1ULL << freeink::metalioplus::EXPANDER_INT_GPIO, /*wakeLow=*/true);
  freeink::PowerManager::deepSleep();
#else
#if !SOC_PM_SUPPORT_EXT1_WAKEUP
  // Release every configured battery latch. BoardConfig owns the pin mapping;
  // the collision guard prevents a stale/mismatched profile from driving a
  // display or SD bus pin low and holding it through sleep.
  // With keepPowerLatched the release is skipped entirely: the pins are left as they are
  // while awake (nothing else drives them), so the rail stays up, the ESP32 enters a real
  // deep sleep and the RTC timer keeps counting — wall-clock time survives. The cost is
  // standby current, hence the opt-in setting.
  //
  // The gate is a plain `if` on purpose. Selecting between two std::initializer_list
  // temporaries with `?:` is undefined behaviour: the list's backing array does not
  // outlive the conditional, GCC drops the stores into it as dead, and the loop then
  // reads uninitialized stack — the latch was never released, for either setting value.
  if (!keepPowerLatched) {
    for (const int8_t pin : {BoardConfig::ACTIVE.power.latch0, BoardConfig::ACTIVE.power.latch1}) {
      if (pin < 0 || BoardConfig::latchConflictsWithBus(pin)) continue;
      const auto latch = static_cast<gpio_num_t>(pin);
      gpio_set_direction(latch, GPIO_MODE_OUTPUT);
      gpio_set_level(latch, 0);
      gpio_hold_en(latch);
    }
  }
#else
  // Keep configured power latches asserted through deep sleep. The SDK isolates
  // GPIO pads before sleeping, so an unheld latch can float LOW once external
  // power is removed and turn a fast wake into a cold boot. This is deliberately
  // complementary to the C3 path above, where the battery latch must go LOW.
  for (const int8_t pin : {BoardConfig::ACTIVE.power.latch0, BoardConfig::ACTIVE.power.latch1}) {
    if (pin < 0 || BoardConfig::latchConflictsWithBus(pin)) continue;
    const auto latch = static_cast<gpio_num_t>(pin);
    gpio_hold_dis(latch);
    gpio_set_direction(latch, GPIO_MODE_OUTPUT);
    gpio_set_level(latch, 1);
    gpio_hold_en(latch);
  }
#endif

  // Cut the gated peripheral rails (touch/SD/EPD on boards like the Sticky) and
  // hold the enables off through deep sleep — otherwise the GT911 and SD card
  // stay powered all through "off" and drain the battery. No-op on boards with
  // no switched rails (X4/X3). Trade-off: no touch-to-wake; wake is the power
  // button. Must run after display.deepSleep() so the panel controller gets its
  // deep-sleep command while its rail is still up (enterDeepSleep() in main.cpp
  // guarantees that ordering).
  freeink::PowerManager::powerDownRailsForSleep();

  // The SDK convenience helper currently isolates every GPIO after arming the
  // wake source. On the ESP32-C3 that overwrites the power pin's sleep input
  // configuration, so short presses can be missed. Isolate first, then restore
  // and arm the board-configured power pin immediately before sleeping.
  freeink::PowerManager::waitForPowerButtonRelease();
  esp_sleep_config_gpio_isolate();
  freeink::PowerManager::armPowerButtonWakeup();
  gpio_deep_sleep_hold_en();
  esp_deep_sleep_start();
#endif
}

uint16_t HalPowerManager::getBatteryPercentage() const {
  static const BatteryMonitor battery;
  const bool hasGauge = BoardConfig::ACTIVE.batteryGauge.gaugeAddr != 0;
  const unsigned long now = millis();
  if (_batteryPollStarted && (now - _batteryLastPollMs) < BATTERY_POLL_MS) {
    return hasGauge ? _batteryCachedPercent : _batteryCachedPercent / 10;
  }

  _batteryLastPollMs = now;
  if (hasGauge) {
    _batteryPollStarted = true;
    uint16_t percent = 0;
    if (!battery.readPercentageChecked(percent)) {
      return _batteryCachedPercent;
    }
    _batteryCachedPercent = percent;
    _batteryKnown = true;
    return _batteryCachedPercent;
  }

  // Smooth once per poll, independent of how many times the UI measures or draws it.
  const uint16_t percent = battery.readPercentage();
  if (!_batteryPollStarted) {
    _batteryCachedPercent = 10 * percent;
  } else {
    _batteryCachedPercent = (_batteryCachedPercent * 9 + percent * 10) / 10;
  }
  _batteryPollStarted = true;
  _batteryKnown = true;
  return _batteryCachedPercent / 10;
}

#if ORBITINK_BATTERY_DIAG_LOG
bool HalPowerManager::getBatteryDiagnostics(BatteryDiagnostics& out, const ChargerStatus* observed) const {
  // Function-local like getBatteryPercentage()'s: BoardConfig::ACTIVE is only
  // resolved once HalGPIO::begin() has run the X3/X4 probe, so a file-scope
  // instance could be constructed against an unresolved profile.
  static const BatteryMonitor battery;
  const auto status = observed ? *observed : battery.readStatus();
  if (!status.supported) {
    LOG_ERR("PWR", "Battery diagnostics unsupported on this board");
    return false;
  }
  out.soc = status.percentage;
  out.millivolts = status.millivolts;
  out.charging = status.charging;
  out.socKnown = status.percentageKnown;
  out.millivoltsKnown = status.millivoltsKnown;
  out.chargingKnown = status.chargingKnown;
  out.externalPower = status.externalPower;
  out.externalPowerKnown = status.externalPowerKnown;
  out.chargeComplete = status.chargeComplete;
  out.chargeCompleteKnown = status.chargeCompleteKnown;
  out.chargerStatus = status.chargerStatus;
  out.displayedKnown = _batteryPollStarted;
  out.displayedPercent =
      BoardConfig::ACTIVE.batteryGauge.gaugeAddr != 0 ? _batteryCachedPercent : _batteryCachedPercent / 10;
  out.sampleAgeMs = millis() - _batteryLastPollMs;
  return true;
}
#endif

HalPowerManager::Lock::Lock() {
  xSemaphoreTake(powerManager.modeMutex, portMAX_DELAY);
  ++powerManager.lockCount;
  xSemaphoreGive(powerManager.modeMutex);
  // Immediately restore normal CPU frequency if currently in low-power mode.
  powerManager.setPowerSaving(false);
}

HalPowerManager::Lock::~Lock() {
  xSemaphoreTake(powerManager.modeMutex, portMAX_DELAY);
  --powerManager.lockCount;
  xSemaphoreGive(powerManager.modeMutex);
}
