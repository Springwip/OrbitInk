<div align="center">

<img src="assets/branding/orbitink-banner.svg" alt="OrbitInk — Your reading. In sync." width="100%">

# OrbitInk

**Two readers. One library. One continuous reading experience.**

Personal E-Ink firmware · EEGO Reader A4 · Metalio E-Ink 4 Plus

</div>

---

## Designed around reading

OrbitInk is a personal E-Ink firmware centered on reading comfort, responsiveness, offline access and seamless synchronization with [BookOrbit](https://github.com/bookorbit/bookorbit).

Its purpose is deliberately narrow: create a coherent reading experience across two carefully selected devices, without the maintenance burden of supporting unrelated hardware.

> Read more. Wait less. Stay in sync.

## Philosophy

| Principle | Purpose |
| --- | --- |
| **Read** | Put the reading experience first. |
| **Sync** | Keep reading progress and statistics consistent. |
| **Optimize** | Make effective use of each device's hardware. |
| **Simplify** | Reduce unnecessary complexity and distractions. |
| **Own** | Keep control of the personal reading ecosystem. |

## Hardware

| Device | Development status |
| --- | --- |
| **EEGO Reader A4** | Primary device; migration and regression validation |
| **Metalio E-Ink 4 Plus** | Second device; adaptation and physical validation pending |

OrbitInk targets these two devices exclusively. A common software foundation will support dedicated hardware modules and separate firmware binaries.

## Reading experience

The initial firmware scope includes the following capabilities, subject to migration and validation:

- EPUB reading with configurable typography and layouts.
- Responsive page rendering and library navigation.
- Memory-aware caching of glyphs, covers and metadata.
- Reduced unnecessary microSD operations.
- Offline reading and local reading statistics.
- Device-specific display and performance optimizations.

Reliability, reading comfort and battery life take priority over feature count.

## Connected by BookOrbit

BookOrbit is the central service in the OrbitInk ecosystem.

| Capability | Intended scope |
| --- | --- |
| Reading progress | Bidirectional synchronization and conflict handling |
| Reading statistics | Session uploads, goals and streaks |
| Remote library | Browse and download EPUBs, authors, series, collections and SmartScopes |
| Home dashboard | Customizable pages, widgets and layouts |
| Web configuration | Dashboard configuration and preview |
| Offline mode | Downloaded books, cached data and deferred synchronization |

Connected features use BookOrbit's KOReader-compatible API and require a compatible server and credentials. Standalone reading remains a fundamental requirement.

The personal ecosystem also includes KOReader-compatible reading devices and BookOrbit for iOS, currently used for audiobook listening. Native audiobook playback on the Metalio is a future research area, subject to hardware and API validation. No separate text-to-speech server is required.

## Visual identity

OrbitInk takes its visual cues from ink, paper and editorial typography. Its interface is intended to be calm, readable, monochrome-first and adapted to each display.

| Color | Hex | Purpose |
| --- | --- | --- |
| Ink Black | `#202020` | Primary text and symbols |
| Paper White | `#F3F2ED` | Brand background |
| Graphite | `#626262` | Secondary information |
| Silver | `#CCCCCC` | Dividers and subtle boundaries |

The open book and orbital path represent reading and continuity. The visual system favors clarity, efficient E-Ink rendering and minimal visual noise. Actual display tones depend on the device's rendering capabilities.

## Development priorities

| Priority | Focus |
| --- | --- |
| P0 | Stability and data integrity |
| P0 | Accurate BookOrbit synchronization and statistics |
| P0 | Preservation of EEGO A4 performance |
| P1 | Common architecture and Metalio adaptation |
| P1 | Interface refinement and power efficiency |
| P1 | Independent build, update and recovery workflows |
| P2 | Device-specific enhancements |
| P2 | Native audiobook playback research |

## Roadmap

- [ ] Establish the firmware foundation and verify existing capabilities.
- [ ] Apply OrbitInk branding across the firmware and web interface.
- [ ] Consolidate the codebase around the two hardware targets.
- [ ] Establish independent compilation, testing and update workflows.
- [ ] Adapt the interface to the Metalio display and controls.
- [ ] Complete physical validation, performance and power measurements.
- [ ] Document installation and recovery procedures.
- [ ] Prepare the first stable release.

## Development model

| Branch | Purpose |
| --- | --- |
| `main` | Stable, validated firmware |
| `beta` | Development and experimental integrations |

Development is driven by personal requirements rather than broad hardware coverage or public adoption. External improvements are evaluated selectively for relevance, security, performance and stability.

## Builds and releases

OrbitInk is currently in its initial development phase. No stable firmware release is announced at this stage.

Device-specific binaries, installation instructions, recovery procedures and update channels will be documented after verification. Do not install unvalidated builds or use unverified update feeds.

## Project heritage and credits

OrbitInk is the successor of CrossPoint BookOrbit and keeps its full Git history. It builds on the work of several open-source projects:

- [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader): original e-reader firmware and community.
- [CrossInk](https://github.com/uxjulia/CrossInk): downstream reader improvements and additional capabilities.
- [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit): BookOrbit integration and the immediate upstream baseline.
- [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk): device drivers, board profiles and UI toolkit (Git submodule).
- [BookOrbit](https://github.com/bookorbit/bookorbit): self-hosted library and reading synchronization server.

Upstream features and imported fixes remain credited to their respective authors in the Git history and the [changelog](CHANGELOG.md). OrbitInk is not an official distribution of any of these projects.

## Licensing

Applicable license texts, copyright notices and third-party attribution requirements must be retained alongside the corresponding source code. OrbitInk is an independently maintained personal project and is not affiliated with BookOrbit.

---

<div align="center">

**ORBITINK**

*Your reading. In sync.*

Maintained by **Springwip**

</div>
