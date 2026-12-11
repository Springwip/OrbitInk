# Statistiques — UI specification R2

**Status:** required design target, not implemented or hardware-validated. Original reference: 04-statistics.svg. R2 supersedes incompatible geometry in R1. Native mockups: [a4](../annotated-mockups/a4/04-statistics.svg) / [metalio](../annotated-mockups/metalio/04-statistics.svg). French example strings only; EN/FR/PT2 actual translations mandatory.

## Intent and composition

Large primary reading metric, period controls, clean bar chart and secondary metrics. No dense widget collage.

Week/month/year segmented selection; total time, average or actual comparison if available; seven-day bars for week; period-specific chart if data exists; four secondary metrics; optional detailed history.

## Layout contract

Coordinates are portrait reference pixels for 552×768 A4; Metalio uses the physical-density conversion and independent vertical layout defined in [responsive layouts](../responsive-layouts.md). header 0–110; periods 116–192; main metrics 208–296; chart 310–470; secondary metrics 485–593; details 610–footer. Apply actual measured font line height, safe insets and footer clipping. Shared components in [components](../components.md). SVG text sizes are reference em sizes, not a demand for a new font rasterizer. Targets are normative for structure and relative placement; if content does not fit, paginate/reflow, never shrink below readable metrics. Small text and secondary non-action elements must remain distinct from touch targets.

## Interaction contract

Period changes locally using actual aggregates; stats action opens history; button focus includes periods; chart is noninteractive unless underlying data supports drilldown. No network on paint.

## Required state coverage

When aggregate unavailable disable period with explanation, retain week, document dependency; distinguish zero and unavailable; graph has baseline and unit, no invented +18%. Metalio adds year/record detail if available.

## Acceptance

- Same fixture, locale and device geometry as the target; compare old / R2 target / actual simulator in one report.
- Verify composition, relative prominence, shared tokens, clipping, focus order, navigation and reachability. A simpler inherited list cannot substitute for a required grid without approved exception.
- Check EN, FR, PT2, default and large UI scale, long labels, empty/loading/error states relevant to this screen, touch and physical inputs. Preserve existing capabilities, settings and data.
- Measure incremental firmware flash, static/peak RAM, largest free block, render and refresh behavior with equal baseline conditions. No new full-screen buffer. Hardware acceptance required; simulator only proves software layout.
- Any omitted or unsupported item has an explicit dependency, measured or code-backed reason, proposed alternative and approval before marking complete. No fictional production values.
