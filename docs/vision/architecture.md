# OrbitInk target architecture

> [!NOTE]
> Proposal of 11 December 2026, written on the former `docs/orbitink-vision-roadmap` branch
> (last commit efdf9de) and moved here on 13 December 2026. It is a planning reference, not a record of
> delivered work. Branch rules follow [development cycle](../cycle-de-developpement.md).

Status: proposed engineering direction, not an implemented refactor. See the [existing implementation](https://github.com/Springwip/OrbitInk/blob/28defb8f8e6dc8c9efcc177306eae5bc03dddcd2/docs/development/architecture.md) for current paths.

## One source tree, separate firmware builds

```mermaid
flowchart TD
  UI[Interface] --> R[Reader]
  UI --> S[Sync]
  UI --> A[Audio - Metalio only]
  R --> C[Core services]
  S --> C
  A --> C
  A -. validated progress contract .-> S
  A -. media overlay timing .-> R
  C --> H[Hardware abstraction and capability contracts]
  H --> E[EEGO A4]
  H --> M[Metalio E-Ink 4 Plus]
```

Domains are logical boundaries, not new repositories, permanent branches, or a mandatory filesystem rewrite. See [repository organization](repository-organization.md) for the target tree, current-to-target mapping and migration protocol.

| Domain | Responsibilities | Existing implementation / direction |
| --- | --- | --- |
| Core | Lifecycle, settings, storage, scheduling, memory, networking, display policies, energy, diagnostics, updates | src/main.cpp, lib/hal, freeink-sdk, state and existing service code |
| Reader | EPUB parsing, layout, typography, dictionaries, bookmarks, highlights, navigation, library metadata and series | lib/Epub, src/activities/reader, existing library and dictionary modules |
| Sync | BookOrbit API adapter, identities, offline queue, progress, statistics, annotations, catalog and conflict resolution | Preserve existing BookOrbit integration and persistence; expose explicit service contracts |
| Audio | Media decoding, output, audiobook position, narration timing and optional local TTS | New Metalio-only isolated services; never linked into A4 |
| Interface | Activities, navigation, theme, SVG asset source, generated E-Ink resources, design tokens, localization, dashboard, portal | src/activities, src/components, assets, web; approved design specifications are authoritative |

## Dependency and capability rules

- Core and Reader cannot depend on audio implementations. Sync defines data contracts without pulling in decoders or audio-specific transports. Audio may consume shared Reader timing and Sync interfaces on Metalio.
- Feature availability is determined by the build target and verified hardware capabilities, not just runtime UI flags. Unsupported/unknown capabilities default to disabled.
- Use target-specific source filters, library selection, build flags and asset/string generation as appropriate to the actual PlatformIO/SDK architecture. Capability names and directory changes require audit; do not introduce speculative paths or flags as if implemented.
- A4 must not compile/link audio decoders, TTS, SMIL playback, audio drivers, audio Bluetooth profiles, USB DAC host support, audio-specific resources or audio tasks. Do not add dormant services or stubs that allocate resources. Preserve unrelated Bluetooth functionality if supported.
- Metalio display, touch, battery, RTC, frontlight, storage, USB, sleep and audio output stay behind target adapters. Never reuse calibration, waveforms, pins or power assumptions across boards without verification.
- Each simulator mirrors its target's capabilities and menu availability; simulations are not proof of hardware behavior.
- Shared EPUB text rendering must gracefully ignore unsupported media assets; do not duplicate the text engine.

## Persistence and BookOrbit

Preserve existing identifiers, SD paths, schemas, cached data, pending queues and migration compatibility. Keep audiobook time, EPUB text location and narration timeline as distinct typed positions. Do not convert elapsed audio time to EPUB percentage by guesswork. Verify actual BookOrbit APIs, edition identity and synchronization semantics before claiming read/listen continuity. Do not create a parallel statistics authority or double-count concurrent narration and reading. Audio-specific sync data may be modeled in shared contracts only when needed for interoperability without implementing audio in A4.

## UI and resources

Implement the approved interface from [docs/interface-concept](../interface-concept/README.md) without replacing it with upstream themes. Preserve design tokens, individual SVGs and battery-state assets, target dimensions, focus/input behavior and FR/EN localization. Unsupported screens and controls must be absent from target navigation, settings, dashboard and portal. Audio screens require a Metalio-specific design extension before implementation. No translation or manga features. Maintain screenshot provenance and regenerate actual simulator screenshots after implementation.

## Validation and integration

Use existing build/test workflows, separate targets and capability negative tests; compare binary/map and dependency graphs, RAM/PSRAM, flash, task counts, page-turn latency and power against a pinned baseline. See [capability matrix](../development/hardware-capabilities.md) for gates. Preserve existing layout until evidence supports a small refactor; no cosmetic mass moves. Every upstream change records commit, license, tests and device applicability.
