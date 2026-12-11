# Bibliothèque — UI specification R2

**Status:** required design target, not implemented or hardware-validated. Original reference: 02-library.svg. R2 supersedes incompatible geometry in R1. Native mockups: [a4](../annotated-mockups/a4/02-library.svg) / [metalio](../annotated-mockups/metalio/02-library.svg). French example strings only; EN/FR/PT2 actual translations mandatory.

## Intent and composition

A cover-led grid is a required presentation mode alongside the retained efficient list mode; do not replace it with status tabs alone.

Header with back/search/overflow, segmented status filter, sort/view controls, two columns of actual covers with title and author; three columns only after measured readability. List mode uses thumbnail/icon and status.

## Layout contract

Coordinates are portrait reference pixels for 552×768 A4; Metalio uses the physical-density conversion and independent vertical layout defined in [responsive layouts](../responsive-layouts.md). status/header 0–110; filters 116–192; sort 192–240; grid viewport 244 to navigation; tile pitch 258×212; pagination before footer. Grid cells fit two columns, never horizontally scroll. Apply actual measured font line height, safe insets and footer clipping. Shared components in [components](../components.md). SVG text sizes are reference em sizes, not a demand for a new font rasterizer. Targets are normative for structure and relative placement; if content does not fit, paginate/reflow, never shrink below readable metrics. Small text and secondary non-action elements must remain distinct from touch targets.

## Interaction contract

Tap cover opens book; long press invokes existing book actions; filters All/Not finished/Finished apply to both layouts; grid/list toggle retained; physical focus linear row-major; page scroll uses existing paging. Continue reading distinct from never opened if data supports it.

## Required state coverage

Empty library: add/transfer/catalog action; empty filter: clear filter; missing cover fallback title; unknown author omitted; loading uses cached results; error retry. Keep sort/filter and focus across navigation. No forced cover decoding for offscreen books.

## Acceptance

- Same fixture, locale and device geometry as the target; compare old / R2 target / actual simulator in one report.
- Verify composition, relative prominence, shared tokens, clipping, focus order, navigation and reachability. A simpler inherited list cannot substitute for a required grid without approved exception.
- Check EN, FR, PT2, default and large UI scale, long labels, empty/loading/error states relevant to this screen, touch and physical inputs. Preserve existing capabilities, settings and data.
- Measure incremental firmware flash, static/peak RAM, largest free block, render and refresh behavior with equal baseline conditions. No new full-screen buffer. Hardware acceptance required; simulator only proves software layout.
- Any omitted or unsupported item has an explicit dependency, measured or code-backed reason, proposed alternative and approval before marking complete. No fictional production values.
