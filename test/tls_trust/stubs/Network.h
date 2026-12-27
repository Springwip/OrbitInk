#pragma once
#include <Arduino.h>

struct FakeNetwork {
  int hostByName(const char*, IPAddress&) { return 1; }
};
inline FakeNetwork Network;
