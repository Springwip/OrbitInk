#pragma once
// Host stubs for SecureClientDeviceTest: a virtual clock, a silent Serial, a heap report.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

inline unsigned long& fakeNow() {
  static unsigned long now = 0;
  return now;
}
inline unsigned long millis() { return fakeNow(); }
inline void delay(unsigned long ms) { fakeNow() += ms; }

struct FakeSerial {
  explicit operator bool() const { return false; }  // SecureClient logs only when Serial is up
  int printf(const char*, ...) { return 0; }
  size_t println(const char*) { return 0; }
};
inline FakeSerial Serial;

struct FakeEsp {
  uint32_t getFreeHeap() const { return 200000; }
  uint32_t getMaxAllocHeap() const { return 100000; }
};
inline FakeEsp ESP;

class IPAddress {
 public:
  uint8_t operator[](int) const { return 0; }
};
