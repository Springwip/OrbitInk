#pragma once
#include <cstddef>
#include <cstdint>
constexpr int OUTPUT = 1, HIGH = 1, LOW = 0;
inline unsigned long millis() { return 0; }
inline void delay(unsigned) {}
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
struct FakeSerial {
  explicit operator bool() const { return false; }
  template <typename... Args>
  void printf(const char*, Args...) {}
};
inline FakeSerial Serial;
