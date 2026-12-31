#include <BatteryMonitor.h>
#include <BoardConfig.h>
#include <HalGPIO.h>
#include <I2cBusLock.h>
#include <Logging.h>
#include <PowerManager.h>
#include <Preferences.h>
#include <SPI.h>
#include <Wire.h>
#include <XteinkDetect.h>
#include <esp_sleep.h>

#include <algorithm>

#include "InputWake.h"
#if FREEINK_DEVICE_EEGO_A4
#include "TouchLineWatch.h"
#endif

#if FREEINK_MCU_S3 || FREEINK_MCU_S31
#include <soc/usb_serial_jtag_reg.h>
#endif

// Global HalGPIO instance
HalGPIO gpio;

namespace {
constexpr unsigned long BUTTON_DEBOUNCE_REPOLL_MS = 6;
// Poll cadence adapted from Sichroteph/YACP commit
// 6d1f10f4bae52d282a088f9b2e45aaac96da8377 (MIT).

// The X3-vs-X4 fingerprint (freeink::detectXteinkVerdict) only makes sense on
// Xteink hardware; other boards keep their compile-time BoardConfig profile.

#if FREEINK_DEVICE_EEGO_A4
// Read only, for the Diagnostics report (TouchLineWatch.h): no pull, no interrupt, no wake.
constexpr uint8_t A4_TOUCH_LINE_GPIO = 9;
TouchLineWatch a4TouchLine;
#endif

// Keys the touch controller reports, which only inputMgr sees: the capture task reads none.
#if FREEINK_DEVICE_METALIO_EINK4_PLUS
#if !FREEINK_METALIO_PLUS_FRONT_PAGE_KEYS
#error "The bezel keys must arrive as Left and Right: as Up and Down they would double the volume keys"
#endif
constexpr uint8_t TOUCH_KEYS = (1u << HalGPIO::BTN_LEFT) | (1u << HalGPIO::BTN_RIGHT);
#else
constexpr uint8_t TOUCH_KEYS = 0;
#endif

constexpr bool isTouchKey(const uint8_t button) { return (TOUCH_KEYS & (1u << button)) != 0; }

}  // namespace

#if FREEINK_DEVICE_EEGO_A4
const TouchLineWatch& eegoA4TouchLine() { return a4TouchLine; }
#endif

void HalGPIO::begin() {
  inputMgr.begin();
  InputWake::begin();
#if FREEINK_DEVICE_EEGO_A4
  pinMode(A4_TOUCH_LINE_GPIO, INPUT);
#endif
}

bool HalGPIO::waitForInput(const uint32_t timeoutMs) { return InputWake::wait(timeoutMs, inputMgr); }
void HalGPIO::startButtonCapture() {
  InputWake::startCapture();
#if FREEINK_DEVICE_METALIO_EINK4_PLUS
  // The SDK samples the panel in its own task, so a tap made while the main loop waits for a
  // refresh or the card is replayed instead of lost. Without it, update() polls as before.
  if (!inputMgr.beginBufferedTouch()) LOG_ERR("INPUT", "Touch sampling task unavailable; polling from the main loop");
#endif
}
void HalGPIO::stopButtonCapture() {
#if FREEINK_DEVICE_METALIO_EINK4_PLUS
  inputMgr.endBufferedTouch();
#endif
  InputWake::stopCapture();
}
uint32_t HalGPIO::buttonSampleTime() const { return InputWake::capturing() ? buttonFrame.timestamp : millis(); }

bool HalGPIO::hasPendingButtonInput() const { return InputWake::hasPendingButtons() || inputMgr.isDebouncePending(); }

bool HalGPIO::prepareForDeepSleep() { return inputMgr.prepareForDeepSleep(); }

bool HalGPIO::hasToggleSwitch() const { return inputMgr.hasToggleSwitch(); }

bool HalGPIO::isToggleSwitchOn() const { return inputMgr.isToggleSwitchOn(); }

