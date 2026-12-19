// Display driver for the Metalio E-Ink 4 Plus: adapts the FreeInk PanelDriver interface to the
// EPDiy library (lib/EpdiyMetalio, LGPL-3.0). Selected by the SDK through
// freeink::externalPanelDriver() (DisplayController::External). NOT verified on hardware.
//
// OrbitInk renders into a 1-bit framebuffer (MSB first, 1 = white, 1216x684 native landscape).
// EPDiy keeps its own 4-bit framebuffer in PSRAM (two pixels per byte, even x in the low nibble,
// 0xF = white); each refresh expands one into the other and lets EPDiy compute the waveform from
// its front/back buffers.
#if defined(ORBITINK_DEVICE_METALIO_EINK4PLUS) && !defined(SIMULATOR)

#include <BoardConfig.h>
#include <I2cBusLock.h>
#include <Logging.h>
#include <driver/PanelDriver.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <metalio_epd.h>

#include <cstdint>

extern "C" {
// Share the firmware's I2C lock with the display library: the PMIC and its expander sit on the
// same pins as the touch, RTC, gauge and IMU (see lib/EpdiyMetalio/src/bus/metalio_i2c1.c).
bool metalio_i2c1_external_lock_available(void) { return freeink::i2cBusLockEnabled(); }
bool metalio_i2c1_external_lock(int timeout_ms) {
  const TickType_t ticks = timeout_ms < 0 ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
  return xSemaphoreTakeRecursive(freeink::i2cBusMutex(), ticks) == pdTRUE;
}
void metalio_i2c1_external_unlock(void) { xSemaphoreGiveRecursive(freeink::i2cBusMutex()); }
}

namespace freeink {
namespace {

constexpr uint16_t kWidth = 1216;
constexpr uint16_t kHeight = 684;
constexpr uint16_t kWidthBytes = kWidth / 8;
// Ambient temperature for the waveform when the PMIC cannot report one.
constexpr int kDefaultTemperatureC = 25;

// Panel VCOM in millivolts (magnitude; the TPS65185 drives it negative). Each panel is
// calibrated at the factory and the value is kept in the device's separate Bluetooth chip, not
// in the ESP32-S31 flash, so a flash backup does not hold it and this firmware cannot read it
// yet. The library defaults to the maker's generic 1200 mV; a build may set the calibrated value
// read beforehand with tools/metalio-probe (docs/metalio-4plus/installation-restauration.md).
#ifndef ORBITINK_METALIO_VCOM_MV
#define ORBITINK_METALIO_VCOM_MV 0  // 0 = keep the library default
#endif
constexpr int kVcomOverrideMv = ORBITINK_METALIO_VCOM_MV;
// EPD_VCOM_MV in lib/EpdiyMetalio/src/config.h, applied by MetalioEpd_Init().
constexpr int kMakerDefaultVcomMv = 1200;
static_assert(kVcomOverrideMv == 0 || (kVcomOverrideMv >= 1000 && kVcomOverrideMv <= 3000),
              "ORBITINK_METALIO_VCOM_MV must be 0 or within the TPS65185 range used by the maker (1000-3000 mV)");

// Two 1-bit pixels (high bit = left) -> one EPDiy byte (left pixel in the low nibble).
constexpr uint8_t kPairToNibbles[4] = {0x00, 0xF0, 0x0F, 0xFF};

class EpdiyPanelDriver final : public PanelDriver {
 public:
  const char* controllerName() const override { return "EPDiy (Metalio E-Ink 4 Plus)"; }
  uint32_t spiHz() const override { return 0; }
  BusyPolarity busyPolarity() const override { return BusyPolarity::ActiveLow; }
  bool usesExternalBus() const override { return true; }
  PanelGeometry geometry() const override {
    return {kWidth, kHeight, kWidthBytes, static_cast<uint32_t>(kWidthBytes) * kHeight};
  }

  void begin(EpdBus& bus) override {
    (void)bus;
    // Wire must own the shared I2C bus before EPDiy looks for it.
    if (!metalio4plus::ensureBooted(3000)) LOG_ERR("EPD", "I/O expander not ready, display init may fail");
    ready_ = MetalioEpd_Init();
    if (!ready_) {
      LOG_ERR("EPD", "EPDiy init failed (framebuffers or PMIC not ready)");
      return;
    }
    // The board writes the stored VCOM to the PMIC at every power-on, so setting it after
    // init takes effect from the first refresh.
    if (kVcomOverrideMv != 0) epd_set_vcom(static_cast<uint16_t>(kVcomOverrideMv));
    LOG_INF("EPD", "VCOM %d mV (%s)", kVcomOverrideMv != 0 ? kVcomOverrideMv : kMakerDefaultVcomMv,
            kVcomOverrideMv != 0 ? "build setting" : "maker default, not the panel's calibration");
  }

  void deepSleep(EpdBus& bus) override {
    (void)bus;
    if (ready_) epd_poweroff();
  }

  void display(EpdBus& bus, const uint8_t* fb, const uint8_t* prev, RefreshMode mode, bool turnOff) override {
    (void)bus;
    (void)prev;  // EPDiy diffs against its own back buffer
    if (!ready_ || fb == nullptr) {
      LOG_ERR("EPD", "display skipped (ready=%d)", ready_ ? 1 : 0);
      return;
    }
    EpdiyHighlevelState* hl = MetalioEpd_Hl();
    uint8_t* out = epd_hl_get_framebuffer(hl);
    if (out == nullptr) {
      LOG_ERR("EPD", "no EPDiy framebuffer");
      return;
    }
    expand(fb, out);
    // Full: 16-level flashing update that clears ghosting. Half/Fast: direct update, black and
    // white only, no flash. Which feels right on this panel is to be tuned on hardware.
    const EpdDrawMode drawMode = mode == RefreshMode::Full ? MODE_GC16 : MODE_DU;
    epd_poweron();
    const int temperature = temperatureC();
    const EpdDrawError err = epd_hl_update_screen(hl, drawMode, temperature);
    if (turnOff) epd_poweroff();
    if (err != EPD_DRAW_SUCCESS) LOG_ERR("EPD", "update failed: 0x%x", static_cast<unsigned>(err));
  }

 private:
  static void expand(const uint8_t* fb, uint8_t* out) {
    const uint32_t bytes = static_cast<uint32_t>(kWidthBytes) * kHeight;
    for (uint32_t i = 0; i < bytes; ++i) {
      const uint8_t b = fb[i];
      out[0] = kPairToNibbles[(b >> 6) & 3];
      out[1] = kPairToNibbles[(b >> 4) & 3];
      out[2] = kPairToNibbles[(b >> 2) & 3];
      out[3] = kPairToNibbles[b & 3];
      out += 4;
    }
  }

  static int temperatureC() {
    const float t = epd_ambient_temperature();
    return (t > -20.0f && t < 70.0f) ? static_cast<int>(t) : kDefaultTemperatureC;
  }

  bool ready_ = false;
};

}  // namespace

PanelDriver& externalPanelDriver() {
  static EpdiyPanelDriver driver;
  return driver;
}

}  // namespace freeink

#endif
