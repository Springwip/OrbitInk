# OrbitInk — Product design

Status: product reference, 18 December 2026. The current delivery cycle is CrossPoint-aligned 2.1.0. See the [handbook](../engineering/README.md), [scope](../../SCOPE.md) and [release cycle](../cycle-de-developpement.md) for governance. Requirements below describe intended behaviour, not a claim that every feature is delivered.

## Product

OrbitInk is a portable reading-first firmware for two E-Ink readers, connected to a self-hosted BookOrbit library. Reading must remain immediate, comfortable and independent of network availability. The interface should feel like one finished product rather than a sequence of tools inherited from different projects.

The EEGO Reader A4 is the primary, physically available reference device (552 × 768, portrait). The Metalio E-Ink 4 Plus has a separate build and 684 × 1216 portrait reference. Each uses its own hardware capability profile; no simulated Metalio result counts as physical qualification. English and French are the interface languages; book metadata, fonts and dictionaries must keep their applicable character coverage.

Priorities, in the order established in the scope: stability, reliable and exact synchronization, accurate statistics, reading experience, performance, battery life, ergonomics/customization, device capabilities, maintainability. A prettier screen is not a reason to compromise data or stability.

## Functional contracts

| ID | Contract | Acceptance evidence |
| --- | --- | --- |
| P-01 | Read supported formats offline, retain the current position across exit, sleep and restart, and recover safely from interrupted operations. | Native regressions, offline simulator scenario, resume on each relevant device |
| P-02 | Synchronize progress, sessions, statistics and supported annotations through BookOrbit without duplicate accounting, lost writes, or invented positions; keep KOReader interoperability. | BookOrbit integration scenarios including retries, conflicts and offline recovery |
| P-03 | Display honest statistics, with an explicit period and source (device vs server) and consistent completion semantics. | Fixed data fixture, midnight/period-boundary cases, physical inspection |
| P-04 | Maintain a local, searchable library, existing sorting and status filters, list/grid modes, grouped series and volume order; preserve reading continuity. | Library scenarios (large collection, missing metadata/covers, no results, series and back navigation) |
| P-05 | Provide reading tools, configurable typography, dictionary, bookmarks/annotations and existing actions without hiding or deleting functionality. | Reading menu/action inventory, empty states and book-level setting persistence |
| P-06 | Expose operational settings, connectivity, updates, diagnostics and recovery with meaningful categories and target-specific availability. | Settings map, migration and update/rollback tests |
| P-07 | Make the UI legible and consistent at native resolution, with clear focus, selection, status and errors. Each action has an entry point and return path. | Screen/action/state matrix, simulator and physical usability review |
| P-08 | Constrain flash, memory, refresh, power and network activity. Improvements must be measured against a pinned baseline. | Resource and performance report under the [beta.5 protocol](../orbitink-next/beta5-plan.md) |
| P-09 | Keep device builds, UI controls and resources within their verified capability contracts; maintain EN/FR and international book metadata. | Build and target negative checks, localization tests and independent device qualification |

## Experience map

Four permanent destinations: **Home / Books / BookOrbit / Settings**. In French: Accueil / Livres / BookOrbit / Réglages. Reading and nested tools use the appropriate back and return behaviour; the series detail reached from the library retains the bottom navigation. Existing alternate routes, configurable Home pages and supported input are kept.

| Area | Primary route and purpose |
| --- | --- |
| Home | Resume the current book; reading figures link to statistics; other readings open the relevant book; pagination only for multiple custom pages; existing customization and sync remain reachable |
| Library | Books → All / Books / Series. In All, series may be grouped; Books lists individual volumes; Series groups indexed series. Search stays accessible, status is separate from view, sorting is available where meaningful. Opening a series shows local volumes in order; Back restores view/selection/position |
| Book detail | Book → detail or existing book action → Read/Resume, relevant metadata and available series continuation; do not invent missing statistics or summary |
| BookOrbit | Connection/sync status, cached recent server additions not on the card, progress, synchronization history and catalog; Back from catalog returns to BookOrbit |
| Reader | Full-screen text and configurable reading information. Menu provides Contents, Text, Bookmark, Dictionary, Notes, Exit; complementary actions remain accessible |
| Statistics | Reachable from Home metrics and applicable settings; direct Week/Month/Year selection; lifetime totals explicitly local when based on local counters |
| Settings | Reading experience, connections, system; preserve all existing settings. Never move essential functions into an unexplained catch-all |
| Sleep, startup, recovery | Preserve existing settings, cover/wallpaper/brand options and safe recovery. No decorative clock frozen at the last refresh unless it is clearly a timestamp |

Detailed beta.4 behaviours and changes from R3: [RFC-0001](../rfc/0001-beta4-interface.md). The existing [R3 design system and screen contracts](../interface-concept/README.md) are retained as evidence and reference until the corresponding revised specifications are qualified. Apply approved changes through the RFC rather than treating old mockups as overriding the product contract.

## Interface rules

- Editorial, quiet, book-first. Strong title hierarchy, useful cover art, predictable typography and restrained separators; no filler labels.
- Reserve usable content bounds before allocating the navigation and status bands. Adapt to each panel and its safe areas, not simply to proportional screen scaling. Keep text and progress clear of the bar and rounded corners.
- Layouts adapt to content and available data. Empty, missing, stale and offline data have distinct, truthful states. Never reserve a large blank area for a section that is absent; never fabricate data to fill it.
- Keep primary actions visible. Secondary actions may be grouped by purpose, but every action must remain discoverable and reachable.
- Native typography and icon assets, consistent weights, inversion, baselines, spacing and focus states. Evaluate the approved 1-bit rendering trial on-device before making it permanent; 2-bit UI remains research.
- Touch and hardware buttons must respect each actual board's capabilities. A simulator keyboard shortcut is not proof of a physical control. Selection, focus, disabled and active destination are different states.
- Screen acceptance requires EN/FR, long/short titles, accented and non-Latin metadata where supported, no coverage regression, missing cover, no account, stale cache, unavailable network, full/empty lists, inverse text and real-device legibility.
- No full-screen re-render or network request merely for a decorative effect. Preserve power and refresh behaviour.

## Boundaries

OrbitInk is not a general-purpose OS. No translation, manga-specific or unrelated app expansion. Do not make an external TTS service a requirement. Audio on Metalio is research only and is excluded from A4 builds. Preserve existing functional contracts and license/attribution obligations when considering upstream contributions.

Full-text search inside a book and grayscale UI rendering are deferred pending a separate RFC and feasibility evidence; do not introduce them in beta.5. Local library search is an existing feature, not a new proposal.

## Design change and acceptance

A new screen, change to an interaction contract, significant new dependency, persistent-format change or device capability requires a scoped RFC and, where architectural, an ADR. A correction within an accepted contract can proceed directly with a tracked finding and a test. No redefinition of the project merely to fit a generated mockup.

A design specification must identify native dimensions, safe areas, all visible/actionable controls, available states, destinations, back behaviour and data sources. An implementation must show the corresponding captures and tests, including the physical checks the simulator cannot establish. Approval of a visual direction is not approval of hardware behaviour.
