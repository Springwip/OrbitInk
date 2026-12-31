#pragma once
#include <Arduino.h>

#include <array>
#include <cstdint>
#include <vector>

// The I2C bus of the Metalio E-Ink 4 Plus: the key expander (0x20) and the touch panel (0x38).
struct WireStub {
  std::array<uint8_t, 8> expander{255, 255, 255, 255, 0, 0, 255, 255};
  std::array<uint8_t, 11> touch{};
  int expanderReads = 0;
  bool begin(int, int, uint32_t) { return true; }
  bool end() { return true; }
  void setTimeOut(int) {}
  void beginTransmission(uint8_t to) {
    address = to;
    sent.clear();
  }
  void write(uint8_t value) { sent.push_back(value); }
  void write(const uint8_t* values, size_t count) { sent.insert(sent.end(), values, values + count); }
  int endTransmission(bool = true) {
    if (!sent.empty()) reg = sent[0];
    if (address == 0x20)
      for (size_t i = 1; i < sent.size(); ++i) expander.at(reg + i - 1) = sent[i];
    return 0;
  }
  int requestFrom(uint8_t from, uint8_t count, uint8_t = 1) {
    received.clear();
    offset = 0;
    if (from == 0x20) {
      ++expanderReads;
      for (unsigned i = 0; i < count; ++i) received.push_back(expander.at(reg + i));
    }
    if (from == 0x38 && reg == 2) received.assign(touch.begin(), touch.begin() + count);
    return static_cast<int>(received.size());
  }
  int available() const { return static_cast<int>(received.size() - offset); }
  int read() { return received.at(offset++); }

 private:
  std::vector<uint8_t> sent, received;
  uint8_t address = 0, reg = 0;
  size_t offset = 0;
};
inline WireStub Wire;
