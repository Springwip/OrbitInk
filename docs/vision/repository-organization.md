# Repository organization

> [!NOTE]
> Proposal of 11 December 2026, written on the former `docs/orbitink-vision-roadmap` branch
> (last commit efdf9de) and moved here on 13 December 2026. It is a planning reference, not a record of
> delivered work. Branch rules follow [development cycle](../cycle-de-developpement.md).

Status: target organization proposal; not a firmware refactor. This document defines the intended responsibilities, ownership and migration procedure. The actual source remains on the firmware branches.

## Repository and branch model

One repository, one shared application foundation, two device-specific build products. No separate repositories or permanent branches for Core, Reader, Sync, Audio or Interface. Two permanent branches, `develop` and `main` ([development cycle](../cycle-de-developpement.md)). The interface reference lives in `docs/interface-concept/` and the Metalio probe in `tools/metalio-probe/`.

This document and the other planning references came from the former `docs/orbitink-vision-roadmap` branch, a documentation-only tree. Only its Markdown was moved; its tree cleanup was never merged into the firmware.

## Target logical tree

The following paths are a direction, not an instruction to rename everything. Existing PlatformIO library boundaries and generated-file tooling may be preserved where appropriate. Existing names are shown in the mapping below.

```text
OrbitInk/
├── README.md                  # Product, targets and actual release status
├── SCOPE.md                   # Binding product boundaries
├── ARCHITECTURE.md            # Domains, contracts and dependency direction
├── ROADMAP.md                 # Ordered work and acceptance gates
├── CHANGELOG.md               # Actual delivered changes
├── LICENSE / NOTICE.md        # Attribution and distribution obligations
├── platformio.ini             # Explicit, separate build environments
├── .github/workflows/         # Per-target builds, tests, releases
├── src/
│   ├── main.cpp               # Composition root / runtime entry point
│   ├── core/                 # State, lifecycle, power, storage, diagnostics
│   ├── reader/               # Text reading, library, dictionaries, navigation
│   ├── sync/                 # BookOrbit services and offline coordination
│   ├── audio/                # Metalio-only implementation and controls contract
│   ├── ui/                   # Activities, screens, components, navigation
│   ├── hardware/
│   │   ├── common/           # Hardware contracts and capability declaration
│   │   ├── eego-a4/          # A4-specific adapters and policies
│   │   └── metalio-4plus/    # Metalio-specific adapters and policies
│   └── simulator/            # Existing host adapters and target profiles
├── include/                  # Shared public headers / build contracts as needed
├── lib/                      # Independently built reusable libraries and vendor code
│   ├── hal/                  # SDK abstraction
│   ├── Epub/                 # Shared text engine (preserve library boundary)
│   ├── BookOrbitSync/        # Existing service library
│   ├── GfxRenderer/          # Shared E-Ink renderer
│   └── ...                   # Existing audited libraries; audio deps Metalio only
├── freeink-sdk/               # Pinned SDK submodule
├── assets/
│   ├── branding/
│   ├── icons/                # Canonical individual SVGs / target asset manifests
│   ├── fonts/                # Approved source assets and licensing
│   └── ...                   # Existing language/hyphenation resources
├── web/                      # Portal source, templates and capability-aware UI
├── test/                     # Existing test harness; unit, integration, device tests
├── scripts/                  # Build generators, checks, maintenance, packaging
└── docs/
    ├── index.md
    ├── development/           # Current technical and engineering documentation
    ├── architecture/         # Optional detailed contracts where useful
    ├── design-system/        # Approved screens, dimensions, tokens and asset specs
    ├── hardware/             # Target-specific specs and validation/recovery
    ├── upstream/             # Source candidate register and provenance
    ├── validation/           # Baselines, automated/simulator/physical evidence
    ├── images/               # Authentic screenshots, labeled by target
    └── history/              # Historical material, not active requirements
```

Existing test/ and src/simulator/ should be retained rather than creating redundant tests/ or simulator/ directories at the root. SDK source stays a pinned dependency, not duplicated into the application. Do not move files merely to match a diagram.

## Current-to-target mapping

Observed in the pinned main tree (commit 28defb8f8e6dc8c9efcc177306eae5bc03dddcd2). Re-audit on beta and develop/orbitink-next before implementation; the table is indicative, not a complete file inventory.

