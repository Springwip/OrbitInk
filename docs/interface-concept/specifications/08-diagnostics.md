# Diagnostics — UI specification R2

**Status:** required design target, not implemented or hardware-validated. Original reference: 08-diagnostics.svg. R2 supersedes incompatible geometry in R1. Native mockups: [a4](../annotated-mockups/a4/08-diagnostics.svg) / [metalio](../annotated-mockups/metalio/08-diagnostics.svg). French example strings only; EN/FR/PT2 actual translations mandatory.

## Intent and composition

One clear summary, compact 2×2 metrics, detailed diagnostics separately. Status must reflect real known health.

Battery, flash, RAM, PSRAM; VCOM, sync and SD logging; export and benchmarks; detail page for other existing data.

## Layout contract

Coordinates are portrait reference pixels for 552×768 A4; Metalio uses the physical-density conversion and independent vertical layout defined in [responsive layouts](../responsive-layouts.md). header 0–110; status 116–192; metrics 208–440; summary rows from 456; actions bottom 100; scroll extra rows. Apply actual measured font line height, safe insets and footer clipping. Shared components in [components](../components.md). SVG text sizes are reference em sizes, not a demand for a new font rasterizer. Targets are normative for structure and relative placement; if content does not fit, paginate/reflow, never shrink below readable metrics. Small text and secondary non-action elements must remain distinct from touch targets.

## Interaction contract

Tap metric opens detail if implemented; export invokes existing report flow; benchmarks require explicit action and status; logging control stays opt-in; Back preserves position.

## Required state coverage

Unknown value dash and reason, simulated values labeled; no healthy badge unless criteria established; critical errors prominent; no scan/network on paint, use snapshot; no extra logging by default.

## Acceptance

- Same fixture, locale and device geometry as the target; compare old / R2 target / actual simulator in one report.
- Verify composition, relative prominence, shared tokens, clipping, focus order, navigation and reachability. A simpler inherited list cannot substitute for a required grid without approved exception.
- Check EN, FR, PT2, default and large UI scale, long labels, empty/loading/error states relevant to this screen, touch and physical inputs. Preserve existing capabilities, settings and data.
- Measure incremental firmware flash, static/peak RAM, largest free block, render and refresh behavior with equal baseline conditions. No new full-screen buffer. Hardware acceptance required; simulator only proves software layout.
- Any omitted or unsupported item has an explicit dependency, measured or code-backed reason, proposed alternative and approval before marking complete. No fictional production values.