void HalGPIO::update() {
  if (InputWake::capturing()) {
    // Touch remains owned by the main thread. Physical buttons come from the
    // independent sampler; on C3 this also avoids a second ADC reader.
    inputMgr.update();
    buttonFrame = InputWake::takeFrame();
    if (buttonFrame.pressed || buttonFrame.released) {
      LOG_DBG("INPUT", "Buttons @%lu: state=%02x press=%02x release=%02x held=%lu",
              static_cast<unsigned long>(buttonFrame.timestamp), buttonFrame.state, buttonFrame.pressed,
              buttonFrame.released, static_cast<unsigned long>(buttonFrame.heldMs));
    }
  } else {
    inputMgr.update();
    if (inputMgr.isDebouncePending()) {
      // The SDK commits a state change after it remains stable for more than
      // 5 ms. Re-poll before the low-power loop's next ~100 ms sample so short
      // physical button presses are not discarded.
      delay(BUTTON_DEBOUNCE_REPOLL_MS);
      inputMgr.update();
    }
  }

#if FREEINK_DEVICE_EEGO_A4
  a4TouchLine.sample(digitalRead(A4_TOUCH_LINE_GPIO) == HIGH, inputMgr.isTouchPressed() || inputMgr.isHomeKeyDown());
#endif

  usbStateChanged = false;
  const unsigned long now = millis();
  const bool connected = isUsbConnected();
  usbStateChanged = (connected != lastUsbConnected);
  lastUsbConnected = connected;
  lastUsbPollMs = now;
  usbStateSampled = true;
}

bool HalGPIO::wasUsbStateChanged() const { return usbStateChanged; }

bool HalGPIO::isPressed(uint8_t buttonIndex) const {
  return InputWake::capturing() && !isTouchKey(buttonIndex) ? buttonFrame.state & (1u << buttonIndex)
                                                            : inputMgr.isPressed(buttonIndex);
}

bool HalGPIO::wasPressed(uint8_t buttonIndex) const {
  return InputWake::capturing() && !isTouchKey(buttonIndex) ? buttonFrame.pressed & (1u << buttonIndex)
                                                            : inputMgr.wasPressed(buttonIndex);
}

bool HalGPIO::wasReleased(uint8_t buttonIndex) const {
  return InputWake::capturing() && !isTouchKey(buttonIndex) ? buttonFrame.released & (1u << buttonIndex)
                                                            : inputMgr.wasReleased(buttonIndex);
}

bool HalGPIO::touchKeyEvent(bool (HalGPIO::*event)(uint8_t) const) const {
  if constexpr (TOUCH_KEYS != 0) return (this->*event)(BTN_LEFT) || (this->*event)(BTN_RIGHT);
  return false;
}

bool HalGPIO::wasAnyPressed() const {
  return InputWake::capturing() ? buttonFrame.pressed != 0 || touchKeyEvent(&HalGPIO::wasPressed)
                                : inputMgr.wasAnyPressed();
}

bool HalGPIO::wasAnyReleased() const {
  return InputWake::capturing() ? buttonFrame.released != 0 || touchKeyEvent(&HalGPIO::wasReleased)
                                : inputMgr.wasAnyReleased();
}

unsigned long HalGPIO::getHeldTime() const {
  if (!InputWake::capturing()) return inputMgr.getHeldTime();
  // A key of the frame wins; a touch key alone has its own time.
  const bool frameKey = buttonFrame.state || buttonFrame.pressed || buttonFrame.released;
  if (!frameKey && (touchKeyEvent(&HalGPIO::isPressed) || touchKeyEvent(&HalGPIO::wasReleased)))
    return inputMgr.getHeldTime();
  return buttonFrame.heldMs;
}

unsigned long HalGPIO::getPowerButtonHeldTime() const {
  return InputWake::capturing() ? buttonFrame.powerHeldMs : inputMgr.getPowerButtonHeldTime();
}

bool HalGPIO::hasTouch() const { return inputMgr.hasTouch(); }

bool HalGPIO::supportsMultiTouch() const { return inputMgr.supportsMultiTouch(); }

