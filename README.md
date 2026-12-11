<div align="center">

<img src="assets/branding/orbitink-banner.svg" alt="OrbitInk — Your reading. In sync." width="100%">

# OrbitInk

**Two readers. One library. One continuous reading experience.**

Personal E-Ink firmware · EEGO Reader A4 · Metalio E-Ink 4 Plus

</div>

## A personal project, shared as-is

> [!IMPORTANT]
> **OrbitInk is a strictly personal project, developed for my own reading needs. It is not a community firmware, a supported product or a project developed for other users.**

I share the source code and any published firmware releases for anyone who finds them useful. You are welcome to explore, use, modify or fork the code under the applicable licenses.

- No installation assistance, troubleshooting or individual technical support.
- No feature requests, support requests or requests to add devices.
- No commitment to review or respond to external issues, bug reports or pull requests.
- No promised release schedule, compatibility guarantee or obligation to continue development.

Development priorities, hardware choices and updates are determined solely by my personal needs. Anyone using the firmware is responsible for their installation, backups and recovery.

**Publicly available does not mean publicly maintained.**

## Documentation branch: vision and roadmap

This temporary branch records the proposed architecture and roadmap only. It is based on the stable A4 foundation and does not implement or validate new firmware features. The existing interface design and development branches remain separate.

- [Project vision and scope](SCOPE.md)
- [Target architecture](ARCHITECTURE.md)
- [Development roadmap](ROADMAP.md)
- [Hardware capability contract](docs/development/hardware-capabilities.md)
- [Upstream candidate register](docs/upstream/README.md)

**A4 is a text-reading target: native audio, narration playback, TTS and their dependencies must be excluded from its firmware builds.** Metalio audio remains conditional on physical validation and BookOrbit API feasibility.

## About OrbitInk

