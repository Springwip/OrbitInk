#pragma once

#include <Arduino.h>
#include <Rtc.h>

class HalClock;
extern HalClock halClock;  // Singleton

class HalClock {
  bool _available = false;
  mutable Rtc _sdkRtc;
  mutable uint8_t _cachedHour = 0;
  mutable uint8_t _cachedMinute = 0;
  mutable uint16_t _cachedYear = 2000;
  mutable uint8_t _cachedMonth = 1;
  mutable uint8_t _cachedDay = 1;
  mutable bool _hasCachedTime = false;
  mutable bool _hasCachedDate = false;
  mutable unsigned long _lastPollMs = 0;
  bool _lastChipWriteOk = false;
  struct NtpHooks {
    bool (*now)(uint32_t& epochSeconds) = nullptr;
    void (*synced)(uint32_t epochBeforeSync, uint32_t requestMs) = nullptr;
  } _ntpHooks;

  static constexpr unsigned long CLOCK_POLL_MS = 10000;  // 10 seconds

 public:
  enum DateFormat : uint8_t {
    MONTH_DAY_YEAR_LONG = 0,
    DAY_MONTH_YEAR_LONG = 1,
    MONTH_DAY_YEAR_NUMERIC = 2,
    DAY_MONTH_YEAR_NUMERIC = 3,
    YEAR_MONTH_DAY_NUMERIC = 4,
    MONTH_DAY_NUMERIC = 5,
    DAY_MONTH_NUMERIC = 6,
    MONTH_DAY_LONG = 7,
    DAY_MONTH_LONG = 8,
    DATE_FORMAT_COUNT
  };

  // Call after BoardConfig has selected the active device.
  void begin();

  // True if an RTC is present on this device
  bool isAvailable() const { return _available; }

  // Get current hour (0-23) and minute (0-59).
  // Returns false if RTC is not available.
  bool getTime(uint8_t& hour, uint8_t& minute) const;

  // Format time into a caller-provided buffer.
  // 24h mode produces "HH:MM" (needs >=6 bytes); 12h mode produces "H:MM AM"/"HH:MM PM" (needs >=9 bytes).
  // utcOffsetQuarterHoursBiased: biased quarter-hour offset (48 = UTC+0, 0 = UTC-12, 104 = UTC+14).
  // use12Hour: when true, format as 12-hour clock with AM/PM suffix.
  // Returns false if RTC is not available.
  bool formatTime(char* buf, size_t bufSize, uint8_t utcOffsetQuarterHoursBiased = 48, bool use12Hour = false) const;

  // Returns the raw RTC date/time before any user-configured timezone offset is applied.
  // The RTC is synced in UTC, so callers that need wall-clock local time should apply SETTINGS.clockUtcOffsetQ.
  bool getDateTime(uint16_t& year, uint8_t& month, uint8_t& day, uint8_t& hour, uint8_t& minute) const {
    return getDate(year, month, day, hour, minute);
  }

  // Format date into a caller-provided buffer using the requested display format.
  // utcOffsetQuarterHoursBiased matches formatTime so the date rolls over at local midnight.
  // Returns false if RTC is not available or the RTC date is invalid.
  bool formatDate(char* buf, size_t bufSize, uint8_t utcOffsetQuarterHoursBiased = 48,
                  DateFormat dateFormat = MONTH_DAY_YEAR_LONG, char numericSeparator = '/') const;

  // Uncached UTC wall time for dated reading spans. No stale RTC fallback.
  bool getReadingDateTime(uint16_t& year, uint8_t& month, uint8_t& day, uint8_t& hour, uint8_t& minute,
                          uint8_t& second) const;

