# OrbitInk

**Your reading. In sync.**

A personal E-Ink firmware focused on reading performance, simplicity and seamless integration with BookOrbit.

OrbitInk is the successor to [CrossPoint BookOrbit](https://github.com/Springwip/crosspoint-bookorbit). It builds on the CrossPoint Reader family while pursuing an independent identity, a deliberately narrow hardware scope and device-specific optimizations.

## Project status

OrbitInk is being established as a separate development repository. The migration of the existing firmware, the new visual identity and the Metalio port are planned or in development; no OrbitInk firmware release is announced at this stage.

## Philosophy

- **Read.** Put the reading experience first.
- **Sync.** Keep reading progress and statistics consistent across devices.
- **Optimize.** Make effective use of the capabilities of each supported reader.
- **Simplify.** Keep the codebase, interface and maintenance scope focused.
- **Own.** Preserve offline reading and control over the reading ecosystem.

OrbitInk is a personal project, not a general-purpose firmware distribution. Broad hardware compatibility and community support are not project goals.

## Hardware scope

| Device | Role | Status |
| --- | --- | --- |
| EEGO Reader A4 | Primary reading and optimization target | Existing firmware base; migration and regression testing pending |
| Metalio E-Ink 4 Plus | Second target, with device-specific interface and hardware features | Planned port; physical validation pending |

These are the only intended hardware targets. Xteink and other legacy device targets are outside the future maintenance scope.

Both readers will share a common software foundation, with separate hardware adaptations and firmware builds. Shared components will be retained wherever necessary.

## Reading experience

The existing CrossPoint BookOrbit codebase provides the foundation for OrbitInk:

- EPUB reading with configurable typography and layouts.
- Page lookahead, cached page tables and reduced storage access.
- PSRAM-backed glyph and cover caches with low-memory fallbacks.
- Responsive library navigation and cached metadata.
- Offline reading and local reading statistics.
- EEGO A4-specific display and application-layer optimizations.

Preserving these capabilities and verifying them after migration take precedence over adding new features.

## BookOrbit integration

[BookOrbit](https://github.com/bookorbit/bookorbit) is the central service for the connected reading experience. The existing firmware integration is intended to carry forward into OrbitInk:

- Two-way reading-position, highlight and bookmark synchronization.
- Reading-session uploads for statistics, streaks and goals.
- Direct EPUB browsing and downloading from a self-hosted library.
- Access to authors, series, collections and SmartScopes.
- Customizable Home dashboard with up to five pages and twenty widgets.
- Web-based dashboard configuration.
- Offline access to downloaded books and cached reading data.

Connected functionality uses BookOrbit's KOReader-compatible API and requires a compatible server and credentials. Interoperability with KOReader is a priority; this does not imply a separate standalone KOReader synchronization provider.

BookOrbit is the only planned server dependency for connected features. No external text-to-speech service is required.

## Development priorities

| Area | Direction |
| --- | --- |
| Reliability | Preserve reading data, prevent regressions and handle network interruptions |
| Synchronization | Accurate progress, statistics and conflict handling |
| Performance | Optimize rendering, memory allocation and storage access |
| Power efficiency | Minimize unnecessary display refreshes, network activity and storage operations |
| Interface | A coherent monochrome identity adapted to each display |
| Metalio | Selectively integrate upstream hardware support and adapt the BookOrbit interface |
| Audio | Explore native audiobook playback and BookOrbit audio-progress interoperability later, subject to hardware and API validation |

## Roadmap

- [ ] Migrate the existing firmware and preserve relevant Git history and license notices.
- [ ] Establish the OrbitInk visual identity across the firmware and web portal.
- [ ] Reduce the hardware maintenance scope to EEGO A4 and Metalio E-Ink 4 Plus.
- [ ] Establish independent build, release and update workflows.
- [ ] Adapt the interface to the Metalio display and controls.
- [ ] Validate both build targets and test rendering and synchronization.
- [ ] Complete physical device testing, including recovery and power measurements.
- [ ] Prepare the first stable OrbitInk version.

Audio features are exploratory and are not a prerequisite for the initial stable release.

## Development model

The intended branch structure is:

| Branch | Purpose |
| --- | --- |
| `main` | Stable, validated firmware |
| `beta` | Active development and experimental changes |

Upstream changes will be reviewed and integrated selectively according to their relevance, stability, security and compatibility with the two target devices. Keeping pace with upstream commit counts is not a goal.

## Builds and updates

No installation instructions or downloadable OrbitInk builds are provided until the migration and build configuration are verified.

Device-specific binaries, recovery procedures and independent update channels will be documented before release. Existing upstream OTA feeds must not be used to update OrbitInk builds unless explicitly verified as compatible.

## Heritage and credits

OrbitInk is independently maintained by Springwip and builds on the work of:

- [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) — original firmware and reading engine.
- [CrossInk](https://github.com/uxjulia/CrossInk) — downstream reader improvements.
- [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit) — BookOrbit integration and inherited firmware baseline.
- [CrossPoint BookOrbit](https://github.com/Springwip/crosspoint-bookorbit) — predecessor project and EEGO A4-specific optimizations.
- [BookOrbit](https://github.com/bookorbit/bookorbit) — self-hosted reading ecosystem.

OrbitInk is not an official distribution of these projects. Original contributions and imported code remain credited to their respective authors.

## Licensing

The predecessor firmware is distributed under the MIT license, with applicable third-party licenses. The migration will preserve the original license texts, copyright notices and attribution requirements. The definitive license files will accompany the migrated source code.

---

**Two readers. One library. One continuous reading experience.**
