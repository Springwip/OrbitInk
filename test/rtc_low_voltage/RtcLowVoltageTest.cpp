// beta.3 n° 25 (a): a PCF8563 whose VL flag is set (backup supply low or oscillator stopped:
// a Metalio E-Ink 4 in the field read VL on every boot and reset to 00:00) must not hand
// its time to TrustedTime. Rtc::now() refuses the reading, so HalClock::getReadingDateTime()
// fails, main.cpp logs "RTC chip unreadable or its time lost" and trustedtime::adopt() is not called. Writing
// a time (the next NTP sync) clears the flag. Built against the SDK's own Rtc.cpp and host
// I2C stubs by test/scripts/test_rtc_low_voltage.py; the Metalio 4 Plus and the EEGO A4
// both use a PCF8563 at 0x51.
#include <Arduino.h>
#include <BoardConfig.h>
#include <Rtc.h>

#include <array>
#include <cassert>
#include <cstdio>
#include <vector>

namespace {
std::array<uint8_t, 256> chip{};
}  // namespace

bool hostI2cWrite(uint8_t addr, const std::vector<uint8_t>& bytes) {
  if (addr != 0x51) return false;
  for (size_t i = 1; i < bytes.size(); ++i) chip[bytes[0] + i - 1] = bytes[i];
  return true;
}

bool hostI2cRead(uint8_t addr, uint8_t reg, uint8_t* out, size_t length) {
  if (addr != 0x51) return false;
  for (size_t i = 0; i < length; ++i) out[i] = chip[reg + i];
  return true;
}

int main() {
  BoardConfig::ACTIVE.sensors.rtcType = BoardConfig::RtcType::Pcf8563;
  BoardConfig::ACTIVE.sensors.rtcAddr = 0x51;
  // 2026-12-15 13:45:30, BCD, seconds register with VL (bit 7) set.
  const uint8_t time[7] = {0x80 | 0x30, 0x45, 0x13, 0x15, 0x02, 0x12, 0x26};
  for (int i = 0; i < 7; ++i) chip[0x02 + i] = time[i];

  Rtc rtc;
  assert(rtc.begin());  // the chip answers: it is present
  Rtc::DateTime read{};
  assert(!rtc.now(read));  // but its time is not trusted

  chip[0x02] &= 0x7F;  // the same time without VL is accepted
  assert(rtc.now(read));
  assert(read.year == 2026 && read.month == 12 && read.day == 15 && read.hour == 13 && read.minute == 45 &&
         read.second == 30);

  chip[0x02] |= 0x80;  // VL again (power lost), then a sync writes the time
  const Rtc::DateTime synced{2026, 12, 15, 14, 0, 5, 2};
  assert(rtc.set(synced));
  assert(!(chip[0x02] & 0x80));  // writing the seconds cleared VL
  assert(rtc.now(read) && read.hour == 14 && read.minute == 0 && read.second == 5);
  puts("PCF8563 low-voltage (VL) time refused, accepted once written: PASS");
  return 0;
}
