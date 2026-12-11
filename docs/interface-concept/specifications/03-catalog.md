# Catalogue BookOrbit — UI specification R2

**Status:** required design target, not implemented or hardware-validated. Original reference: 03-catalog.svg. R2 supersedes incompatible geometry in R1. Native mockups: [a4](../annotated-mockups/a4/03-catalog.svg) / [metalio](../annotated-mockups/metalio/03-catalog.svg). French example strings only; EN/FR/PT2 actual translations mandatory.

## Intent and composition

Deliver the visual category grid and recent books; grouped legacy list alone is not conformant. Reuse current OPDS/BookOrbit APIs.

Search as first action; 2×2 category tiles Authors/Series/Collections/SmartScopes; recent books with cover, title, author and separate download action. All existing categories retained in secondary Browse all page, not discarded.

## Layout contract

Coordinates are portrait reference pixels for 552×768 A4; Metalio uses the physical-density conversion and independent vertical layout defined in [responsive layouts](../responsive-layouts.md). header 0–110; search 116–192; category grid 208–368; heading 380–418; recent rows 428–628; more categories on separate page or extra Metalio space; footer bottom 80. Apply actual measured font line height, safe insets and footer clipping. Shared components in [components](../components.md). SVG text sizes are reference em sizes, not a demand for a new font rasterizer. Targets are normative for structure and relative placement; if content does not fit, paginate/reflow, never shrink below readable metrics. Small text and secondary non-action elements must remain distinct from touch targets.

## Interaction contract

Search opens keyboard; tile opens facet list; book opens existing details or download flow; download action starts existing verified transfer; buttons focus search then grid row-major then recent book actions, back returns same position.

## Required state coverage

Offline cached content labeled; no server/account state opens setup; unsupported or unavailable counts show dash; empty facet explains; no recent books hides list and offers browse. Recent items fetched on demand or from existing response/cache, never from invented API.

## Acceptance

- Same fixture, locale and device geometry as the target; compare old / R2 target / actual simulator in one report.
- Verify composition, relative prominence, shared tokens, clipping, focus order, navigation and reachability. A simpler inherited list cannot substitute for a required grid without approved exception.
- Check EN, FR, PT2, default and large UI scale, long labels, empty/loading/error states relevant to this screen, touch and physical inputs. Preserve existing capabilities, settings and data.
- Measure incremental firmware flash, static/peak RAM, largest free block, render and refresh behavior with equal baseline conditions. No new full-screen buffer. Hardware acceptance required; simulator only proves software layout.
- Any omitted or unsupported item has an explicit dependency, measured or code-backed reason, proposed alternative and approval before marking complete. No fictional production values.
