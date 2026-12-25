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

## Choose your installation path

What decides whether OrbitInk can be installed is the reader's **partition table**, not
its name or chip. EEGO A4 readers leave the factory with two 5 MiB firmware slots;
OrbitInk, like the CrossPoint and CrossInk A4 builds it comes from, uses two 6.25 MiB
slots (`partitions.csv`):

| | Factory table | OrbitInk table |
| --- | ---: | ---: |
| First slot | `0x10000` | `0x10000` |
| Second slot | `0x510000` | `0x650000` |
| Slot size | 5,242,880 bytes | 6,553,600 bytes |
| After the slots | factory fonts at `0xa10000` | data from `0xc90000` |

An OrbitInk image does not fit a factory slot (2.1.0-beta.5 is 5,706,096 bytes, 463,216
over), and OrbitInk's second slot would cover the factory fonts: changing the table
changes data already on the reader. No OrbitInk procedure rewrites a table.

### Check the reader first (read-only)

With the reader connected by USB in download mode, from a checkout:

```sh
python3 scripts/a4_install_check.py --port <serial port> orbitink-eego_a4-v<version>.bin
```

It reads the partition table and the update selector only (two small reads, nothing is
written, no personal data), then prints the table it recognises, the active slot, the
capacity of the slot an update would write and the size the image needs. Exit status 0
means a qualified path; 1 means refused; 2 means the reader could not be read.

| The check says | The reader runs | Path |
| --- | --- | --- |
| `orbitink` | OrbitInk | [Updates or SD Card Firmware Update](#over-the-air-updates): qualified |
| `orbitink` | CrossPoint BookOrbit, or another CrossPoint/CrossInk build on the same table | [First install from the SD card](#first-install-over-crosspoint-bookorbit-or-another-derivative): qualified |
| `eego-factory` | the EEGO factory firmware, or a firmware that kept its table (Newt, for example) | **Not qualified.** Refused; do not flash |
| `not recognised` | anything else | **Refused**; do not flash |

The reader's own updaters check the real slot too: an SD Card Firmware Update or an
over-the-air update refuses an image larger than the slot it would write, before erasing
anything ("Firmware too large for partition").

### Private backup

Before any USB flash, keep a full copy of the flash, read-only:

```sh
python3 -m esptool --chip esp32s3 --port <serial port> read_flash 0 0x1000000 a4-backup.bin
```

**Never publish this file** or attach it to an issue: it holds the reader's identity
secret, its Wi-Fi settings and its screen calibration. Restoring it has not been tested on
a spare reader, so treat a restore as a last resort. After any USB flash, check
`Settings > System > Diagnostics`: the VCOM calibration line must not read "Not measured
yet" on a reader that had been calibrated.

## First install over CrossPoint BookOrbit or another derivative

A reader that runs CrossPoint BookOrbit (2.0.0.x) does not see OrbitInk over the air:
it looks for updates in its own repository, and its version compares as newer than
`0.1.0-alpha.1`. Install OrbitInk once from the SD card:

1. Copy `orbitink-eego_a4-v<version>.bin` anywhere on the SD card.
2. Go to `Settings > About > SD Card Firmware Update`, select the file and confirm.
3. The reader validates the image (header, checksum, SHA-256, board tag), writes it to
   the inactive firmware slot, switches to it and restarts.

At its first start, OrbitInk moves its data into one folder, `/.orbitink`: the
`/.crosspoint` folder is renamed (no file is copied, it takes milliseconds), and the items
of `/.crossink` (sync journal, BookOrbit server note, hyphenation packs, language fonts)
and `/.crossink-stats-backup` move inside it. Settings (`/.orbitink/crossink-settings.json`),
BookOrbit credentials, books, reading progress, highlights, bookmarks, statistics and
reading sessions waiting to be synchronized stay in the same files, and the reader
keeps the same BookOrbit device name and identifier, so BookOrbit sees the same device.
A power cut during the move is finished at the next start; a file that already exists at
its new place is left where it was and named in the diagnostics journal. If the card is
full or write-protected, the reader says so and changes nothing.

Restart the reader once after the update before you check the card on a computer: the
move then has finished, and a computer check finds at most a few clusters a power cut left
unused (no file is lost).

### Going back to an older firmware

Older firmwares (before 2.1.0-beta.3, the third beta; CrossPoint BookOrbit included) only know the old
folders. OrbitInk puts them back by itself before it installs an older image through the
Updates screen (other slot), an SD Card Firmware Update or the rescue mode; if that is not
possible, the older image is not installed.

Before a USB flash of an older firmware, use `Settings > Diagnostics > Actions > Prepare an
older firmware (USB flash)`, then flash it. Restarting OrbitInk instead moves everything
back into `/.orbitink`. Without the reader, rename `.orbitink` to `.crosspoint` on a
computer before the flash.

Before any firmware change, copy the `.orbitink` folder to a computer: it holds all
personal data.

## Over-the-air updates

`Settings > About > Check for Updates` reads the releases published on
`Springwip/OrbitInk` and offers the newest one for the device:

- Only release assets named `orbitink-<device>*.bin` are considered, where `<device>` is
  the firmware's own device type (`eego_a4`). Other projects name their files
  `firmware-*.bin`, so no other firmware can be installed this way.
- The release feed is compiled into the firmware; release data cannot point the updater
  to another host.
- The repository is public: no access token is compiled into OrbitInk builds.
- Drafts are invisible. Beta and release-candidate builds are published as pre-releases and
  are offered only on the **Beta** channel, in Settings > About > Update Channel; an alpha
  build is installed from the SD card only (the Alpha channel was retired in 2.1.0-beta.4,
  and a reader left on it moves to Beta). A test build (any `0.Y.Z` version included) starts
  on Beta, and a reader updated from 0.1.0-beta.1 on Stable moves to Beta once. The **From
  the SD card** channel never checks online.

### Version numbers

OrbitInk follows [SemVer](https://semver.org) and takes the version numbers of CrossPoint,
which it is based on. This cycle is aligned on CrossPoint 2.1.0: betas are `2.1.0-beta.N`
(`2.1.0-beta.3` is the third), release candidates `2.1.0-rc.N`, then the stable `2.1.0`. The
first test builds kept their earlier names and come first:
`0.1.0-alpha.1` < `0.1.0-beta.1` < `0.1.0-beta.2` < `2.1.0-beta.3` < `2.1.0-beta.4` < `2.1.0-rc.1` < `2.1.0`.
Development builds are named by `platformio.ini` (`[orbitink] version`) and, like CrossPoint's,
add the branch and short commit (`2.1.0-beta.3-dev-develop-4be8c60-eego_a4`); the release
workflow is started with the published version.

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
the root of the SD card and open the rescue mode:

- with the reader off or asleep, hold the Up side button and press Power, or
- keep Up and Power held while the reader restarts (after a Reset, for example).

After three crashes in a row at start-up, the reader opens it by itself. It does not
choose or go back to a firmware on its own: you pick the file. See also the
[user guide](https://github.com/Springwip/OrbitInk/wiki/User-guide#7-troubleshooting-issues--escaping-bootloop).

## Flashing over USB

The EEGO A4 can also be flashed from a computer with `esptool`. Writing the image at
`0x10000` always fills the first firmware slot and does not change which slot boots, so
prefer the SD Card Firmware Update unless the reader cannot start at all. A
`pio run -e eego_a4 -t upload` from a local checkout writes the boot selector too.

Run the [read-only check](#check-the-reader-first-read-only) first. On a factory table,
do not flash OrbitInk over USB: a `pio run -t upload` or a factory image also writes
OrbitInk's partition table, whose second slot covers the factory fonts.
