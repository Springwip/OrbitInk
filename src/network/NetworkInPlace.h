#pragma once

// Whether a network screen can run without the restarts around it. They used to clear the
// heap for Wi-Fi and TLS: needed without PSRAM, and still the way out when memory is short.
// EEGO A4 only; the 4 Plus always restarts, its internal RAM being tighter.
namespace NetworkInPlace {

// Called once by setup(): this boot is a minimal network boot, which leaving restarts out of.
void setMinimalBoot(bool minimal);
bool minimalBoot();

// Before Wi-Fi starts: the internal heap has room for a network session.
bool canOpen();

// Once Wi-Fi is off: the session left enough memory to go on to Home or the reader.
bool canLeave();

}  // namespace NetworkInPlace