HalGPIO::TouchSnapshot HalGPIO::getTouchSnapshot() const {
  TouchSnapshot result;
  if (!supportsMultiTouch()) return result;

  const auto source = inputMgr.getTouchSnapshot();
  const auto& touch = BoardConfig::ACTIVE.touch;
  const uint16_t width = touch.rawMaxX > touch.rawMinX ? touch.rawMaxX - touch.rawMinX : 1;
  const uint16_t height = touch.rawMaxY > touch.rawMinY ? touch.rawMaxY - touch.rawMinY : 1;
  result.count = std::min<uint8_t>(source.count, TouchSnapshot::MAX_CONTACTS);
  result.reportedCount = source.reportedCount;
  for (uint8_t i = 0; i < result.count; ++i) {
    const auto& point = source.points[i];
    result.contacts[i].id = point.id;
    result.contacts[i].nx = std::clamp(static_cast<float>(point.point.x) / width, 0.0f, 1.0f);
    result.contacts[i].ny = std::clamp(static_cast<float>(point.point.y) / height, 0.0f, 1.0f);
  }
  return result;
}

bool HalGPIO::wasCompletedMultiTouchSwipe(CompletedMultiTouchSwipe& swipe) const {
  if (!supportsMultiTouch()) return false;
  return inputMgr.wasMultiTouchSwipe(swipe.contactCount, swipe.nxStart, swipe.nyStart, swipe.nxEnd, swipe.nyEnd,
                                     swipe.durationMs);
}

bool HalGPIO::wasCompletedMultiTouchRotation(CompletedMultiTouchRotation& rotation) const {
  if (!supportsMultiTouch()) return false;
  return inputMgr.wasMultiTouchRotation(rotation.degrees, rotation.nxCenter, rotation.nyCenter, rotation.durationMs);
}

bool HalGPIO::hasHomeKey() const { return BoardConfig::hasHomeKey(); }

bool HalGPIO::wasHomeKeyPressed() const { return inputMgr.wasHomeKeyPressed(); }

bool HalGPIO::wasHomeKeyTapped() const { return inputMgr.wasHomeKeyTapped(); }

bool HalGPIO::wasHomeKeyLongPressed() const { return inputMgr.wasHomeKeyLongPressed(); }

bool HalGPIO::wasTouchTap(float& nx, float& ny) const { return inputMgr.wasTouchTap(nx, ny); }

bool HalGPIO::wasTouchDown(float& nx, float& ny) const { return inputMgr.wasTouchPressedAt(nx, ny); }

bool HalGPIO::wasTouchReleased() const { return inputMgr.wasTouchReleased(); }

bool HalGPIO::isTouchTapCandidate(float& nx, float& ny, unsigned long& heldMs) const {
  return inputMgr.isTouchTapCandidate(nx, ny, heldMs);
}

bool HalGPIO::wasTouchLongPress(float& nx, float& ny) const { return inputMgr.wasTouchLongPress(nx, ny); }

void HalGPIO::suppressTouchContact() { inputMgr.suppressTouchContact(); }

bool HalGPIO::isTouchHeldAt(float& nx, float& ny) const { return inputMgr.isTouchHeldAt(nx, ny); }

namespace {
TouchContactProbe::Kind touchProbeKind() {
  switch (BoardConfig::ACTIVE.touch.controller) {
    case BoardConfig::TouchController::Gslx680:
      return TouchContactProbe::Kind::GslData;
    case BoardConfig::TouchController::Ft5x06:
    case BoardConfig::TouchController::Ft6336u:
    case BoardConfig::TouchController::Cst816s:
      return TouchContactProbe::Kind::FocalStatus;
    default:
      return TouchContactProbe::Kind::None;
  }
}
}  // namespace

