#pragma once
class HalGPIO {
 public:
  bool hasHomeKey() const { return false; }
};
inline HalGPIO gpio;
