# Notices and attributions

OrbitInk is distributed under the MIT license in [LICENSE](LICENSE). Its source code
derives from the open-source projects below, whose copyright notices and licenses are
retained. Their contributors are credited in the Git history of this repository.

## Source code origin

| Project | License | Contribution |
| --- | --- | --- |
| [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) | MIT, Copyright (c) 2025 Dave Allie, Copyright (c) 2025 CrossPoint Reader organization | Original e-reader firmware |
| [CrossInk](https://github.com/uxjulia/CrossInk) | MIT | Reader engine, interface and device support |
| [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit) | MIT | BookOrbit synchronization, catalog and Home dashboard |
| [Kaft](https://github.com/maxvoltar/kaft-crosspoint) | MIT | Chapter segments of the book progress bar (`src/util/ChapterMarks.h`) |
| [Matcha Reader](https://github.com/eszter007/matcha-reader) | MIT, Copyright (c) 2026 Eszter Schuffert | French conjugation and agreement rules of the dictionary lookup (`src/util/InflectionRules.*`); recent pages history (`src/util/RecentPages.*`); HTML entities in chapters and sync positions (`lib/Epub/Epub/parsers/XhtmlDoctype.h`, `lib/EpubPosition/ChapterXmlFeed.h`) |
| [CrossMux](https://github.com/0x1abin/crossmux) | MIT | Reader tap zones as a three-by-three grid (`src/util/TapZones.h`) |
| [Witchhunt Reader](https://github.com/jpirnay/witchhunt-reader) | MIT | End of the free space search on a full exFAT card (`scripts/sdfat_patches/0011-*.patch`) |

OrbitInk was developed under the name CrossPoint BookOrbit until December 2026. The
changelog of that period is archived in
[docs/history/crosspoint-bookorbit-changelog.md](docs/history/crosspoint-bookorbit-changelog.md).

## Settings and findings from other projects

The projects below are not part of OrbitInk's code: no file or line was copied from them.
OrbitInk reuses settings values, measurements and field findings they published, written
anew in OrbitInk's own code and documentation, and names them where they are used.

| Project | License | What OrbitInk takes from it |
| --- | --- | --- |
| [CrossMux](https://github.com/0x1abin/crossmux) | MIT | Metalio E-Ink 4 Plus values: 1-bit SD card at 20 MHz, Wi-Fi in 802.11 b/g/n at 15 dBm without modem power saving, 10 % frontlight duty ceiling; the backup and install order of `docs/metalio-4plus/` |
| [Matcha Reader](https://github.com/eszter007/matcha-reader) | MIT (code) | Metalio I²C bus at 100 kHz |
| [crossink-xray](https://github.com/glaucon1984/crossink-xray) | MIT | Metalio E-Ink 4 Plus: size from which plain allocations go to PSRAM, with its measurement on a reader |
| [Witchhunt Reader](https://github.com/jpirnay/witchhunt-reader) | MIT (code) | EEGO A4 flash read over four data lines, with its measurement on a reader |
| RickyOS | Closed source since 1.2 | Idea only, from its public release notes: retry the board start-up after a failed first I²C access |
| Doceink | Binaries only | Field findings from its release notes, used in the Metalio 4 Plus reception checks |

## Interface translations

The French interface text started from the CrossPoint Reader and OrbitInk community
translations (MIT). Their translators are credited in those projects' Git history and
in the history of `lib/I18n/translations/` in this repository.

## Bundled and linked components

| Component | License | Location |
| --- | --- | --- |
| FreeInk SDK | See its repository | `freeink-sdk/` (Git submodule) |
| Tabler Icons | MIT | `assets/tabler-icons/` (Git submodule) |
| Hyphenation patterns | MIT, Apache-2.0, LPPL | `assets/hyphenation/`, `assets/hyphenation-extra/licenses/` |
| Built-in fonts (Bitter, ChareInk7, Lexend Deca, Noto Sans CJK SC, Noto Symbols) | SIL Open Font License | `lib/EpdFont/scalableFonts/licenses/` |
| Built-in UI fonts (Inter, IBM Plex Sans Hebrew, Noto Sans Arabic, Instrument Sans, Newsreader) | SIL Open Font License | `lib/EpdFont/builtinFonts/source/<family>/OFL.txt` |
| Expat | MIT | `lib/expat/` |
| OPDS parser portions | See `LICENSE.FreeInk` | `lib/OpdsParser/` |
| JSZip | MIT or GPLv3 (used under MIT) | `src/network/html/js/jszip.min.js` |
| EPDiy, Metalio E-Ink 4 Plus port (`metalio_eink4plus` build only) | LGPL-3.0, MIT (CloudZao), Apache-2.0 (gray waveforms) | `freeink-sdk/libs/display/epdiy/` (Git submodule of the SDK; see its `FREEINK.md` and `LICENSE`), changed by `patches/freeink-sdk/0011-epdiy-refused-framebuffers.patch` |

The dictionaries offered in Settings are not part of the firmware. They are made by
`scripts/build_dictionaries.py` from the French, Portuguese and English editions of
[Wiktionary](https://www.wiktionary.org), converted to StarDict by
[xxyzz](https://github.com/xxyzz/wiktionary_stardict), and shared under CC BY-SA 4.0; each archive
carries its credit and the list of changes.

The fonts offered in Manage Fonts are not part of the firmware either. They are made by
`scripts/build_font_catalog.py` and shared under the SIL Open Font License 1.1 (Domitian: at your
choice, that license, the AGPL-3.0 with a font exception or the LPPL 1.3c). The license of each
family is in the `licenses/` folder beside the files. Families whose license reserves their name are
published unmodified.

Libraries fetched at build time by PlatformIO (Arduino-ESP32, ESP-IDF, SdFat, JPEGDEC,
PNGdec, AnimatedGIF, ArduinoJson and others) keep their own licenses, listed in their
packages. One of them is linked into the published firmware under a copyleft license:

| Library | License |
| --- | --- |
| [WebSockets](https://github.com/Links2004/arduinoWebSockets) 2.7.3 | LGPL-2.1 |

OrbitInk's own source stays under the MIT license; a firmware binary that contains this
library is also subject to its terms. The matching source is this repository at the
release tag, with the library versions set in `platformio.ini`.

## External services

OrbitInk connects to a self-hosted [BookOrbit](https://github.com/bookorbit/bookorbit)
server through its KOReader-compatible API. OrbitInk is not affiliated with BookOrbit.