  // Sync the RTC from an NTP server. Requires WiFi to be connected.
  // Blocks for up to ~5s while waiting for SNTP response.
  // Returns true if the RTC was successfully updated.
  //
  // Debouncing (skip if already synced once) is enforced by the caller, not here,
  // so the HAL stays free of any app-layer settings dependency.
  // True on every board: this fork can display the time and the date wherever it runs,
  // from the DS3231 where there is one and from the system clock otherwise, which any
  // board sets over WiFi. Use it, not isAvailable(), to decide whether a clock or date
  // item may be offered, saved or given room; whether a time is known right now is
  // hasCurrentTime(), and drawing leaves the item empty until it is. Defined out of line
  // so that callers keep a real question to ask, whatever one build's answer is.
  bool canDisplayTime() const;

  // True when a wall-clock time can be displayed: either the DS3231 is present, or the
  // system clock has been set (by NTP). Callers that reserve screen space for a clock
  // must use this rather than isAvailable(), so the reservation matches what is drawn.
  bool hasCurrentTime() const;

  // Formats the current local time, preferring the DS3231 and falling back to the
  // system clock on boards without one. Output matches formatTime(): "HH:MM", or
  // "H:MM AM"/"HH:MM PM" in 12-hour mode. Returns false when no clock has been set.
  bool formatCurrentTime(char* buf, size_t bufSize, uint8_t utcOffsetQuarterHoursBiased = 48,
                         bool use12Hour = false) const;

  // The date counterpart: formatDate() from the DS3231, or the same output from the
  // system clock on boards without one. Returns false when no clock has been set.
  bool formatCurrentDate(char* buf, size_t bufSize, uint8_t utcOffsetQuarterHoursBiased = 48,
                         DateFormat dateFormat = MONTH_DAY_YEAR_LONG, char numericSeparator = '/') const;

  // Sets the system clock from NTP. Works with or without a DS3231: boards without one
  // have nothing else keeping wall-clock time, and their status-bar clock reads the
  // system clock directly. Where the chip is present it is set too (see below): boot
  // takes the chip's time over a system clock that drifted ahead of it, so a chip left
  // behind would pull every later boot back. Requires an active WiFi connection.
  bool syncSystemTimeFromNTP();

  // Sets the system clock from NTP and writes it to the DS3231. Requires the RTC.
  bool syncFromNTP();

  // WallClock's era bookkeeping (main.cpp passes WallClock::now and ::markNtpSynced): every
  // NTP sync then feeds the correction, with the request time taken out. Hooks keep the
  // HAL free of an app library (a direct include broke the eego_a4 dependency scan).
  void setNtpHooks(bool (*now)(uint32_t&), void (*synced)(uint32_t, uint32_t)) {
    _ntpHooks.now = now;
    _ntpHooks.synced = synced;
  }

  // syncSystemTimeFromNTP(), skipped when the RTC chip was set from NTP less than NTP_REFRESH_SECS
  // ago: the chip is within a second after half a day, and the SNTP client of the prebuilt
  // libraries waits a random 0-5 s before its request (A4 logs). Every BookOrbit sync follows a
  // restart, so the time of the last sync is kept in NVS (trustedtime::chipSyncedAt).
  // Returns false only when a sync was needed and failed.
  bool refreshSystemTimeFromNTP();
  static constexpr int64_t NTP_REFRESH_SECS = 6 * 60 * 60;  // 6 hours

  // Writes the system clock, just set by NTP, to the chip, and logs how far off the chip
  // was: the field measure of the chip's own drift. False without a chip or a set clock.
  // Called after every successful NTP sync, including the background SNTP one (from the
  // main loop, through trustedtime::takeSynced(), never from the lwIP task).
  bool writeChipFromSystemClock();

  // UTC epoch seconds of a proleptic Gregorian civil date and time (no timezone).
  static int64_t utcEpoch(uint16_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute, uint8_t second);

 private:
  bool chipSyncedWithin(int64_t maxAgeSecs) const;
  bool getDate(uint16_t& year, uint8_t& month, uint8_t& day, uint8_t& hour, uint8_t& minute) const;
  bool writeDateTimeToRTC(uint16_t year, uint8_t month, uint8_t day, uint8_t weekday, uint8_t hour, uint8_t minute,
                          uint8_t second);
};
