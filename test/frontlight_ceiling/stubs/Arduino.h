#pragma once
// Host stand-in for the PWM frontlight path of FrontlightManager.cpp: records the last duty
// written to each LEDC channel. The rest comes from the SDK's own FrontlightManager stubs.
#include <cstddef>
#include <cstdint>
#include <initializer_list>
inline unsigned long fakeNow = 0;
inline unsigned long millis() { return fakeNow; }
inline void delay(unsigned long ms) { fakeNow += ms; }
inline uint32_t ledcDuty[16] = {};
inline void ledcSetup(uint8_t, uint32_t, uint8_t) {}
inline void ledcAttachPin(int8_t, uint8_t) {}
inline void ledcDetachPin(int8_t) {}
inline void ledcWrite(uint8_t channel, uint32_t duty) { ledcDuty[channel & 15] = duty; }
constexpr int HIGH = 1, LOW = 0, OUTPUT = 3;
inline int Serial = 0;
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
constexpr int INPUT_PULLUP = 5;
inline int digitalRead(int) { return HIGH; }
[[noreturn]] inline void esp_restart() { __builtin_abort(); }
