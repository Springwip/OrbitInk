#pragma once
#include <cstdint>
#include <cstdlib>
constexpr int LOW = 0, HIGH = 1, INPUT = 0, OUTPUT = 1;
inline unsigned long millis() { return 0; }
inline void delay(unsigned long) {}
inline void digitalWrite(int, int) {}
inline int digitalRead(int) { return LOW; }
inline void pinMode(int, int) {}
