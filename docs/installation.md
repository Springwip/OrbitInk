---
title: Installation
nav_order: 2
---

# Installation

## Supported devices

| Device | Firmware file | Status |
| --- | --- | --- |
| EEGO Reader A4 | `orbitink-eego_a4-v<version>.bin` | Supported |
| Metalio E-Ink 4 Plus | Test builds from the **CI (build)** workflow (`build (metalio_eink4plus)` job artifact), or on demand from **Build firmware (manual)**; not in releases yet | In development, not validated on hardware |

Use only an image built for your exact device. Every OrbitInk image carries a board tag,
and the reader refuses to install an image tagged for another board.
OrbitInk does not build firmware for any other reader.

## Firmware files

Firmware comes from the [OrbitInk releases](https://github.com/Springwip/OrbitInk/releases),
or from a local build of the `eego_a4` environment (see the
[development guide](./development/getting-started.md)). The
[performance notes](./eego-a4-performance.md) describe the debug build.

## First install over CrossPoint BookOrbit

A reader that runs CrossPoint BookOrbit (2.0.0.x) does not see OrbitInk over the air:
it looks for updates in its own repository, and its version compares as newer than
`0.1.0-alpha.1`. Install OrbitInk once from the SD card:

1. Copy `orbitink-eego_a4-v<version>.bin` anywhere on the SD card.
2. Go to `Settings > About > SD Card Firmware Update`, select the file and confirm.
3. The reader validates the image (header, checksum, SHA-256, board tag), writes it to
   the inactive firmware slot, switches to it and restarts.

Nothing on the SD card is moved or converted. Settings (`/.crosspoint/crossink-settings.json`),
BookOrbit credentials, books, reading progress, highlights, bookmarks, statistics and
reading sessions waiting to be synchronized are read from the same files, and the reader
keeps the same BookOrbit device name and identifier, so BookOrbit sees the same device.

### Going back to CrossPoint BookOrbit

Use the same SD Card Firmware Update with the last CrossPoint BookOrbit image
(`firmware-eego_a4-*.bin`). Because OrbitInk 0.1.0-alpha.1 kept
every data folder and identifier, the previous firmware finds its data unchanged.
Before any firmware change, copy the `.crosspoint`
folder to a computer: it holds all personal data.

## Over-the-air updates

`Settings > About > Check for Updates` reads the releases published on
`Springwip/OrbitInk` and offers the newest one for the device:

- Only release assets named `orbitink-<device>*.bin` are considered, where `<device>` is
  the firmware's own device type (`eego_a4`). Other projects name their files
  `firmware-*.bin`, so no other firmware can be installed this way.
- The release feed is compiled into the firmware; release data cannot point the updater
  to another host.
- The repository is public: no access token is compiled into OrbitInk builds.
- Drafts are invisible. Alpha, beta and release-candidate builds are published as
  pre-releases and are offered only on the **Beta** channel (betas and candidates) or the
  **Alpha** channel (every test build), in Settings > About > Update Channel. A test build
  starts on Beta, and a reader updated from 0.1.0-beta.1 on Stable moves to Beta once. The **Manual (SD card)** channel never checks online.

### Version numbers

OrbitInk follows [SemVer](https://semver.org). Pre-releases come in this order:
`0.1.0-alpha.1` < `0.1.0-alpha.2` < `0.1.0-beta.1` < `0.1.0-rc.1` < `0.1.0`. The
version is set in `platformio.ini` (`[crossink] version`), and the release workflow is
started with the same value.

## USB Drive

On the EEGO A4, choose `Home > File Transfer > USB Drive` to expose the SD card to
your computer. Eject the drive from the computer before disconnecting it; the
reader restarts to Home when the drive is safely ejected or the cable is
removed.

## SD Card Firmware Update

1. Copy the firmware file for your device anywhere on the SD card.
2. Go to `Settings > About > SD Card Firmware Update`, navigate to the `.bin` file and
   update.

If an update leaves the reader unable to start normally, put a working firmware file on
the root of the SD card and use the recovery mode described in the
[user guide](./user-guide.md#7-troubleshooting-issues--escaping-bootloop).

## Flashing over USB

The EEGO A4 can also be flashed from a computer with `esptool`. Writing the image at
`0x10000` always fills the first firmware slot and does not change which slot boots, so
prefer the SD Card Firmware Update unless the reader cannot start at all. A
`pio run -e eego_a4 -t upload` from a local checkout writes the boot selector too.
