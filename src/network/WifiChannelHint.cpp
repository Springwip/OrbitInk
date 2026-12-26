#include "WifiChannelHint.h"

#include <Logging.h>
#ifndef SIMULATOR
#include <Preferences.h>
#endif

namespace WifiChannelHint {
namespace {

// The hint used by the current attempt; channel 0 when it searches every channel.
Hint attempt;

#ifndef SIMULATOR
constexpr char PREFS_NAMESPACE[] = "orbitink_wifi";
constexpr char PREFS_KEY[] = "channel";

Hint load() {
  Preferences prefs;
  if (!prefs.begin(PREFS_NAMESPACE, /*readOnly=*/true)) return {};
  const uint64_t value = prefs.getULong64(PREFS_KEY, 0);
  prefs.end();
  return unpack(value);
}

void store(const Hint& hint) {
  Preferences prefs;
  if (!prefs.begin(PREFS_NAMESPACE, /*readOnly=*/false)) return;
  prefs.putULong64(PREFS_KEY, pack(hint));
  prefs.end();
}
#endif

}  // namespace

wl_status_t begin(const std::string& ssid, const std::string& password) {
  const char* passphrase = password.empty() ? nullptr : password.c_str();
  attempt = {};
#ifndef SIMULATOR
  const Hint saved = load();
  if (usableFor(saved, networkId(ssid.c_str()))) {
    attempt = saved;
    LOG_INF("WIFI", "Looking on channel %u first", static_cast<unsigned>(saved.channel));
    WiFi.setScanMethod(WIFI_FAST_SCAN);
    return WiFi.begin(ssid.c_str(), passphrase, saved.channel);
  }
#endif
  // Search every channel, so that a network with several access points gets the strongest one.
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  return WiFi.begin(ssid.c_str(), passphrase);
}

void joined([[maybe_unused]] const std::string& ssid) {
#ifndef SIMULATOR
  const int channel = WiFi.channel();
  const int rssi = WiFi.RSSI();
  if (attempt.channel == 0) {
    store({networkId(ssid.c_str()), static_cast<uint8_t>(channel), static_cast<int8_t>(rssi)});
  } else if (!stillGood(attempt, channel, rssi)) {
    LOG_INF("WIFI", "Channel %d at %d dBm, expected %u at %d: every channel next time", channel, rssi,
            static_cast<unsigned>(attempt.channel), static_cast<int>(attempt.rssi));
    store({});
  }
  attempt = {};
#endif
}

void failed() {
#ifndef SIMULATOR
  if (attempt.channel != 0) store({});
  attempt = {};
#endif
}

}  // namespace WifiChannelHint
