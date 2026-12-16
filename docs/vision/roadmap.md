# OrbitInk development roadmap

> [!NOTE]
> Proposal of 11 December 2026, written on the former `docs/orbitink-vision-roadmap` branch
> (last commit efdf9de) and moved here on 13 December 2026. It is a planning reference, not a record of
> delivered work. Branch rules follow [development cycle](../cycle-de-developpement.md).

> [!IMPORTANT]
> Since 16 December 2026 the end of the 0.1.0 cycle is fixed: beta.4 brings the last features,
> beta.5 is a feature-frozen audit and optimisation release, then release candidates and the
> stable 0.1.0. See the [beta.5 plan](../orbitink-next/beta5-plan.md).

Status: proposed direction, 2026-12-11. No feature below is claimed implemented merely because it is planned. This roadmap complements the ongoing OrbitInk Next programme and preserves its completed/in-progress work. Do not restart existing lots or overwrite the design branch.

## Parallel tracks

The A4 stabilization/release track continues independently. Keep diagnostics (implemented on development branch, physical validation pending per main README), BookOrbit Advanced (in development per main README), Performance & Power, Reading Experience, Firmware Management and Audio research traceable to the previous six-lot plan. Reconcile their exact status against branch heads before scheduling work.

| Phase | Work | Targets | Exit criteria |
| --- | --- | --- | --- |
| 0 | A4 stabilization, existing fixes, release readiness | A4 | Existing physical validation and regression gates; explicit owner release approval |
| 1 | Implement approved interface, including assets and screen specifications | Both; respect target capabilities | Actual simulator screenshots, navigation and localization checks; physical UI checks when available |
| 2 | Architecture and capability audit; upstream differential inventory | Both | Map existing modules, dependencies and inherited features using [repository organization](repository-organization.md); classify each candidate; document baselines and licenses |
| 3 | Reader Advanced: Matcha-derived dictionary morphology, navigation history, publisher fonts, series, file replacement continuity, EPUB upload optimization, book completion and per-book insights | Both, conditional by feature | No data loss, duplicates or regressions; native tests and target simulator checks; BookOrbit-compatible statistics |
| 4 | BookOrbit Advanced and Core: offline library, queues, recovery, sync, diagnostics, performance, power and firmware management | Both | Reconnect/conflict tests, migration and restore tests, measurable performance/power baselines |
| 5 | Metalio hardware foundation: panel driver, refresh, frontlight, touch, storage, RTC, battery, sleep, USB; investigate EchoPoint fixes | Metalio only | Factory backup/recovery, board identification and physical tests; A4 remains unchanged |
| 6 | Audio: local MP3/M4B/M4A playback, chapter navigation, saved positions, output routing, EPUB Media Overlays, optional TTS, BookOrbit audio sync | Metalio only; research/conditional | Hardware and codec feasibility, no A4 audio linkage, correct timing and recovery, validated API semantics, battery/thermal/memory budgets |
| 7 | Consolidation, regression, licensing, documentation and release | Per target | All applicable tests, physical validation, release-specific artifacts and explicit owner approval |

Phase numbers are work sequencing, not promised versions or new branches. Phases 2–4 may progress where they do not conflict with interface implementation. Phase 6 production integration depends on Phase 5; read-only research may happen earlier. A4 release must never depend on Metalio delivery.

## Candidate register and order

See [upstream register](../upstream/README.md) for the detailed selection and exclusion list. Evaluate already-inherited implementations first. High value: reading position integrity, dictionary lookup, navigation, BookOrbit reliability and Metalio audio/narration. Optional TTS only after language and resource feasibility (French, English, Portuguese, Spanish needs to be evaluated; EchoPoint currently documents English and Vietnamese). No translation, manga or language-learning additions.

## Acceptance protocol per lot

1. Record baseline commit, target(s), source commit, license/dependencies, and precise acceptance criteria; mark unsupported features explicitly.
2. Specify data contracts, error paths and UI behavior; retain approved design.
3. Implement small reviewable changes with no unrelated refactor; enforce build-time target exclusions.
4. Run target builds, native/regression tests, target simulator checks, resource and dependency audits.
5. Validate on actual supported hardware, with reproducible results and baseline comparisons. If unavailable, mark blocked; never claim physical validation.
6. Update documentation, changelog, real screenshots and notices. Report implemented/tested/physically validated/integrated/released separately.
7. Integrate only validated changes on `develop`; `main` receives a release candidate only with the owner's approval.

## Branch policy

Two permanent branches since 13 December 2026: `develop` for all work and for the alpha, beta and
release-candidate builds, `main` for stable releases only. Maturity is carried by tags and GitHub
releases, never by branches. See [development cycle](../cycle-de-developpement.md).
The interface reference is in [docs/interface-concept](../interface-concept/README.md) and the Metalio
probe in [tools/metalio-probe](../../tools/metalio-probe/README.md).

See [repository organization](repository-organization.md) for the migration and document-transfer protocol. No permanent module branches. No mass merges of external forks. No release, merge into main, deletion or firmware changes are authorized by this documentation proposal alone.
