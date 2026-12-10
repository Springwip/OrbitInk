# CrossPoint BookOrbit

**A performance-focused e-reader firmware, optimized for the EEGO Reader A4.**

CrossPoint BookOrbit is an independently maintained downstream firmware in the CrossPoint Reader family. It combines the BookOrbit reading ecosystem inherited from CrossInk BookOrbit with dedicated application-layer optimizations for the EEGO A4 and other PSRAM-equipped readers.

The aim is simple: less waiting, fewer unnecessary storage operations, and a reading experience that feels native to the hardware, without sacrificing offline use or compatibility with existing books.

## Project at a glance

| | |
| --- | --- |
| Primary device | **EEGO Reader A4** (ESP32-S3, 8 MB PSRAM, 768 × 552 e-ink display) |
| Additional release targets | Xteink X3 and X4 (shared firmware build) |
| Development focus | Reader responsiveness, efficient memory use, storage access and BookOrbit integration |
| Current development baseline | CrossInk v2.0.0 / CrossInk BookOrbit v2.0.0+bookorbit.2 |
| Distribution | [GitHub Releases](https://github.com/Springwip/crosspoint-bookorbit/releases) for EEGO A4 and X3/X4; first release pending |
| License | [MIT](LICENSE), with applicable third-party licenses |

## What makes this project different

The EEGO A4 performance line adapts the firmware to the capabilities of its hardware rather than treating every reader like a memory-constrained ESP32-C3 device. Its changes include original work in this repository as well as selected and adapted upstream improvements.

| Area | Improvements |
| --- | --- |
| Reading engine | Reusable page lookahead, fewer chapter-file accesses, cached page tables, reduced grayscale rendering work |
| Responsiveness | Reader overlays composed in RAM; unnecessary loading popups avoided; progress and entry-state writes moved away from the critical rendering path where safe |
| Memory | Larger glyph and cover caches in PSRAM, with eviction and low-memory fallbacks |
| Storage | Fewer repeated microSD lookups, bulk reads, retained library indexes and independent display/SD bus access on the A4 |
| Home and library | Cached covers and reading data, deferred metadata work, faster navigation and fewer full scans |
| Connectivity | Selected network screens open without a restart on the A4 when sufficient memory is available |
| E-ink display | Updated FreeInk SDK with automatic panel VCOM calibration on the A4, improving static-page clarity on the tested device |

These improvements are documented in the [EEGO A4 performance notes](docs/eego-a4-performance.md) and the [changelog](CHANGELOG.md). They describe implementation changes, not guaranteed speed or battery-life improvements on every device. The latest A4 work is recorded under **Unreleased**.

## BookOrbit, integrated into the reading experience

![BookOrbit Home: current reading, library and statistics pages](docs/images/bookorbit-home/overview.png)

The inherited BookOrbit integration provides:

- Two-way reading-position, highlight and bookmark synchronization, including smart conflict handling and optional sync on sleep.
- Reading-session uploads for statistics, streaks and goals.
- A customizable Home dashboard with up to five pages, twenty widgets and configurable layouts.
- Direct browsing and downloading of EPUBs from a self-hosted [BookOrbit](https://github.com/bookorbit/bookorbit) server, including authors, series, collections and SmartScopes.
- Offline access to downloaded books, local reading statistics and cached dashboard data.
- A web portal for configuring dashboard layouts and previewing them on the device.

BookOrbit uses its KOReader-compatible API; a sufficiently recent server and KOReader sync credentials are required for connected features. See the [BookOrbit integration guide](docs/bookorbit-integration.md) for setup, limitations, synchronization and catalog behavior, and the [Home customization guide](docs/bookorbit-home.md) for layouts and widgets.

## Hardware targets

| Device | Status in this repository |
| --- | --- |
| **EEGO Reader A4** | Primary development and optimization target |
| Xteink X3 / X4 | Additional release targets; shared build with tighter flash and RAM limits |

X4 Pro, X4 Classic, Seeed reTerminal Sticky and BOOX Picco remain inherited source/build targets, but are no longer included in this project's release or release-candidate workflows.

Release or build targeting is not a claim of physical testing or release validation. Some optimizations require PSRAM, and device-specific features vary. The X3/X4 build omits OPDS due to flash constraints; the standalone KOReader Sync provider was removed upstream in the BookOrbit line, although BookOrbit itself uses the compatible API.

## Installation and development

The [GitHub Releases page](https://github.com/Springwip/crosspoint-bookorbit/releases) is the distribution point for this project. The [stable release workflow](.github/workflows/release.yml) and [release-candidate workflow](.github/workflows/release_candidate.yml) are configured to produce two firmware builds:

| Release asset (stable naming) | Device |
| --- | --- |
| `firmware-eego_a4-v<version>.bin` | EEGO Reader A4 |
| `firmware-x3-x4-v<version>.bin` | Xteink X3 / X4 |
| `crossink-languages-<version>.zip` | Matching SD-card language and hyphenation packs |

The first release is pending. Until a matching release is published, build from source. Do not use another project's binary expecting it to include this repository's A4 improvements.

Independent over-the-air language catalog publication requires a signing secret and GitHub Pages. Without that configuration, the release workflows skip catalog publication and still package the SD-card language archive. The firmware retains its inherited download catalog.

To build the primary target from source with PlatformIO, follow the [development setup](docs/development/getting-started.md), including the required SDK dependencies, then run:

```sh
pio run -e eego_a4
```

For hardware-specific flashing and recovery precautions, consult the [installation guide](docs/installation.md). The inherited OTA configuration still points to CrossInk BookOrbit's upstream release feed; it is not an independent update channel for this project. Avoid using it to update a local build if you intend to retain the A4 performance changes.

On-device product names and the firmware version baseline remain inherited for now. Release binaries and OTA updates are separate: the release workflows target this repository, while the inherited OTA feed still targets upstream.

## Documentation

| Guide | Content |
| --- | --- |
| [Project scope](SCOPE.md) | Development direction and boundaries |
| [EEGO A4 performance](docs/eego-a4-performance.md) | Architecture, optimizations and measurement |
| [BookOrbit integration](docs/bookorbit-integration.md) | Account setup, sync, catalog and clock |
| [BookOrbit Home](docs/bookorbit-home.md) | Widgets, layouts and web editor |
| [Reader features](docs/reader-features.md) | Reading controls and capabilities |
| [User guide](docs/user-guide.md) | Everyday use |
| [Installation](docs/installation.md) | Firmware installation and recovery |
| [Documentation index](docs/index.md) | All user and developer guides |
| [Changelog](CHANGELOG.md) | Development history and upstream provenance |

## Project heritage and credits

CrossPoint BookOrbit builds on the work of several open-source projects:

- [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) — original e-reader firmware and community.
- [CrossInk](https://github.com/uxjulia/CrossInk) — downstream reader improvements and additional capabilities.
- [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit) — BookOrbit integration and the immediate upstream baseline.
- [BookOrbit](https://github.com/bookorbit/bookorbit) — self-hosted library and reading synchronization ecosystem.

Springwip maintains this downstream development line with a particular emphasis on EEGO A4 performance. Upstream features and imported fixes remain credited to their respective authors. This project is not an official distribution of any of the above projects.

See [LICENSE](LICENSE) and the existing third-party notices for licensing information.
