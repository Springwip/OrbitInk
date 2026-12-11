# EpdiyMetalio

Parallel e-paper driver for the Metalio E-Ink 4 Plus (ESP32-S31, 1216x684 panel, TPS65185 PMIC behind a PCA9555/TCA9555
expander). It is the EPDiy port shipped by the device maker in
[CloudZao/Metalio-E-INK4-Plus](https://github.com/CloudZao/Metalio-E-INK4-Plus)
(`tools/firmware-pocket-skill/.../components/epdiy`, upstream commit 6ef40d7), kept as a separate library so its
licenses stay with it.

## Licenses

This library is **not** under OrbitInk's MIT license:

- EPDiy-derived files: LGPL-3.0 (`LGPL-3.0.txt`, which builds on `GPL-3.0.txt`).
- CloudZao contributions: MIT (`LICENSE.CloudZao-MIT`).
- `waveforms/my_gray8_*` waveform tables: Apache-2.0 (`src/waveforms/LICENSE.gray8`).

`LICENSE` lists which applies to what, as written by the vendor. Firmware images that include this library (only the
`metalio_eink4plus` build) are distributed together with the complete source of this repository, which lets anyone
rebuild them with a modified version of the library.

## Changes from the vendor copy

- Removed the vendor's touch, vibration and SD helpers (`metalio_touch.*`, `metalio_vibe.*`) and its ESP-IDF
  `CMakeLists.txt`; `font.c` is excluded from the build (`library.json`).
- Added `metalio_sd_hold_default.c`, a weak default for the SD pin-hold release hook the board file calls.
- `output_lcd/lcd_driver.c`: two LCD clock calls take the LCD group id in Arduino-ESP32 4.0 / ESP-IDF 6.1.1.
- `bus/metalio_i2c1.c`: on the Metalio E-Ink 4 Plus every I2C device (expander, PMIC, touch, RTC, gauge, IMU) shares
  SDA0/SCL1. When Arduino's `Wire` has already opened that bus on I2C0, the library reuses it instead of starting a
  second controller on the same pins, never deletes it and never touches I2C1's registers. Weak
  `metalio_i2c1_external_lock*()` hooks let the firmware share one lock with its own I2C users. **Not verified on
  hardware.**