bool HalGPIO::touchContactNow() {
  const TouchContactProbe::Kind kind = touchProbeKind();
  if (kind == TouchContactProbe::Kind::None) return false;
  const uint32_t now = millis();
  if (!touchProbePacer.due(now)) return touchProbePacer.last();
  // Same transfer as InputManager's own polling (register write, repeated start,
  // read), under the bus lock it shares with the battery gauge. Reading the
  // contact registers changes nothing in the controller: the next main-loop poll
  // sees the same contact.
  uint8_t data[TouchContactProbe::BYTES] = {};
  bool read = false;
  {
    const freeink::I2cBusLock busLock;
    const uint8_t addr = BoardConfig::ACTIVE.touch.i2cAddress;
    Wire.beginTransmission(addr);
    Wire.write(TouchContactProbe::registerFor(kind));
    if (Wire.endTransmission(false) == 0) {
      const uint8_t got = Wire.requestFrom(addr, TouchContactProbe::BYTES, static_cast<uint8_t>(true));
      read = got == TouchContactProbe::BYTES;
      for (uint8_t i = 0; i < got && Wire.available(); ++i) {
        const int value = Wire.read();
        if (i < TouchContactProbe::BYTES) data[i] = static_cast<uint8_t>(value);
      }
      while (Wire.available()) Wire.read();
    }
  }
  // A failed read is "no contact": the download goes on, the main loop's own
  // polling still sees the touch once it runs.
  const bool contact = read && TouchContactProbe::contactIn(kind, data);
  touchProbePacer.remember(now, contact);
  return contact;
}

unsigned long HalGPIO::lastTouchHeldMs() const { return inputMgr.lastTouchHeldMs(); }

bool HalGPIO::wasSwipe(float& nxStart, float& nyStart, float& nxEnd, float& nyEnd) const {
  return inputMgr.wasSwipe(nxStart, nyStart, nxEnd, nyEnd);
}

bool HalGPIO::wasTouchActivity() const { return inputMgr.wasTouchActivity(); }

void HalGPIO::setSharedConfirmPowerShortPressEmitsPower(const bool enabled) {
  InputWake::setSharedConfirmPowerShortPressEmitsPower(enabled);
}

bool HalGPIO::isXteinkDevice() const {
  return BoardConfig::ACTIVE.board == BoardConfig::Board::XteinkX3 ||
         BoardConfig::ACTIVE.board == BoardConfig::Board::XteinkX3Uc8279 ||
         BoardConfig::ACTIVE.board == BoardConfig::Board::XteinkX4 ||
         BoardConfig::ACTIVE.board == BoardConfig::Board::XteinkX4Classic;
}

bool HalGPIO::hasEdgeSideButtons() const {
  return BoardConfig::ACTIVE.board == BoardConfig::Board::XteinkX3 ||
         BoardConfig::ACTIVE.board == BoardConfig::Board::XteinkX4Pro ||
         BoardConfig::ACTIVE.board == BoardConfig::Board::XteinkX4Classic;
}

bool HalGPIO::verifyPowerButtonWakeup(const bool shortPressWakes, const uint16_t longHoldMs) {
#if FREEINK_DEVICE_METALIO_EINK4_PLUS
  // Any key or the clock can end the fallback deep sleep (HalPowerManager::startDeepSleep):
  // only the power key, still down, starts the reader.
  if (BoardConfig::isMetalioEInk4Plus()) return inputMgr.isPowerButtonPhysicallyPressed();
#endif
  // M5Paper v1.1 reaches setup after a normal wheel click has already been
  // released. Its hardware pull-ups make this ghost-wake debounce unnecessary.
  if (BoardConfig::isPaperMono() || BoardConfig::isM5PaperV11() || BoardConfig::ACTIVE.input.power < 0) {
    return true;
  }

  constexpr unsigned long POWER_WAKE_STABILITY_MS = 10;
  const bool heldAtFirstSample = inputMgr.isPowerButtonPhysicallyPressed();
  const unsigned long sampleStart = millis();
  inputMgr.update();
  while (millis() - sampleStart < POWER_WAKE_STABILITY_MS || inputMgr.isDebouncePending()) {
    delay(1);
    inputMgr.update();
  }
  if (shortPressWakes) return true;
  if (!heldAtFirstSample || !inputMgr.isPowerButtonPhysicallyPressed()) return false;

  // Deep sleep wakes as soon as the GPIO changes. Keep the panel and SD card
  // asleep until the held press qualifies as a long Power gesture. millis()
  // starts at reset, so time spent reaching this early boot check counts too.
  while (millis() < longHoldMs) {
    delay(1);
    inputMgr.update();
    if (!inputMgr.isPowerButtonPhysicallyPressed()) return false;
  }
  return true;
}

bool HalGPIO::isPowerButtonPhysicallyPressed() const { return inputMgr.isPowerButtonPhysicallyPressed(); }

