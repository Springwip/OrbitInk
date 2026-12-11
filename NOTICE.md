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

OrbitInk was developed under the name CrossPoint BookOrbit until December 2026. The
changelog of that period is archived in
[docs/history/crosspoint-bookorbit-changelog.md](docs/history/crosspoint-bookorbit-changelog.md).

## Interface translations

The French interface text started from the CrossPoint Reader and CrossInk community
translations (MIT). Their translators are credited in those projects' Git history and
in the history of `lib/I18n/translations/` in this repository.

## Bundled and linked components

| Component | License | Location |
| --- | --- | --- |
| FreeInk SDK | See its repository | `freeink-sdk/` (Git submodule) |
| Tabler Icons | MIT | `assets/tabler-icons/` (Git submodule) |
| Hyphenation patterns | MIT, Apache-2.0, LPPL | `assets/hyphenation/`, `assets/hyphenation-extra/licenses/` |
| Built-in fonts (Bitter, ChareInk7, Lexend Deca, Noto Sans CJK SC, Noto Symbols) | SIL Open Font License | `lib/EpdFont/scalableFonts/licenses/` |
| Expat | MIT | `lib/expat/` |
| OPDS parser portions | See `LICENSE.FreeInk` | `lib/OpdsParser/` |
| JSZip | MIT or GPLv3 (used under MIT) | `src/network/html/js/jszip.min.js` |
| EPDiy, Metalio E-Ink 4 Plus port (`beta` branch only, `metalio_eink4plus` build) | LGPL-3.0, MIT (CloudZao), Apache-2.0 (gray waveforms) | `lib/EpdiyMetalio/` (see its `README.md` and `LICENSE`) |

Libraries fetched at build time by PlatformIO (Arduino-ESP32, ESP-IDF, SdFat, wolfSSL,
JPEGDEC, PNGdec, AnimatedGIF, ArduinoJson, WebSockets and others) keep their own
licenses, listed in their packages.

## External services

OrbitInk connects to a self-hosted [BookOrbit](https://github.com/bookorbit/bookorbit)
server through its KOReader-compatible API. OrbitInk is not affiliated with BookOrbit.
