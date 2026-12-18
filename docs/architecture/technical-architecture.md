# OrbitInk — Technical architecture dossier

Reference date: 18 December 2026. Code baseline: [fa719ec8a132](https://github.com/Springwip/OrbitInk/tree/fa719ec8a132184548f5fadd819b06b560422607). This is a consolidated architectural map, not a refactor proposal or a claim that unpublished work is implemented. Detailed implementation remains in the [architecture overview](../development/architecture.md) and [engineering guide](../development/engineering-guide.md). The [target architecture](../vision/architecture.md) describes intended evolution.

## Context and deployment

OrbitInk runs on each reader as an embedded firmware built with PlatformIO. A single source tree produces target-specific binaries. The SD card carries books, local state and caches; BookOrbit runs on the owner's server. Network availability must not be a prerequisite for local reading.

```mermaid
flowchart LR
  U[Reader user] --> UI[Device activities and UI]
  UI --> APP[Runtime and reader services]
  APP --> STORAGE[SD card: books, state, caches]
  APP --> HAL[HAL and target SDK]
  HAL --> PANEL[E-Ink panel, input, power]
  APP --> SYNC[BookOrbit adapter and durable queues]
  SYNC <-->|Network and validated API| BO[Self-hosted BookOrbit]
  KO[KOReader on another reader] <-->|Compatible API| BO
  B[Local browser] <-->|Device web portal| APP
```

The local browser portal is a separate interaction surface from the normal reading experience. Preserve its access and data boundaries; do not add persistent network activity merely for UI convenience.

| Target | Build / simulator | Boundary |
| --- | --- | --- |
| EEGO Reader A4, ESP32-S3 | `eego_a4`, `eego_a4-debug`, `eego-a4-simulator` | 552 × 768 portrait. A4 display path and calibration; existing input, power and lighting capabilities preserved |
| Metalio E-Ink 4 Plus, ESP32-S31 | `metalio_eink4plus`, `metalio-4plus-simulator` | 684 × 1216 portrait. Board-specific EPDiy path; physical validation pending |

Verified capability details and conditional hardware are in the [hardware contract](../development/hardware-capabilities.md). A4 audio and Metalio-only display components must not be linked into the A4 binary. No cross-flashing.

## Logical boundaries and existing entry points

| Domain | Responsibility | Inspect first |
| --- | --- | --- |
| Runtime | Startup, state, lifecycle, sleep and input arbitration | [main.cpp](../../src/main.cpp), [settings](../../src/CrossPointSettings.h), [state](../../src/CrossPointState.h) |
| Activity layer | Screen transitions, dialog results, focus/input | [ActivityManager](../../src/activities/ActivityManager.h), [Activity](../../src/activities/Activity.h), [activity lifecycle](../activity-manager.md) |
| Reading | EPUB/text parsing, layout, page cache, positions and typography | [reader](../../src/activities/reader/ReaderActivity.h), [EPUB](../../lib/Epub/), [reader features](../reader-features.md) |
| Library | Local index, metadata, series, search, filtering | [LibraryActivity](../../src/activities/library/LibraryActivity.h), [LibraryIndex](../../lib/LibraryIndex/) |
| Data | Local durable settings, reading stats, sessions, book state, annotation stores | [GlobalReadingStats](../../src/activities/reader/GlobalReadingStats.h), [ReadingSessionJournal](../../src/activities/reader/ReadingSessionJournal.h), [data inventory](../data-cache.md) |
| Synchronization | Server adapter, identities, pending stats and annotations, progress, catalog | [BookOrbitSync](../../lib/BookOrbitSync/), [BookOrbit integration](../bookorbit-integration.md), [stats sync](../reading-stats-sync.md) |
| UI and display | Common screen primitives, nav, fonts, glyph and image rendering | [OrbitInkUi](../../src/components/OrbitInkUi.cpp), [OrbitNavBar](../../src/components/OrbitNavBar.cpp), [GfxRenderer](../../lib/GfxRenderer/), [font generation](../development/font-development.md) |
| Platform / HAL | Hardware access, storage, display, power, clock, input, frontlight | [HAL](../../lib/hal/), [platform](../../src/platform/), SDK pinned by the build |
| Network / update / portal | Wi-Fi and transfers, local web endpoints, OTA and rollback | [network](../../src/network/), [web source](../../web/), [web endpoints](../webserver-endpoints.md), [development cycle](../cycle-de-developpement.md) |

These are architectural domains, not proposed new repositories or mandatory directory moves. Inspect actual callers before relocating any part of the application. Preserve reusable SDK/application policy boundaries and avoid duplicating the reading engine across devices.

## Lifecycle and navigation

Boot mounts storage, loads persistent preferences and state, initialises hardware and renders Home or resumes the reader. The application loop polls inputs, runs the current activity and applies power/auto-sleep rules. Activities own their entry/exit resources and return results through the manager. Long-running work must cooperate with input, sleep, cancellation and watchdog policies.

The UI obtains data from existing state/services; paint is not a network transaction. A screen transition restores the correct activity, selection and scroll position. Nested screens have explicit return paths. The accepted [product design](../design/design-document.md) specifies destinations; [RFC-0001](../rfc/0001-beta4-interface.md) specifies the beta.4 delta. Avoid a second independent navigation or statistics state.

## Rendering and generated assets

EPUB input is parsed into metadata, CSS/layout and page models; compatible cached layout is reused from SD. The renderer draws in target coordinates and submits to the HAL, which owns the panel and refresh rules. Changes to layout inputs must invalidate only affected derived data; never discard reading position to regenerate a cache.

The UI uses generated font/icon bitmaps and shared UI components. The reading engine already has grayscale rendering paths; they are not automatically safe for arbitrary interface activity redraws or partial refreshes. The 1-bit typography trial is a bounded generator/asset change, not a new reader render pipeline. See [ADR-0005](../adr/0005-interface-rendering.md). Any future grayscale UI proposal must demonstrate correct replay, inverse text, overlays, partial refresh, memory and power on each target.

Edit source fonts, icons, translations and web assets, not just their generated outputs. Record generation inputs, tool settings and reproducibility; use existing build steps. Do not reduce character coverage silently.

## Data and synchronization contracts

Distinguish the following rather than combining them into a single writable cache:

| Data class | Rule |
| --- | --- |
| Books and bibliographic metadata | Treat the book file as user content. Index and covers are derived. Missing metadata/covers must have a fallback. Respect identity and edition continuity |
| Preferences and device state | Persist via existing settings/state ownership; distinguish global and per-book settings |
| Progress, completed status, annotations, sessions and statistics | Durable user data. Maintain existing identifiers, schemas and backup/restore. A percentage and a completed flag are not automatically interchangeable |
| Queues, acknowledgements and credentials | Preserve pending work and idempotency through restart/retry. Never log secrets or discard unsent work on transient failure |
| Layout/index/covers/catalog cache | Regenerable where specified; clearly label cached/stale remote data; no network dependence for local reading |

The current SD path is `/.orbitink/` as documented in the [data inventory](../data-cache.md). Do not invent a new path, schema or migration without inspecting real storage code and prior versions. For durable data changes show old → new compatibility, interruption behaviour, backup and restore/rollback; use [safe writes](../development/safe-writes.md). A cache-clear action must not erase durable reading data.

BookOrbit is the connected ecosystem, and KOReader-compatible interoperability remains required. Use verified APIs, stable book identity and existing progress/annotation/statistics contracts. A successful upload must be distinguished from a queued item or stale cached value. Local figures must be identified as such; remote figures must not be presented as local. Verify conflict and retry handling with deterministic fixtures, including duplicate requests and interrupted sessions.

## Security, reliability and resource requirements

- Preserve existing TLS verification and credential storage behaviour. Changes to networking, certificate handling, local access, updates or storage require a focused security review; never relax validation simply to pass a test.
- OTA and SD updates must remain target-specific; follow the release metadata, integrity, two-slot and rollback procedures in the [release cycle](../cycle-de-developpement.md).
- RAM, PSRAM, stack, flash/OTA and SD use are finite. Preserve the current minimum OTA reserve (300,000 bytes in the beta.5 plan); measure actual release and debug builds separately. No speculative memory budget or new task without measurement.
- Keep power/refresh responsibilities in the platform layer. Do not equate desktop rendering time or simulated refresh with hardware latency or battery consumption.
- Report failed operations with actionable recovery. Handle unavailable network/SD, corrupt data, low memory and interrupted updates without losing user state. See [testing/debugging](../development/testing-debugging.md).

## Target evolution and open items

The target architecture keeps Core, Reader, Sync and Interface boundaries, with any eventual Metalio audio isolated behind capability and typed position contracts. This is an intended direction, not evidence of delivered audio. Refactors must be small, reversible and justified by an audit finding. No speculative moves in beta.4 or mass directory rewrite in beta.5.

Before beta.5 establishes a baseline, reconcile local beta.4 patches with the committed activities, record the qualified visual specification and identify the exact revision of the generated font/icon assets. Confirm actual build outputs, runtime allocations, current persistent-format versions and SDK pin when taking measurements. Metalio panel behaviour, recovery and other device-specific claims remain pending physical qualification.

## Verification and traceability

Every change records its affected product requirements, applicable decisions, target(s), failure modes, verification and rollback path. For high-risk changes, make native failure tests and BookOrbit integration scenarios part of the change. Follow the [implementation plan](../engineering/implementation-plan.md) and [beta.5 measurement protocol](../orbitink-next/beta5-plan.md). A green simulator checks logic and marks screen geometry; it cannot prove panel contrast, touch responsiveness, recovery or autonomy.
