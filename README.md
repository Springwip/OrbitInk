# OrbitInk · metalio-probe (temporary tool branch)

`tools/metalio-probe` holds a **temporary, read-only hardware diagnostic tool** for the Metalio E-Ink 4 Plus. It
is used once, when the device arrives, before OrbitInk is installed or the manufacturer firmware is touched.

This branch is an orphan: it shares no history with `main` or `beta`, contains no OrbitInk firmware code, and
**must never be merged** into either of them. OrbitInk is a strictly personal project; this tool is not offered as
a product and comes with no support.

## Status

| Item | Status |
| --- | --- |
| Tool implemented | Yes (v0.1.0) |
| Automated tests | 124 tests pass on Linux and macOS (GitHub Actions, `macos-latest`) |
| Simulator validation | Full run against a simulated ESP32-S31 driven by the real esptool 5.7.0 |
| Physical device validation | **Never run on a real Metalio E-Ink 4 Plus.** The first real run is also its first validation. |
| Integrated into `main` or `beta` | No, and never will be |

## What it does

1. Checks the computer: Python 3.10+, esptool 5.7.0 with the `esp32s31` target, espefuse support, free disk space,
   and an output folder outside any Git repository.
2. Records optional manual observations (firmware version shown on screen, board revision, panel label, VCOM
   shown in settings, Bluetooth and battery values from the test menu).
3. Detects the USB serial port and helps put the reader into download mode (automatic reset first, then a
   step-by-step BOOT + power-on guide).
4. Refuses any chip other than the ESP32-S31.
5. Reads chip identity and revision, embedded PSRAM, crystal, MAC, ROM security info and every eFuse.
6. Identifies the flash (JEDEC ID, size, status registers, SFDP).
7. Makes **two full flash dumps in the same session**, with no manufacturer-firmware reboot in between, compares
   their SHA-256 and checks them against an MD5 computed by the chip itself.
8. Analyses the dump offline: bootloader (expected at 0x2000 on the S31), partition table and its difference with
   the manufacturer's published table, applications, active OTA slot, NVS, coredump, hints in the firmware.
9. Optionally, after both dumps: reboots into the manufacturer firmware, captures its boot log and sends one
   read-only `@VCOM panel.get` request (calibrated VCOM and panel ID, stored in the separate Bluetooth chip).
10. Writes the reports and a manual restore procedure.

Every reported value is tagged **extracted** (read from the device), **deduced** (derived from extracted data),
**documentation** (manufacturer sources only) or **manual observation**. Unreadable items are listed with the
reason, followed by technical recommendations for OrbitInk.

## Usage (macOS)

```sh
git clone --branch tools/metalio-probe --single-branch https://github.com/Springwip/OrbitInk.git metalio-probe
cd metalio-probe
./metalio-probe --simulation   # dress rehearsal with an invented device
./metalio-probe                # on arrival, with the reader connected over USB-C
```

The launcher finds Python 3.10+ (Homebrew or python.org; Apple's Python 3.9 is too old for esptool 5), creates an
isolated `.venv/` and installs the pinned versions from `requirements.txt`. That install is the only network
access; the tool itself refuses all network connections.

Useful options: `--port /dev/cu.usbmodemXXXX`, `--sortie DIR` (output root), `--sans-journal` (skip the reboot and
boot log), `--duree-journal 40`, `--analyser DUMP.bin` (offline re-analysis), `./metalio-probe tests`.
The interactive prompts and generated reports are in French.

## Output

Default location: `~/Documents/metalio-probe/metalio-4plus-YYYYMMDD-HHMMSS/`.

| Folder | Content | Share? |
| --- | --- | --- |
| `brut/` | both full dumps, `SHA256SUMS`, eFuses, full NVS, chip info, partition table, boot log, VCOM reply | **Never** |
| `rapports/` | full Markdown and JSON reports (contain MAC and identifiers), `partitions.csv` | Personal use |
| `partage/` | redacted Markdown and JSON reports, meant to be shared for analysis | Yes |
| `restauration/` | manual procedure to restore the manufacturer firmware | Personal use |

The redacted report masks MAC addresses, unique IDs, serial number, eFuse key blocks, NVS text and binary values,
passwords, network names and IP addresses.

**Extracted data must never be committed**, not even to this branch: the repository is public. `.gitignore`
excludes every output name, and the tool refuses an output folder inside a Git repository.

## Read-only precautions

- **Single choke point guard** (`metalio_probe/safety.py`): every packet esptool sends to the chip is decoded
  before it leaves. Only read commands pass. Flash write and erase, code execution, eFuse burning and unknown
  commands are refused before a single byte is sent. Register writes are limited to three volatile S31 blocks,
  the SPI controller may only trigger flash read commands (RDID, RDSR, SFDP, UID), and the eFuse block is never
  writable.
- **No write path in the code**: `ReadOnlyDevice` exposes reads only, and a test scans the source and fails if any
  write, burn or process-spawning call appears.
- **Manufacturer firmware console**: the only frame the tool can send is `@VCOM {"id":N,"cmd":"panel.get"}`.
- **No network**: IP connections are blocked in-process; esptool network ports are refused.
- **Restore is documentation only**: the tool never runs it.
- Dumps are made read-only on disk; an interrupted dump is renamed `*.incomplet` and never used.
- If secure download mode, Secure Boot or flash encryption prevents a step, that step stops and the report
  explains the limitation. No bypass is attempted.

Known limits until the device is in hand: the download-mode key combination, the USB interface the manufacturer
firmware exposes, the presence of the `@VCOM` service in firmware v2.0.90 and stub behaviour on the real chip
revision are unconfirmed. Tests do not prove real ROM or macOS USB behaviour.

## Deletion conditions

The branch is deleted **only after Joel's explicit approval**, once:

1. the extraction has run and both dumps are identical and verified (`shasum -a 256 -c SHA256SUMS`);
2. the raw folder is stored in two places outside any Git repository;
3. the results have been analysed and compared with OrbitInk's hardware assumptions;
4. the firmware has been adapted on `beta`;
5. the relevant technical knowledge (no personal data, no binaries) is in OrbitInk's permanent documentation;
6. the tool and restore procedure are archived locally.

No file from this tool may remain in `main` or `beta`. Details: [docs/fin-de-vie.md](docs/fin-de-vie.md).

## Further documentation

- [docs/sources-et-verifications.md](docs/sources-et-verifications.md): esptool/espefuse ESP32-S31 support checked
  version by version, manufacturer sources studied, open questions.
- [docs/fin-de-vie.md](docs/fin-de-vie.md): end-of-life procedure.

## Acknowledgements and licence

Built on [esptool and espefuse](https://github.com/espressif/esptool) by Espressif (GPL-2.0-or-later, used as
installed dependencies, not redistributed). Hardware reference values come from the manufacturer's
[CloudZao/Metalio-E-INK4-Plus](https://github.com/CloudZao/Metalio-E-INK4-Plus) project (MIT). OrbitInk itself
builds on CrossPoint Reader and CrossInk; see the `main` branch for full acknowledgements.

This tool is released under the MIT licence (see [LICENSE](LICENSE)).
