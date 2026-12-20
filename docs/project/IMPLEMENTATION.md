# Engineering implementation plan — 2.1.0

Status: working reference, 18 December 2026. The [development cycle](../cycle-de-developpement.md) governs release authorisation. The [product design](DESIGN.md) defines requirements P-01…P-09; the [technical dossier](ARCHITECTURE.md) defines boundaries. This plan orders delivery without duplicating the detailed [beta.5 work plan and metrics](beta5-plan.md).

The branch reference when this plan was introduced is [fa719ec8a132](https://github.com/Springwip/OrbitInk/tree/fa719ec8a132184548f5fadd819b06b560422607). The first beta.4 test on the A4 has produced usability feedback. The local interface patches and font trial must be reconciled with the committed tree before claiming a complete implementation. The current release process uses `develop` and version tags under [ADR-0007](adr/0007-single-branch.md).

## Work packages and gates

| Package | Scope | Entry | Exit / evidence |
| --- | --- | --- | --- |
| B4-01: reconcile and freeze | Reconcile unpublished patches, current develop, A4 build and nine prior decisions; inventory routes, capabilities, settings keys, fonts, generated assets and buffers. Establish one visual contract and matched pre-change resource baseline | Accepted revised [RFC-0001](rfc/0001-beta4-interface.md) | Exact provenance, baseline measurements, full route/action/state map, no parallel implementations or undocumented work |
| B4-02: shared UI and navigation | Implement common chrome, typography, icons, rule widths, native layout system, Home, library, series, BookOrbit and 14 settings categories; validate affected and inherited screens, not isolated screenshots | B4-01; [native visual reference](../interface-concept/README.md) | Both native geometry and EN/FR state/focus checks, route/return coverage, no lost functionality or overlap; same font roles on every activity |
| B4-03: shared book detail | Extend metadata and bounded cache, one detail contract, local/remote synopsis, explicit read/download actions and series links; reuse current API/download services | B4-01/02 | EPUB and server fixtures, missing and offline summary, edition identity and interrupted download tests; measured resource cost |
| B4-04: reading continuity and reader tools | Merge confirmed current-reading identities in presentation, durable switch book, download without opening, correct origin after network; grouped reader menu, per-book settings and annotations | B4-03 | A→B→C→A with durable positions/session accounting, KOReader and offline scenarios, no regression or forced network, all inherited actions mapped |
| B4-05: font/icon qualification and integration | Reproduce 1-bit generation trial, actual fonts and native symbols, review all activities against visual tokens; remove dead UI paths only after proof of replacement, not by deleting features | B4-02/04; [ADR-0005](adr/0005-interface-rendering.md) | Same role on all screens, no faux bold/gray text, baseline vs new glyph and icon widths, generated asset/heap/flash measures, A4 legibility |
| B4-06: qualification and delivery | Run complete native, integration, simulator and build suites, matched performance/resource checks and end-to-end usability on actual A4; Metalio separate | B4-02…05 | No blocking findings, exact candidate and rollback, approved exceptions only, real A4 owner sign-off and Metalio status explicit; publication only with authorization |
| B5-01: baseline | Freeze feature scope, measure approved beta.4 and prepare audit instruments/corpus | B4-06 for the baseline; tooling preparation may occur earlier | Reproducible baseline commit/build/card/corpus/configuration, actual measured values and unavailable measurements recorded |
| B5-02: audit | Review all code, including inherited components; rank findings by risk, map to P-01…P-09 | B5-01 | Numbered finding register with evidence, impact and proposed fix/test; no cosmetic changes without findings |
| B5-03: hardening and optimisation | Reversible fixes in priority order: data integrity, stability, sync, stats, reading, responsiveness, battery, size, maintainability | B5-02 finding-driven | Before/after measures using the same protocol, regression/failure tests, no unexplained loss |
| B5-04: robustness and cleanup | Fault-injection campaign, dependency/SDK/build audit, repository/docs/assets hygiene | B5-03 | All blocking findings closed with evidence, nonblocking limitations accepted, CI and target reports complete |
| RC: independent qualification | Audit final candidate, fix defects only, rerun full tests and affected physical checks | Owner accepts beta phase for each applicable device | Independent review with evidence and disposition of findings, final owner validation |
| Stable | Release only the validated target(s), from `develop` on the accepted RC's code | RC accepted | Maintainer-approved release and exact artifact/source mapping |

Work packages are not new branches. Use the existing single-branch `develop` workflow ([ADR-0007](adr/0007-single-branch.md)). The owner retains final eligibility and release approvals; a test result alone cannot move a gate. Metalio qualification is independent and must be recorded as pending until hardware is available. Do not block a qualified A4 release solely because the other device is not qualified if experimental components are isolated and the release rules permit it.

## Scope control

Beta.4 is the last functional delivery before the frozen cycle. Finish the bounded reading-first additions accepted in RFC-0001; do not add full-text book search, grayscale UI, native audio, unrelated inherited features or a new architectural rewrite. Record ideas for the next cycle. Beta.5 has a feature freeze; an architectural improvement is allowed only when it addresses an evidenced finding within the existing product contract and has a reversible migration. RC is fixes only.

The [RFC register](rfc/index.md) provides a place for scope and contract proposals. The [ADR register](adr/index.md) holds durable decisions. If a change would contradict scope, remove functionality, alter stored data, change capability or consume meaningful resources, stop that change, record alternatives and request only the decision needed. Continue independent work rather than blocking the whole programme.

## Evidence for every work package

- Exact source revision and applicable target(s), requirement IDs, deviations and changed files.
- Acceptance tests with results, not only a list of tests planned. Include normal and error/offline states. Native, simulator, CI and physical evidence are separate.
- Before/after resource measurements when behaviour, runtime or assets change; verify release image, OTA margin, memory/PSRAM, stack and relevant latency.
- Known limitations, operational risk, rollback/restore procedure and next action. Never infer absent measurements.
- Reference documentation, localization and generated assets kept up to date.

No test is removed, disabled or weakened to pass. Review cohesion across all affected and inherited routes as a single system; removing lines of code is not a performance measurement. Measure actual release flash/OTA, heap/PSRAM, largest free block, render and navigation latency, SD/network access, refresh and power evidence on matching configurations. Investigate regressions rather than presenting fewer files or source lines as gains. Do not declare a work package complete on screenshots alone. No large refactor is justified solely by style or a hypothetical improvement. No screen is accepted solely because its screenshot resembles a mockup.

## Finding and acceptance register

Use one row per issue. Links can point to the relevant ticket, report, commit or capture; do not invent evidence.

| Field | Meaning |
| --- | --- |
| ID / package / requirement | Stable identifier and traceability |
| Observed state | Steps, target, exact build, expected vs actual, reproduction data |
| Risk | Blocking: data/security/stability, broken path, lost essential function; major: material usability or measurable degradation; minor: cosmetic/nonblocking |
| Owner and fix | Responsible role, bounded proposed fix, dependencies |
| Verification | Regression test, native screenshot, measurement, physical retest where applicable |
| State | Open, in progress, corrected, verified, accepted limitation, deferred |
| Disposition | Reason and approval for an accepted limitation or deferral |

The beta.4 RFC enumerates the initial device feedback and its acceptance. The beta.5 plan defines M1–M12, test corpus and measurement methodology. Keep the numerical baseline and results in their associated reports rather than duplicating changing figures here. Use the same conditions and fixed fixtures; power current is not measured if no meter is available. Report battery gauge and activity counters as their own evidence.

## Definition of done

A package is done only when its tests pass for the relevant builds, documented evidence establishes the acceptance criteria, the implementation preserves unrelated behaviour, and any exception is explicitly accounted for. The beta.4 owner test is not sign-off for beta.5 or RC; changes affecting tested behaviour require retesting. Publication of any release, including the stable, and new branches remain owner decisions.

## Reconcile earlier open work

At B4-01, review the [pinned former roadmap](https://github.com/Springwip/OrbitInk/blob/592c741a77fb8aa7218e678c5c8a9267b09cb8d7/docs/orbitink-next/feuille-de-route.md) and [R3 evidence and lot reports](https://github.com/Springwip/OrbitInk/tree/592c741a77fb8aa7218e678c5c8a9267b09cb8d7/docs/orbitink-next) against current code and tests. In particular account for TLS certificate/error handling and storage migration/rollback, series identity/order and next-book continuity, chrome calibration, queued touch during redraw, settings back-area tests, image grayscale and orphan-cache cleanup. Treat these as previously identified items, not assertions that they are still open or already fixed. Record missing protection or regression tests in the appropriate work package; do not add dormant or unapproved features to the frozen cycle. The [upstream register](upstream-register.md) retains the full set of upstream decisions.
