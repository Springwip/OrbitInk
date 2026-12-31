#pragma once

#include <Arduino.h>
#include <BatteryMonitor.h>
#include <BoardConfig.h>
#include <InputManager.h>
#include <Logging.h>
#include <Wire.h>
#include <freertos/semphr.h>

#include <cassert>

#include "HalGPIO.h"

// Opt-in battery telemetry for diagnosing a miscalibrated fuel gauge. Off in
// every shipping environment; the `debug` PlatformIO env sets it to 1. Defined
// here because this is the lowest layer that consumes it.
#ifndef ORBITINK_BATTERY_DIAG_LOG
#define ORBITINK_BATTERY_DIAG_LOG 0
#endif

class HalPowerManager;
extern HalPowerManager powerManager;  // Singleton

class HalPowerManager {
  int normalFreq = 0;  // MHz
  bool isLowPower = false;

  mutable int _batteryCachedPercent = 0;  // Last read battery percentage * 10 (0-1000); callers divide by 10 (ADC/X4
                                          // path only — I2C/X3 path stores 0-100 directly)
  mutable unsigned long _batteryLastPollMs = 0;  // Timestamp of last battery read in milliseconds
  mutable bool _batteryPollStarted = false;      // Zero percent and millis() == 0 are valid samples.
  mutable bool _batteryKnown = false;            // A read has succeeded: the cached percent is a real sample.

  uint32_t lockCount = 0;                 // Overlapping jobs keep full speed until the last lock ends.
  SemaphoreHandle_t modeMutex = nullptr;  // Protect access to lockCount and CPU mode

 public:
#if defined(BOARD_HAS_PSRAM)
  static constexpr int LOW_POWER_FREQ = 80;  // MHz
#else
  static constexpr int LOW_POWER_FREQ = 10;  // MHz
#endif
  // Touch boards: a tap cannot wake the input wait (no touch IRQ on e.g. the EEGO
  // A4), so stay at full clock through short reading pauses, as CrossPoint does.
  static constexpr unsigned long IDLE_POWER_SAVING_MS = 3000;  // ms
  static constexpr unsigned long BATTERY_POLL_MS = 30000;      // ms

  void begin();

  // Control CPU frequency for power saving
  void setPowerSaving(bool enabled);

  // Whether the CPU really runs at its normal clock, read back from the hardware.
  bool fullSpeed() const;

  // Whether startDeepSleep() takes the power away from the SD card, which may still be storing
  // what it has acknowledged: its own supply on some boards, the whole reader on the 4 Plus.
  static bool sleepCutsCardPower() {
#if FREEINK_DEVICE_METALIO_EINK4_PLUS
    return true;
#else
    return BoardConfig::ACTIVE.sd.powerEnable >= 0;
#endif
  }

  // Setup wake up GPIO and enter deep sleep
  // Should be called inside main loop() to handle the lockCount
  // keepPowerLatched leaves the battery latch engaged so the RTC timer keeps running
  // through sleep (wall-clock time survives) at the cost of standby current. When
  // false, the latch is released and the board powers off completely, as the stock
  // firmware does.
  void startDeepSleep(HalGPIO& gpio, bool keepPowerLatched = false) const;
  using ChargerStatus = BatteryMonitor::Status;

  // Get battery percentage (range 0-100). 0 until a read succeeds: ask batteryPercentageKnown().
  uint16_t getBatteryPercentage() const;
  // False while no battery read has succeeded, for example an EEGO A4 whose gauge stays silent
  // and that has no ADC fallback (SDK-1-b): the percent is then unknown, not 0 %.
  bool batteryPercentageKnown() const {
    getBatteryPercentage();
    return _batteryKnown;
  }

#if ORBITINK_BATTERY_DIAG_LOG
  // Raw battery telemetry for the diagnostic log, kept behind the flag so
  // shipping builds carry neither the struct nor the extra I2C traffic.
  struct BatteryDiagnostics {
    uint16_t soc = 0;         // 0-100, as reported by the backend
    uint16_t millivolts = 0;  // cell voltage; gauge boards report it directly
    bool charging = false;
    // Each field can fail independently, so a valid zero stays distinguishable
    // from an unread one.
    bool socKnown = false;
    bool millivoltsKnown = false;
    bool chargingKnown = false;
    uint16_t displayedPercent = 0;
    bool displayedKnown = false;
    bool externalPower = false;
    bool externalPowerKnown = false;
    bool chargeComplete = false;
    bool chargeCompleteKnown = false;
    int16_t chargerStatus = -1;
    int16_t estimateState = -1;
    uint32_t settlingMs = 0;
    uint32_t sampleAgeMs = 0;
    bool resumed = false;
  };

  // Samples the battery backend directly, bypassing getBatteryPercentage()'s
  // poll cache and smoothing, or reuse the charger sample from this USB poll. Returns false when
  // the active board reports no battery telemetry at all.
  bool getBatteryDiagnostics(BatteryDiagnostics& out, const ChargerStatus* observed = nullptr) const;
#endif

  // RAII helper class to manage power saving locks
  // Usage: create an instance of Lock in a scope to disable power saving, for example when running a task that needs
  // full performance. Power saving is allowed again after the last Lock instance is destroyed.
  class Lock {
    friend class HalPowerManager;

   public:
    explicit Lock();
    ~Lock();

    // Non-copyable and non-movable
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;
    Lock(Lock&&) = delete;
    Lock& operator=(Lock&&) = delete;
  };
};
