# OrbitInk — Product design

Status: product reference, 18 December 2026. The current delivery cycle is CrossPoint-aligned 2.1.0. See the [handbook](README.md), [scope](../../SCOPE.md) and [release cycle](../cycle-de-developpement.md) for governance. Requirements below describe intended behaviour, not a claim that every feature is delivered.

## Product

OrbitInk is a portable reading-first firmware for two E-Ink readers, connected to a self-hosted BookOrbit library. Reading must remain immediate, comfortable and independent of network availability. The interface should feel like one finished product rather than a sequence of tools inherited from different projects.

The primary user journeys are choose a book, consult its synopsis, start or resume it, switch between several current books, discover/download titles on BookOrbit and continue on another reader. The library and reading are the centre; technical settings support them.

The EEGO Reader A4 is the primary, physically available reference device (552 × 768, portrait). The Metalio E-Ink 4 Plus has a separate build and 684 × 1216 portrait reference. Each uses its own hardware capability profile; no simulated Metalio result counts as physical qualification. English and French are the interface languages; book metadata, fonts and dictionaries must keep their applicable character coverage.

Priorities, in the order established in the scope: stability, reliable and exact synchronization, accurate statistics, reading experience, performance, battery life, ergonomics/customization, device capabilities, maintainability. A prettier screen is not a reason to compromise data or stability.

## Functional contracts

| ID | Contract | Acceptance evidence |
| --- | --- | --- |
| P-01 | Read supported formats offline, retain the current position across exit, sleep and restart, and recover safely from interrupted operations. | Native regressions, offline simulator scenario, resume on each relevant device |
| P-02 | Synchronize progress, sessions, statistics and supported annotations through BookOrbit without duplicate accounting, lost writes, or invented positions; keep KOReader interoperability. | BookOrbit integration scenarios including retries, conflicts and offline recovery |
| P-03 | Display honest statistics, with an explicit period and source (device vs server) and consistent completion semantics. | Fixed data fixture, midnight/period-boundary cases, physical inspection |
| P-04 | Maintain a searchable local library, grouped series, shared book detail with synopsis, connected catalog/download actions and reliable multi-book reading continuity. | Library scenarios (large collection, missing metadata/covers, no results, series and back navigation) |
| P-05 | Provide reading tools, configurable typography, dictionary, bookmarks/annotations and existing actions without hiding or deleting functionality. | Reading menu/action inventory, empty states and book-level setting persistence |
| P-06 | Expose operational settings, connectivity, updates, diagnostics and recovery with meaningful categories and target-specific availability. | Settings map, migration and update/rollback tests |
| P-07 | Make the UI legible and consistent at native resolution, with clear focus, selection, status and errors. Each action has an entry point and return path. | Screen/action/state matrix, simulator and physical usability review |
| P-08 | Constrain flash, memory, refresh, power and network activity. Improvements must be measured against a pinned baseline. | Resource and performance report under the [beta.5 protocol](rfc/0002-beta5-quality.md#measurement-protocol) |
| P-09 | Keep device builds, UI controls and resources within their verified capability contracts; maintain EN/FR and international book metadata. | Build and target negative checks, localization tests and independent device qualification |

## Experience map

Four permanent destinations: **Home / Books / BookOrbit / Settings**. In French: Accueil / Livres / BookOrbit / Réglages. Reading and nested tools use the appropriate back and return behaviour; the series detail reached from the library retains the bottom navigation. Existing alternate routes, configurable Home pages and supported input are kept.

| Area | Primary route and purpose |
| --- | --- |
| Home | One-action resume of latest and other visible current books; separate details; View all opens combined In progress; reading statistics and customization retained |
| Library | Local All / Books / Series, search, status (To read / In progress / Finished / unknown), sort, grid/list; series stack and ordered volumes; preserve return state |
| In progress | Local and cached BookOrbit reading view, confirmed identity matching only, on-reader filter; direct local resume or remote download |
| Book detail | Shared local/remote contract: cover, synopsis, identity, availability, real progress/metadata, series, Read/Resume/Reread or Download and read / Download without opening |
| BookOrbit | Search and catalogue first, supported categories and recent additions; discrete truthful sync/cache state; history/configuration accessible secondarily |
| Reader | Full-screen reading; Contents, Text, Bookmarks, Annotations, Dictionary, Go to; Switch book, Exit and accessible grouped advanced actions |
| Statistics | Direct Week/Month/Year; local lifetime totals explicitly labelled, accurate source and period |
| Settings | Reading experience (4), Connections (4), System (6); all existing functions mapped, natural scroll, Files/Transfers remain discoverable |
| Sleep, startup, recovery | Preserve existing options and safe recovery; do not invent data or frozen clock |

Detailed beta.4 behaviours and changes from R3: [RFC-0001](rfc/0001-beta4-interface.md). The existing [R3 design system and screen contracts](../interface-concept/README.md) are retained as evidence and reference until the corresponding revised specifications are qualified. Apply approved changes through the RFC rather than treating old mockups as overriding the product contract. The [visual system and native layouts](../interface-concept/README.md) are normative for appearance: no autonomous redesign, font substitution, spacing variation or invented icon. Challenge technical functionality with evidence; resolve material visual feasibility conflicts before modifying the contract.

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
