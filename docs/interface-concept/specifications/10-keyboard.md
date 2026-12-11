# Clavier — UI specification R2

**Status:** required design target, not implemented or hardware-validated. Original reference: New supplemental concept. R2 supersedes incompatible geometry in R1. Native mockups: [a4](../annotated-mockups/a4/10-keyboard.svg) / [metalio](../annotated-mockups/metalio/10-keyboard.svg). French example strings only; EN/FR/PT2 actual translations mandatory.

## Intent and composition

Compact keyboard optimized for 59 mm width; keys are an explicit exception to the 8 mm general touch target.

Input with cursor, cancel/confirm, three letter rows plus bottom space/backspace/enter, accent/alternate layout access.

## Layout contract

Coordinates are portrait reference pixels for 552×768 A4; Metalio uses the physical-density conversion and independent vertical layout defined in [responsive layouts](../responsive-layouts.md). header 0–110; input 120–198; keyboard bottom 350; key pitch ~50px for ten columns; separate input area; alternate layout for accents and symbols. Apply actual measured font line height, safe insets and footer clipping. Shared components in [components](../components.md). SVG text sizes are reference em sizes, not a demand for a new font rasterizer. Targets are normative for structure and relative placement; if content does not fit, paginate/reflow, never shrink below readable metrics. Small text and secondary non-action elements must remain distinct from touch targets.

## Interaction contract

Use existing keyboard and EN/FR/PT2 layouts; physical focus moves keys; touch uses actual hit rectangles; long press accent if supported, otherwise explicit alternate view; password masked, no logs.

## Required state coverage

At 10 keys across A4, ~5.1 mm pitch is unavoidable; verify actual key hit rates; offer fewer keys per page/alternate layout or physical input if too small. Long text scrolls; no clipping of cursor.

## Acceptance

- Same fixture, locale and device geometry as the target; compare old / R2 target / actual simulator in one report.
- Verify composition, relative prominence, shared tokens, clipping, focus order, navigation and reachability. A simpler inherited list cannot substitute for a required grid without approved exception.
- Check EN, FR, PT2, default and large UI scale, long labels, empty/loading/error states relevant to this screen, touch and physical inputs. Preserve existing capabilities, settings and data.
- Measure incremental firmware flash, static/peak RAM, largest free block, render and refresh behavior with equal baseline conditions. No new full-screen buffer. Hardware acceptance required; simulator only proves software layout.
- Any omitted or unsupported item has an explicit dependency, measured or code-backed reason, proposed alternative and approval before marking complete. No fictional production values.
