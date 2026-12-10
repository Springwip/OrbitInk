---
title: Installation
nav_order: 2
---

# Installation

## Supported Devices

- EEGO Reader A4 (primary development target)
- Xteink X3, X4

The Xteink X4 Pro and X4 Classic, the Seeed Studio Sticky and the BOOX Picco remain
inherited build targets in `platformio.ini`, but this repository neither builds nor
releases firmware for them. Use [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit)
for those readers.

## Firmware Files

Firmware comes from this repository's own releases, as `firmware-eego_a4-v<version>.bin` and `firmware-x3-x4-v<version>.bin`, or from a build of the `eego_a4` or `default` environment made with the [development guide](./development/getting-started.md). The repository is private, so its releases page only opens for accounts with access to it. Use only an image built for the exact device model. The [performance notes](./eego-a4-performance.md) also describe the debug build and SD card update path.

The instructions below are inherited installation methods; verify device-specific support before flashing. The [upstream CrossInk BookOrbit releases](https://github.com/agosez/CrossInk-Bookorbit/releases) do **not** contain this repository's downstream A4 changes.

## Over-the-air updates

`Settings > System > Check for Updates` reads the releases **published** in this repository and offers the newest one for the device. A draft is invisible to readers: the release workflow creates a draft, and nothing is offered until it is published. A release candidate (a pre-release) is only offered when **Include Release Candidates** is on.

### The update token

The repository is private, so a reader has to identify itself to GitHub to see a release and download its firmware. It does so with a token that is put into the firmware when it is built:

- The token is a fine-grained personal access token limited to this repository, with one permission: **Contents: Read-only**. It cannot write anything.
- It is stored as the `OTA_READ_TOKEN` Actions secret (`Settings > Secrets and variables > Actions`). The release, release-candidate and manual firmware workflows pass it to the build; CI builds do not get it.
- A firmware built without it (a local build, or one made while the secret is not set) works normally but finds no update. Give a local build the token with `CROSSINK_OTA_TOKEN=<token> pio run -e eego_a4`.
- **Firmware files built with the token contain it in clear.** Keep the `.bin` files, the release assets and the workflow artifacts (`firmware.elf` too) inside this private repository; never post one in a public place. If a file leaks, revoke the token on GitHub and follow the renewal steps below.

### Renewing the token

Fine-grained tokens expire. Each release carries the value the secret had when it was built, so a reader keeps the token of the firmware it runs:

1. Create the new token **before** the old one expires, and store it in `OTA_READ_TOKEN`.
2. Publish a release. It is built with the new token.
3. Let every reader install it over the air while the old token still works.

A reader that missed that window is told the update failed, because GitHub no longer accepts its token. Install a current firmware once from the SD card ([SD Card Firmware Update](#sd-card-firmware-update)); over-the-air updates work again from there.

### Version numbers

A version reads `2.0.0.1+bookorbit.2`: the CrossInk version (`2.0.0`), then this repository's own release counter (`.1`), then the CrossInk BookOrbit release it is based on (`+bookorbit.2`). The fourth number goes up by one with each release published here and is never reset: after merging a newer CrossInk BookOrbit release, `2.0.0.3+bookorbit.2` becomes for example `2.0.1.4+bookorbit.1`. Readers compare the four numbers first, so each release is seen as newer than the previous one. The version is set in `platformio.ini` (`[crossink] version`); the release workflow is started with that version, plus `-rc1`, `-rc2`... for a release candidate.

## Web Installation via USB

#### For new installs and updates.

1. Obtain the correct `firmware-*.bin` for your device (see [Firmware Files](#firmware-files)).
2. Open the [CrossPoint flash tools](https://crosspointreader.com/#flash-tools), select
   your device model and choose the custom-firmware option.
3. Give it the downloaded `firmware-*.bin` and start the flash, keeping the reader
   connected through the download-mode and flashing steps.

## USB Drive

On the EEGO A4, choose `Home > File Transfer > USB Drive` to expose the SD card to
your computer. Eject the drive from the computer before disconnecting it; the
reader restarts to Home when the drive is safely ejected or the cable is
removed.

## SD Card Firmware Update

#### For a device that already runs CrossInk (upstream or this fork). Works on USB-locked devices.

1. Obtain the correct `firmware-*.bin` for your device (see [Firmware Files](#firmware-files)).
2. Place it anywhere on the SD card.
3. Go to `Settings > System > SD Card Firmware Update`, navigate to the `.bin` file and
   update.

## Reverting to upstream CrossInk

Flash an upstream build with CrossInk's own
[web installer](https://inky.crossink.dev/#flash-tools), or place an upstream
`firmware-*.bin` on the SD card and use the SD Card Firmware Update above. Settings,
books and reading progress live on the SD card and survive the swap in both directions.
Highlights and bookmarks stay stored too, but upstream does not read the content-keyed
files this fork keeps them in, so they are invisible there — everything returns when the
fork is flashed back.

## Command Line

These instructions are for macOS and Linux, and for the ESP32-C3 devices (X3 and X4).
For the EEGO A4, use the web installer or the SD Card Firmware Update above.

Install `esptool`:

```sh
pip3 install esptool
```

Obtain the correct `firmware-*.bin` (see [Firmware Files](#firmware-files)), then connect
your device with USB-C.

Find the device port:

```sh
# Linux
dmesg | grep tty

# macOS
ls /dev/cu.*
```

Flash the firmware:

```sh
# Linux
esptool.py --chip esp32c3 --port /dev/ttyACM0 --baud 921600 write_flash 0x10000 /path/to/firmware.bin

# macOS
esptool.py --chip esp32c3 --port /dev/cu.usbmodem2101 --baud 921600 write_flash 0x10000 /path/to/firmware.bin
```

Replace the port and firmware path with your actual values.
