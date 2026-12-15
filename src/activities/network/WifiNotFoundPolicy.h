#pragma once

#include <cstdint>

// When to stop a connection attempt that the Wi-Fi driver keeps answering "access point
// not found" (WIFI_REASON_NO_AP_FOUND). Twice usually means the network is gone: on the
// EEGO A4 (beta.2 log) a phone hotspot that was switched off cost the whole 7 s timeout.
// A hidden or slow access point can also answer late, so the reader only gives up early on
// the quick attempt made before any scan: the scan that follows confirms whether the
// network is there and tries it once more if so. An attempt on a network the scan saw,
// typed by hand or hidden, keeps the full timeout.
namespace WifiNotFoundPolicy {
constexpr uint8_t GIVE_UP_AFTER = 2;
constexpr unsigned long MIN_ELAPSED_MS = 3000;

constexpr bool giveUpEarly(uint8_t notFoundCount, unsigned long elapsedMs, bool confirmationScanFollows) {
  return confirmationScanFollows && notFoundCount >= GIVE_UP_AFTER && elapsedMs >= MIN_ELAPSED_MS;
}
}  // namespace WifiNotFoundPolicy
