#pragma once

// Metalio E-Ink 4 Plus (ESP32-S31, Arduino 4.0): a computer that has the serial port open asks
// for data without a pause, and Arduino takes an interrupt for each request to know that the
// port is open. Measured on the device: 126,000 a second, half the time of core 1. The rows of
// the panel then come too late, every refresh is cut, and the rest runs at half speed.
// The interrupt is let through for a moment a hundred times a second instead, twice as often as
// Arduino needs, and never during a refresh. No effect on other boards and in the simulator.
namespace metalio_usb {

// Right after Serial.begin(): no request gets through until the display has started.
void holdPolls();

// With true once the display has started, then each time USB is plugged or unplugged.
void spacePolls(bool plugged);

}  // namespace metalio_usb
