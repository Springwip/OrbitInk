# Dictionnaire — UI specification R2

**Status:** required design target, not implemented or hardware-validated. Original reference: 06-dictionary.svg. R2 supersedes incompatible geometry in R1. Native mockups: [a4](../annotated-mockups/a4/06-dictionary.svg) / [metalio](../annotated-mockups/metalio/06-dictionary.svg). French example strings only; EN/FR/PT2 actual translations mandatory.

## Intent and composition

Present actual dictionary content as an editorial entry with strong headword; index progress is a separate state, not the delivered definition design.

Back/source header, large headword, part of speech only if present in source, definition text, optional source-provided example, page/scroll, history and source change.

## Layout contract

Coordinates are portrait reference pixels for 552×768 A4; Metalio uses the physical-density conversion and independent vertical layout defined in [responsive layouts](../responsive-layouts.md). header 0–110; source 110–160; word 170–274; definition viewport 288 to bottom action bar; actions bottom 100. Scroll/paginate text independently. Apply actual measured font line height, safe insets and footer clipping. Shared components in [components](../components.md). SVG text sizes are reference em sizes, not a demand for a new font rasterizer. Targets are normative for structure and relative placement; if content does not fit, paginate/reflow, never shrink below readable metrics. Small text and secondary non-action elements must remain distinct from touch targets.

## Interaction contract

Use existing search/indexing; cancel only at safe yield points; back restores selection/reading position; switch dictionaries uses installed list; long definition paginated. Tap history/source action; physical navigation through text and actions.

## Required state coverage

No dictionary: setup; no result: alternate forms if existing; indexing: measured progress only, otherwise static status with cancel; error: reason and retry. Do not parse or invent lexical structure absent from source. Keep chosen dictionary font or reader font.

## Acceptance

- Same fixture, locale and device geometry as the target; compare old / R2 target / actual simulator in one report.
- Verify composition, relative prominence, shared tokens, clipping, focus order, navigation and reachability. A simpler inherited list cannot substitute for a required grid without approved exception.
- Check EN, FR, PT2, default and large UI scale, long labels, empty/loading/error states relevant to this screen, touch and physical inputs. Preserve existing capabilities, settings and data.
- Measure incremental firmware flash, static/peak RAM, largest free block, render and refresh behavior with equal baseline conditions. No new full-screen buffer. Hardware acceptance required; simulator only proves software layout.
- Any omitted or unsupported item has an explicit dependency, measured or code-backed reason, proposed alternative and approval before marking complete. No fictional production values.