#if FREEINK_MCU_S3 || FREEINK_MCU_S31
// USB host presence via the USB-Serial-JTAG peripheral's SOF frame counter: a
// connected host clocks 1 kHz start-of-frame packets, so the counter advancing
// between polls means a data-capable host is attached. Held for a short window
// so multiple callers within one loop tick (update() plus header renders) all
// see the same answer. Limitation: a data-less wall charger sends no SOFs and
// stays invisible — on boards with no VBUS line (X4 Pro, see
// xteink-x4pro-support.md) this is the only observable USB signal.
static bool usbHostSofActive() {
  static uint32_t lastFrame = 0;
  static unsigned long lastAdvanceMs = 0;
  static bool seeded = false;
  if (!seeded) {
    // First probe must not fabricate a connection: getWakeupReason() calls this
    // at boot, and a false positive turns a power-button wake (POWERON reset)
    // into AfterUSBPower, which goes straight back to deep sleep — the device
    // never wakes. Seed the counter and wait one SOF period out; a real host
    // clocks SOFs at 1 kHz, so 3 ms guarantees advancement when attached.
    seeded = true;
    lastFrame = REG_READ(USB_SERIAL_JTAG_FRAM_NUM_REG);
    delay(3);
  }
  const uint32_t frame = REG_READ(USB_SERIAL_JTAG_FRAM_NUM_REG);
  if (frame != lastFrame) {
    lastFrame = frame;
    lastAdvanceMs = millis();
    return true;
  }
  return lastAdvanceMs != 0 && millis() - lastAdvanceMs < 1500;
}
#endif

bool HalGPIO::isUsbConnected() const {
  if (BoardConfig::ACTIVE.usbDetect >= 0) {
    return digitalRead(BoardConfig::ACTIVE.usbDetect) == HIGH;
  }
#if FREEINK_MCU_S3 || FREEINK_MCU_S31
  // Native-USB host traffic is cheap to sample; charging is the fallback for
  // power-only adapters on boards without input-rail telemetry.
  if (usbHostSofActive()) return true;
  static const BatteryMonitor battery;
  static bool sampled = false;
  static bool powerPresent = false;
  static unsigned long lastSampleMs = 0;
  const unsigned long now = millis();
  if (!sampled || now - lastSampleMs >= 500) {
    powerPresent = battery.isCharging();
    lastSampleMs = now;
    sampled = true;
  }
  return powerPresent;
#else
  return false;
#endif
}

bool HalGPIO::isUsbConnectedCached() const { return usbStateSampled ? lastUsbConnected : isUsbConnected(); }

bool HalGPIO::coldBootImpliesPowerButton() const {
  // These boards use a button-energized or otherwise known latch topology, so
  // a no-USB POWERON can be trusted as a power-button boot. Unknown/future
  // topologies must continue booting instead of risking an immediate sleep
  // after flashing or when charge detection is unavailable.
  return isXteinkDevice() || BoardConfig::isPaperMono() || BoardConfig::isSticky();
}

HalGPIO::WakeupReason HalGPIO::getWakeupReason() const {
  const auto wakeupCause = esp_sleep_get_wakeup_cause();
  const auto resetReason = esp_reset_reason();

  const bool usbConnected = isUsbConnected();

  if (resetReason == ESP_RST_DEEPSLEEP &&
      (wakeupCause == ESP_SLEEP_WAKEUP_GPIO || wakeupCause == ESP_SLEEP_WAKEUP_EXT1)) {
    return WakeupReason::PowerButton;
  }
  if (wakeupCause == ESP_SLEEP_WAKEUP_UNDEFINED && resetReason == ESP_RST_POWERON && !usbConnected &&
      coldBootImpliesPowerButton()) {
    return WakeupReason::PowerButton;
  }
  if (wakeupCause == ESP_SLEEP_WAKEUP_UNDEFINED && resetReason == ESP_RST_UNKNOWN && usbConnected) {
    return WakeupReason::AfterFlash;
  }
  if (wakeupCause == ESP_SLEEP_WAKEUP_UNDEFINED && resetReason == ESP_RST_POWERON && usbConnected) {
    return WakeupReason::AfterUSBPower;
  }
  return WakeupReason::Other;
}