| Current area | Logical owner / target | Rule |
| --- | --- | --- |
| src/main.cpp, CrossPointSettings.*, CrossPointState.*, src/util/ | Core | Preserve boot, sleep, persistence and settings compatibility |
| src/activities/reader/, lib/Epub/, lib/EpubPosition/, lib/Txt/, lib/Xtc/ | Reader + UI boundary | Keep reusable engines in lib; UI calls services, not vice versa |
| BookFontSystem.*, SdCardFontSystem.*, TtfRenderProfileStore.*, lib/ScalableFont/ | Reader | Maintain font/render caches and generated resources |
| BookmarkStore.*, ClippingStore.*, RecentBooksStore.*, lib/LibraryIndex/, lib/DictHtmlRenderer/ | Reader | Stable book IDs, indexes and annotation formats |
| src/sync/, lib/BookOrbitSync/, lib/KOReaderSync/, BookOrbit*Store.*, BookOrbitDownloadIndex.* | Sync (with UI presentation separate) | Existing APIs, queues and identities remain authoritative |
| src/activities/, src/components/, src/images/, lib/GfxRenderer/, lib/I18n/ | Interface / rendering services | Use the approved design; preserve generator contracts |
| src/network/, web/ | Core networking + Sync adapters + Interface portal | Keep service endpoints and generated web headers consistent |
| src/platform/, lib/hal/, freeink-sdk/, lib/ScreenCalibration/ | Hardware and Core | Separate board-specific behavior; preserve pinned SDK |
| src/simulator/, test/ | Simulation and verification | Existing native harness plus target-specific capability assertions |
| New audio services, optional dependencies and output adapters | Audio / Metalio hardware | No A4 source selection, linkage, generated UI or runtime task |

## Ownership and dependencies

- Core provides stable services; no dependency on screens or audio implementation.
- Reader owns text layout and reading positions. Sync consumes explicit data contracts; no duplicate book state or statistics store.
- Interface owns screen layout, focus/navigation, design resources and translations, not storage/network implementation.
- Audio owns decoding, transport and timeline, available only on supported Metalio builds. Metalio-only UI and generated resources must be filtered for A4.
- Hardware capability contract is the single authority for target availability. Unknown capabilities default to disabled. Optional features (for example frontlight) also require runtime hardware presence checks.
- Keep external code and its notices identifiable. No copied SDK or indiscriminate upstream merges.

## Build and resource organization

Maintain explicit PlatformIO environments for A4 release/debug/simulator and Metalio firmware/simulator where applicable. Keep existing target IDs and release naming unless a tested migration requires change. Target-specific source filters, library dependencies, asset manifests and linker-map checks enforce the [hardware capability contract](../development/hardware-capabilities.md). One source tree does not mean one binary. Do not use runtime feature hiding as a substitute for A4 audio exclusion.

Canonical SVGs and source fonts stay separate from generated bitmap/font tables. Generated assets are rebuilt from approved inputs using existing scripts; document reproducible generation and licensing. Preserve existing web source and generated headers policy. Do not add binaries or build caches to source control; preserve intentional test fixtures and required resources.

## Migration protocol

1. Inventory actual directories, source include graph, PlatformIO LDF/source filters, SDK and vendor dependencies, generated assets, data formats, test paths and CI. Record a pinned baseline per target.
2. Map current modules to owners and identify only boundary violations or duplication worth correcting. Existing sound library boundaries are valid; do not mandate a wholesale move.
3. Define capability contract and negative A4 checks before adding Metalio-only features. Agree target-specific data, UI and recovery contracts.
4. Implement one small move or boundary change per reviewable commit; update includes, build paths, generator paths, tests and documentation together. Preserve identifiers and on-card paths unless a tested reversible migration exists.
5. Run existing unit/integration/simulator checks and both applicable firmware builds. Compare symbols, dependency graphs, flash, RAM/PSRAM and performance against baseline. Record physical validation separately; reject unexplained regressions.
6. Validate design screenshots, BookOrbit continuity, sleep and upgrade/rollback. Update README, changelog, notices and architecture. Promote only validated changes through existing branch model.

Do not restructure main merely for appearance; integrate on the appropriate development line and keep A4 release stabilization independent. Do not introduce new permanent branches or replace the approved design.
