#pragma once

#include <WiFi.h>

#include <cstdint>
#include <string>

// Joins a network by looking first on the channel where it last answered. Looking on every
// channel takes about 3 s at each connection, whatever the signal (EEGO A4 logs).
//
// The channel is only a hint: the driver starts there and goes on with the other channels, so
// an access point that moved is still found. But it then takes the first access point with the
// right name, not the strongest. So the hint comes only from a search of every channel, and
// is dropped as soon as a join fails, answers on another channel or is much weaker than that
// search was: the next join searches every channel again.
namespace WifiChannelHint {

struct Hint {
  uint32_t network = 0;  // networkId() of the SSID
  uint8_t channel = 0;   // 0 = none
  int8_t rssi = 0;       // signal when every channel was searched
};

// A drop past this means the reader moved: another access point may now be stronger.
constexpr int MAX_RSSI_DROP_DB = 10;

// FNV-1a: tells the saved networks apart without a second copy of their names.
constexpr uint32_t networkId(const char* ssid) {
  uint32_t hash = 2166136261u;
  for (; *ssid != '\0'; ++ssid) hash = (hash ^ static_cast<uint8_t>(*ssid)) * 16777619u;
  return hash;
}

constexpr bool usableFor(const Hint& hint, const uint32_t network) {
  return hint.network == network && hint.channel >= 1 && hint.channel <= 14;
}

constexpr bool stillGood(const Hint& hint, const int channel, const int rssi) {
  return channel == hint.channel && rssi >= hint.rssi - MAX_RSSI_DROP_DB;
}

// Kept in NVS as one value, written whole.
constexpr uint64_t pack(const Hint& hint) {
  return static_cast<uint64_t>(hint.network) << 32 | static_cast<uint64_t>(hint.channel) << 8 |
         static_cast<uint8_t>(hint.rssi);
}
constexpr Hint unpack(const uint64_t value) {
  return {static_cast<uint32_t>(value >> 32), static_cast<uint8_t>(value >> 8), static_cast<int8_t>(value & 0xFF)};
}

// WiFi.begin() with the hint, if there is one for this network. An empty password is an open network.
wl_status_t begin(const std::string& ssid, const std::string& password);

// To call once the join started by begin() succeeded, or failed for good. A join stopped by
// the user or by a wake says nothing about the network: call neither.
void joined(const std::string& ssid);
void failed();

}  // namespace WifiChannelHint
