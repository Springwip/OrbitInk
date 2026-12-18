# ADR-0005 — Interface font and icon rendering

Status: Accepted for trial; final hardware acceptance pending (18 December 2026). Requirements: P-07, P-08, P-09.

## Context

Simulator captures and initial interface review showed irregular and heavy small glyphs. The reported 17 December local audit identified the low monochrome conversion threshold and lack of suitable hinting as potential causes, compared font families and tested generator variants. The study was local, so the exact generated assets, timings and measurement results must be reconciled before claiming delivered improvements.

The existing generator is [fontconvert.py](../../lib/EpdFont/scripts/fontconvert.py); the UI and reading grayscale paths have different refresh requirements. Reader render capability is not proof that all interface screens can use grayscale safely.

## Alternatives

Change font family only; increase monochrome threshold without hinting; combine hinting and controlled threshold; or render the full interface in grayscale.

## Decision

Qualify the reported 1-bit candidate: light/vertical FreeType hinting, proposed 40% threshold, Inter Medium for the smallest A4 UI size, remaining Inter roles and editorial ChareInk7 titles, and pixel-grid aligned icons. Implement it reproducibly through the source generator and assets; maintain existing Unicode coverage. Do not change EPUB reading rendering or remove supported characters to save space. No 2-bit UI rollout in beta.4 or beta.5.

## Consequences and acceptance

Compare identical texts, sizes, normal/inverse colours and icons at native resolution. Record generator inputs, flags, asset hashes, build sizes, flash/PSRAM cost, target-specific layout effects and regression tests. A4 physical legibility in daylight/frontlight and selection states is necessary; Metalio remains pending real-device evidence. Reject clipping, poor inverse readability or coverage regressions. If the trial is not satisfactory, revise it with evidence; do not adopt it merely because the simulator looks better.

A future grayscale RFC must validate per-target waveform and partial refresh, redraw replay, overlays, buffer/heap, actual timing and battery impact. Retain the research separately; do not import it into production without approval.

Sources: [font development](../development/font-development.md), [product design](../design/design-document.md), [RFC-0001](../rfc/0001-beta4-interface.md).
