# Annotations — UI specification R2

**Status:** required design target, not implemented or hardware-validated. Original reference: New supplemental concept. R2 supersedes incompatible geometry in R1. Native mockups: [a4](../annotated-mockups/a4/09-annotations.svg) / [metalio](../annotated-mockups/metalio/09-annotations.svg). French example strings only; EN/FR/PT2 actual translations mandatory.

## Intent and composition

Readable list of bookmarks, highlights and clippings; preserve underlying features and synchronization.

Tabs for supported types; each row contains excerpt, chapter/location and optional date. Empty state with instructions.

## Layout contract

Coordinates are portrait reference pixels for 552×768 A4; Metalio uses the physical-density conversion and independent vertical layout defined in [responsive layouts](../responsive-layouts.md). header 0–110; tabs 116–192; 96px rows start 216; bottom action 100; paginate. Apply actual measured font line height, safe insets and footer clipping. Shared components in [components](../components.md). SVG text sizes are reference em sizes, not a demand for a new font rasterizer. Targets are normative for structure and relative placement; if content does not fit, paginate/reflow, never shrink below readable metrics. Small text and secondary non-action elements must remain distinct from touch targets.

## Interaction contract

Tap entry jumps to book position through existing navigation; overflow/edit/delete only existing actions, confirmation for deletion; Back preserves context.

## Required state coverage

No annotations: helpful message, no empty rows; long excerpts wrap; unresolved location gives clear error, no silent relocation; sync conflicts keep existing policy.

## Acceptance

- Same fixture, locale and device geometry as the target; compare old / R2 target / actual simulator in one report.
- Verify composition, relative prominence, shared tokens, clipping, focus order, navigation and reachability. A simpler inherited list cannot substitute for a required grid without approved exception.
- Check EN, FR, PT2, default and large UI scale, long labels, empty/loading/error states relevant to this screen, touch and physical inputs. Preserve existing capabilities, settings and data.
- Measure incremental firmware flash, static/peak RAM, largest free block, render and refresh behavior with equal baseline conditions. No new full-screen buffer. Hardware acceptance required; simulator only proves software layout.
- Any omitted or unsupported item has an explicit dependency, measured or code-backed reason, proposed alternative and approval before marking complete. No fictional production values.
