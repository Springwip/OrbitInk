#pragma once

// Metalio E-Ink 4 Plus (ESP32-S31) station policy, beta.3 n° 27 (2). Applied each time the
// station starts, whichever screen started it: 802.11 b/g/n only, modem power saving off.
// Field notes on this board describe intermittent DNS/TCP/NTP in 802.11ax and slow or
// failed joins at 13-20 dBm. The transmit power comes from the board profile and the user's
// limit (lib/hal/HalWifi.cpp). No effect on other boards and in the simulator.
namespace metalio_wifi {

// Once at boot, before any Wi-Fi use.
void installStationPolicy();

}  // namespace metalio_wifi
