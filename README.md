<div align="center">

<img src="assets/branding/orbitink-banner.svg" alt="OrbitInk — Your reading. In sync." width="100%">

# OrbitInk

**Two readers. One library. One continuous reading experience.**

Personal E-Ink firmware · EEGO Reader A4 · Metalio E-Ink 4 Plus

</div>

---

## A personal project, shared as-is

> [!IMPORTANT]
> **OrbitInk is a strictly personal project, built and maintained for my own reading needs. It is not intended to be a community firmware, a supported product or a project developed for other users.**

I make the source code and any published firmware releases available for anyone who finds them useful. You are welcome to explore, use, modify or fork the code under the applicable licenses. This is an invitation to build on what is available, not an offer of ongoing support.

- **No user support:** I do not provide installation assistance, troubleshooting or individual technical support.
- **No requests:** I do not accept feature requests, support requests or requests to add devices.
- **No issue follow-up:** I do not monitor or commit to responding to external bug reports, issues or pull requests.
- **No maintenance commitment:** There is no promised release schedule, compatibility guarantee or obligation to fix bugs or continue development.

Development priorities, updates and hardware choices are determined solely by my personal needs. Anyone using the firmware does so at their own risk and is responsible for their own installation, backups and recovery.

**Publicly available does not mean publicly maintained.**

## Designed around reading

OrbitInk is a personal E-Ink firmware centered on reading comfort, responsiveness, offline access and seamless synchronization with [BookOrbit](https://github.com/bookorbit/bookorbit).

Its purpose is deliberately narrow: create a coherent reading experience across two carefully selected devices, without the maintenance burden of supporting unrelated hardware.

> Read more. Wait less. Stay in sync.

## Acknowledgements — built on the work of others

OrbitInk would not exist without the incredible work of the developers, contributors and communities behind these open-source projects:

- [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) — the foundational e-reader firmware and reading experience.
- [CrossInk](https://github.com/uxjulia/CrossInk) — firmware enhancements, features and technical improvements.
- [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit) — the integration of BookOrbit into the e-reader experience.
- [BookOrbit](https://github.com/bookorbit/bookorbit) — the self-hosted reading ecosystem at the heart of my personal setup.

OrbitInk incorporates and adapts code, ideas, features and technical approaches from these projects. It is not a firmware written entirely from scratch, nor do I claim ownership of the original work of their contributors.

My goal is simply to bring these remarkable contributions together, adapt them to my own devices and refine the experience for my personal needs.

A sincere thank you to everyone who contributes their time, expertise and creativity to these projects, and who makes their work available to others.

OrbitInk is independently maintained and is not an official release of, endorsed by, or affiliated with these projects. Their teams are not responsible for providing support for OrbitInk. Original copyright notices and applicable license obligations are preserved in [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md).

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

Development is driven exclusively by my personal requirements. External improvements may be integrated at my discretion; the roadmap is not a commitment to external users.

## Builds and releases

Firmware binaries, when published, are made available on the [GitHub Releases page](https://github.com/Springwip/OrbitInk/releases) for anyone who wishes to use them.

Releases are shared as-is, without technical support, guarantees, a fixed publication schedule or a commitment to future updates. Development builds may be incomplete or experimental. Verify the hardware target and installation requirements, back up your data and have a recovery procedure before flashing.


## Licensing

OrbitInk is distributed under the MIT license in [LICENSE](LICENSE). Copyright notices and third-party attributions are listed in [NOTICE.md](NOTICE.md). OrbitInk is an independently maintained personal project and is not affiliated with BookOrbit.

---

<div align="center">

**ORBITINK**

*Your reading. In sync.*

Maintained by **Springwip**

</div>
