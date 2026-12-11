# Lecteur EPUB — UI specification R2

**Status:** required design target, not implemented or hardware-validated. Original reference: 05-reader-menu.svg. R2 supersedes incompatible geometry in R1. Native mockups: [a4](../annotated-mockups/a4/05-reader.svg) / [metalio](../annotated-mockups/metalio/05-reader.svg). French example strings only; EN/FR/PT2 actual translations mandatory.

## Intent and composition

Keep book typography untouched. Contextual lower panel, not a new full-screen reader. No decorative dimming or animation.

Book page occupies full display normally; when menu opens, bottom panel with two-column by four-row action grid with 76px targets, position and close. Existing advanced settings remain accessible.

## Layout contract

Coordinates are portrait reference pixels for 552×768 A4; Metalio uses the physical-density conversion and independent vertical layout defined in [responsive layouts](../responsive-layouts.md). panel bottom 448 reference px; close target 76×76 top-right; actions two columns × four rows, each 246×76, pitch 80; paginate for larger UI scale rather than overlap. Reading page remains full screen normally. Apply actual measured font line height, safe insets and footer clipping. Shared components in [components](../components.md). SVG text sizes are reference em sizes, not a demand for a new font rasterizer. Targets are normative for structure and relative placement; if content does not fit, paginate/reflow, never shrink below readable metrics. Small text and secondary non-action elements must remain distinct from touch targets.

## Interaction contract

Tap or button opens existing menu; actions map to font, layout, light, refresh, chapters, bookmarks, dictionary, sync; close restores exact page and focus; position opens safe existing navigation; no destructive actions without confirmation.

## Required state coverage

No frontlight hides/disables related action with reason; unavailable sync clearly marked; long labels wrap; menu pages if large UI scale; return from dictionary/annotation preserves page; no screenshot buffer or new alpha compositing.

## Acceptance

- Same fixture, locale and device geometry as the target; compare old / R2 target / actual simulator in one report.
- Verify composition, relative prominence, shared tokens, clipping, focus order, navigation and reachability. A simpler inherited list cannot substitute for a required grid without approved exception.
- Check EN, FR, PT2, default and large UI scale, long labels, empty/loading/error states relevant to this screen, touch and physical inputs. Preserve existing capabilities, settings and data.
- Measure incremental firmware flash, static/peak RAM, largest free block, render and refresh behavior with equal baseline conditions. No new full-screen buffer. Hardware acceptance required; simulator only proves software layout.
- Any omitted or unsupported item has an explicit dependency, measured or code-backed reason, proposed alternative and approval before marking complete. No fictional production values.
