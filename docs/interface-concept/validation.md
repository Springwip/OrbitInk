# Validation and rollout — proposal

## Baseline before coding

1. Coordinate with the active OrbitInk Next session; record the exact baseline commit, target environments, SDK pins, build flags, language resources, simulator fixtures, and existing themes.
2. Capture matching A4 and Metalio simulator screens. Measure flash binary and OTA margin, static RAM, free heap/PSRAM and largest allocation, repeated page/render and menu transitions, boot/wake, sync behavior and SD operations. Record min/median/p95 where repeatable and use equal conditions. Simulator timing is host timing, not hardware timing.
3. Audit shared rendering primitives and the cost of the proposed navigation, font choices and layouts. Do not add dependencies before proving need. Record known test failures separately from new regressions.

## Implementation sequence

- First implement the compact A4 home and common tokens/headers/actions using existing components. Compare with the fuller concept on actual A4. Keep customization and navigation parity.
- Then library, catalog, statistics, settings, contextual reader tools/dictionary, diagnostics, and web portal in small reviewable commits. Adapt Metalio using shared metrics and real screen dimensions. Retain existing theme compatibility.
- Add or revise tests and translations in the same commit as each user-visible change. Document unsupported API or device behavior rather than inventing placeholder states.
- Generate a real simulator screenshot gallery with deterministic fictional books and data for all three languages, both profiles, touch and buttons, long names, offline/error/loading states, portrait and supported rotation. Compare with concepts. Do not present SVG mockups as screenshots.

## Proposed engineering gates (not yet agreed or measured)

| Metric | Target / gate |
| --- | --- |
| Framework/dependencies | No additional GUI framework or runtime SVG renderer |
| Flash | Measure exact delta per device and build; aim for <= 32 KiB incremental UI code/assets versus equivalent baseline; if exceeded, justify and obtain approval rather than silently compromise OTA margin |
| RAM | No new full-screen buffers; measure static and peak dynamic memory; no degradation of largest free allocation that causes failures |
| Performance | No material regression in page-turn, screen-open or wake medians/p95 under identical conditions; investigate >5% repeatable degradation rather than treating it as an absolute benchmark without noise analysis |
| SD and network | No new render-triggered writes or requests; use existing cache and queues |
| Display | No additional full refresh unless required for image quality; readable one-bit states; verify ghosting and partial refresh |
| Power | Compare physical A4 reading and standby scenarios, same frontlight, Wi-Fi, books and settings; no claims from simulation |
| Functional | Existing features, settings, data, themes, annotations, dictionary, BookOrbit sync, recovery, language fallback remain functional |
| CI | Both device builds, relevant native/integration tests, no new unexplained failures, three-language checks |

The numerical gates are initial proposed review thresholds, not hard device limits. Establish exact budgets after measuring the current development branch. Do not change partitioning to satisfy a visual design goal.

## Physical A4 acceptance

Read comfortably at normal distance; inspect long labels and title wrapping; exercise finger targets and hardware navigation; verify dark/light and existing themes, dictionary index and repeated lookups, page turn, touch gestures, home/reader return, BookOrbit online/offline, sync on sleep, low memory, SD logging disabled/enabled, power cycles, and update/recovery. Compare against current baseline. Test at least several ordinary reading sessions with battery observations. Avoid changing physical VCOM calibration during UI tests. Metalio physical acceptance is deferred until receipt; no declaration of support based solely on compilation or simulation.

## Transfer and publication

This is documentation-only, not a firmware release. When approved, carry the design documents and mockups into develop/orbitink-next in a coordinated commit; keep that branch's own README. Do not merge this entire design branch into main. The actual implementation and final simulator screenshots must pass normal review, CI and physical tests before any promotion. Retain design/orbitink-interface as the permanent design reference. Maintain its documents independently of the firmware. Transfer only approved design files; never merge or cherry-pick the documentation-only cleanup commit into a firmware branch.