OrbitInk brings together a responsive EPUB reading experience, offline access and integration with [BookOrbit](https://github.com/bookorbit/bookorbit), my self-hosted reading ecosystem. Its purpose is to make reading comfortable and consistent across two selected devices while keeping maintenance, complexity and power consumption under control.

Stability, data integrity, accurate reading statistics and responsiveness take priority over adding features.

## Interface

The BookOrbit home theme brings reading progress, library discovery and reading statistics together in a customizable dashboard.

<table>
  <tr>
    <td align="center" width="33%"><img src="docs/images/screenshots/home.png" alt="BookOrbit Home page with the current book, reading streak, week, yearly goal, sync status and other books in progress"><br><em>BookOrbit Home</em></td>
    <td align="center" width="33%"><img src="docs/images/screenshots/library.png" alt="Library page with the server's Discover and Recently added shelves, catalog totals and the books on the card"><br><em>Library</em></td>
    <td align="center" width="33%"><img src="docs/images/screenshots/stats.png" alt="Statistics page with a year of reading, finish date forecast, next badge, reading moments, weekdays, totals and highlight of the day"><br><em>Reading statistics</em></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/images/screenshots/reader.png" alt="An EPUB chapter opening in the reader, with the status bar"><br><em>EPUB reading</em></td>
    <td align="center"><img src="docs/images/screenshots/dictionary.png" alt="A word held on the page and its dictionary definition"><br><em>Dictionary lookup</em></td>
    <td align="center"><img src="docs/images/screenshots/catalog.png" alt="The BookOrbit server catalog: continue reading, recently added, libraries, collections, authors, series and more"><br><em>BookOrbit remote catalog</em></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/images/screenshots/customize.png" alt="Editing the Home page on the reader: choosing among the dashboard layouts"><br><em>Dashboard customization</em></td>
    <td align="center"><img src="docs/images/screenshots/settings.png" alt="Settings, Display tab"><br><em>Settings</em></td>
    <td align="center"><img src="docs/images/screenshots/portal.png" alt="The local web portal's Home Screen tab: page tabs, layouts, a widget per slot and the reader's own preview of the page"><br><em>Web portal</em></td>
  </tr>
</table>

*Captured from the EEGO Reader A4 simulator profile (`eego-a4-simulator`), not photographed on the device: every screen is drawn by the firmware's own renderer from the current `main`, synced against a throwaway BookOrbit server. The books, text, dictionary and reading figures are fictional. `scripts/readme_gallery.py` regenerates the set. Grayscale, refresh and touch behaviour on the physical A4 can differ slightly.*

## Hardware

| Device | Status |
| --- | --- |
| **EEGO Reader A4** | Primary device; working firmware, physical regression testing and first OrbitInk release preparation. |
| **Metalio E-Ink 4 Plus** | Experimental port in `beta`; firmware and simulator builds available as development work, physical validation pending. |

These are the only hardware targets. Xteink and other legacy devices are outside the project's scope, even where inherited code or simulator compatibility remains temporarily necessary. Each supported device has its own firmware build and hardware-specific implementation, sharing the reading and synchronization layers wherever practical.

The Metalio port must not compromise the A4 firmware. Display waveforms, grayscale rendering, touch, buttons, frontlight, RTC, battery gauge, storage and sleep behavior require verification on the physical device. Factory firmware and calibration information will be backed up or recorded where accessible before installing experimental firmware. The Metalio is not yet a validated release target.

## Reading experience

- Configurable EPUB typography, fonts, spacing and page layouts.
- Touch and button navigation, dictionary lookup, bookmarks and highlights.
- Memory-aware glyph, cover and metadata caches, page lookahead and reduced microSD accesses.
- Device-specific E-Ink refresh, grayscale and frontlight optimizations where supported.
- Offline reading, local reading statistics and a configurable reading interface.
- Local web portal for file transfer and home-screen customization.

## Languages

The reader interface is available in English and French. Both are built into the firmware, so they need no download and always match the installed version; English is the fallback. Other interface languages are not maintained. Book languages, dictionaries, hyphenation and fonts are not affected. The local web portal is in English only for now. See the [localization policy](docs/development/localization-policy.md).

## Connected by BookOrbit

BookOrbit is the central service in the OrbitInk ecosystem, not an optional secondary development priority.

| Capability | Scope |
| --- | --- |
| Reading progress | Bidirectional synchronization, conflict handling and deferred updates |
| Reading statistics | Session uploads, goals, streaks and reading history |
| Annotations | Highlight and bookmark synchronization |
| Remote library | EPUB browsing and downloading, authors, series, collections and SmartScopes |
| Home dashboard | Customizable pages, layouts, widgets and library shelves |
| Web portal | Dashboard editing and preview, local file management |
| Offline reading | Downloaded books, cached information and persistent synchronization queues |

Connected features require a compatible BookOrbit server and credentials. They use the BookOrbit integration and its compatible synchronization APIs. Local reading remains available without a network connection.

The personal reading ecosystem also includes KOReader-compatible devices and BookOrbit for iOS, currently used for audiobook listening. Native audiobook playback on the Metalio, with compatible progress synchronization, is a future research area, subject to hardware and server capabilities. No separate TTS server is part of this plan.

## Current development

OrbitInk has moved beyond its initial identity migration. The A4 is the priority for consolidation; the Metalio remains experimental until the device can be tested.

The current A4 stabilization work includes the three-reading VCOM calibration, dictionary indexing without watchdog resets, RTC updates after NTP synchronization, selected upstream fixes, and the dedicated A4 simulator. The VCOM and dictionary fixes have been exercised on physical hardware in the `f4e98f4` test firmware. Final integration and release validation are separate from these successful tests.

Repository cleanup removes unnecessary legacy device code and community infrastructure while retaining required dependencies, tests, licenses and upstream attribution. Existing persistent data paths, synchronization identifiers and user data must remain compatible unless an explicit, tested migration is provided.

### OrbitInk Next

OrbitInk Next is a separate development program built on the shared A4 and Metalio foundation. Features are implemented in distinct, reviewable lots, with build checks, tests, memory budgets and physical validation before promotion into the release line.

| Lot | Development focus | Status |
| --- | --- | --- |
| 1. Diagnostics | Optional rotating SD logs, memory, battery, VCOM and synchronization status, benchmarks and sanitized reports through the web portal | Implemented on development branch; hardware validation pending |
| 2. BookOrbit Advanced | Smart offline library, improved synchronization and recovery, reading continuity and shared settings where APIs permit | In development |
| 3. Performance & Power | Rendering, caching, storage access, CPU/Wi-Fi efficiency, startup and battery life | Planned |
| 4. Reading Experience | Reading profiles, navigation, dictionary indexing feedback and interface refinements | Planned |
| 5. Firmware Management | Safe backups, updates, recovery, diagnostics and compatibility checks | Planned |
| 6. Audio | Native audiobook playback and BookOrbit progress compatibility on Metalio | Research; dependent on hardware and APIs |

Diagnostics are opt-in: SD logging is disabled by default. The first implementation adds approximately 32 kB to the A4 firmware in its development build. Actual power consumption and performance still require measurement on the device.

The existing six-lot status above is retained as the baseline; the proposed expanded plan is in [ROADMAP.md](ROADMAP.md). The roadmap describes personal development goals, not promises to external users. Features may be revised, postponed or abandoned when technical constraints, available memory or personal priorities require it.

## Development and validation model

| Branch | Purpose |
| --- | --- |
| `main` | Validated A4 release foundation |
| `beta` | Integration of A4 changes and experimental Metalio support |
| `develop/orbitink-next` | New feature development, based on `beta` |
| `tools/metalio-probe` | Temporary, separate hardware inspection tool; not merged into firmware branches |

Short-lived correction and integration branches are removed once their work has been safely merged. Changes are consolidated in `main`, integrated into `beta` and then carried into OrbitInk Next without overwriting ongoing work.

The project follows several practical rules:

- Monitor CrossPoint Reader, FreeInk SDK, CrossInk, CrossInk BookOrbit, BookOrbit, EchoPoint and Matcha Reader, and selectively integrate relevant improvements rather than automatically following every upstream change.
- Keep device-specific features isolated and monitor flash, RAM, PSRAM, performance and power budgets.
- Use automated builds, native tests and device-specific simulator integration tests, supplemented by real hardware testing.
- Preserve the exact validated functional content between physical testing and merging. Additional functional changes require renewed validation.
- Keep debug binaries and their matching ELF, link map and checksums for crash analysis where produced by the build workflow.
- Protect local books, settings, synchronization queues and device identity during updates, rollback and migrations.

## Builds and releases

Firmware binaries, when published, are available on the [GitHub Releases page](https://github.com/Springwip/OrbitInk/releases). The first OrbitInk A4 release is being prepared independently of OrbitInk Next. A development build or successful compilation is not a guarantee of hardware compatibility.

Releases are shared as-is, without technical support, guarantees, a fixed publication schedule or a commitment to future updates. Before flashing, verify the hardware target, back up the microSD and retain an appropriate recovery procedure. Experimental Metalio builds must not be treated as validated daily-use firmware.

See the [BookOrbit home documentation](docs/bookorbit-home.md) for dashboard customization.

## Acknowledgements

OrbitInk would not exist without the incredible work of the developers, contributors and communities behind these open-source projects:

- [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) — the foundational e-reader firmware and reading experience.
- [CrossInk](https://github.com/uxjulia/CrossInk) — firmware enhancements, features and technical improvements.
- [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit) — the integration of BookOrbit into the e-reader experience.
- [BookOrbit](https://github.com/bookorbit/bookorbit) — the self-hosted reading ecosystem at the heart of my personal setup.

OrbitInk incorporates and adapts code, ideas, features and technical approaches from these projects. It is not a firmware written entirely from scratch, nor do I claim ownership of the original work of their contributors.

My goal is to bring these remarkable contributions together, adapt them to my own devices and refine the experience for my personal needs. A sincere thank you to everyone who makes this work possible.

OrbitInk is independent and is not an official release of, endorsed by, or affiliated with these projects. Their teams are not responsible for OrbitInk or its support.

## Licensing

OrbitInk is distributed under the MIT license in [LICENSE](LICENSE). Original copyright notices, third-party attributions and applicable license obligations are documented in [NOTICE.md](NOTICE.md). Components with their own licenses remain subject to those licenses.

---

<div align="center">

**ORBITINK**

*Your reading. In sync.*

</div>
