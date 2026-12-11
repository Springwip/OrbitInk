# Accueil — UI specification R2

**Status:** required design target, not implemented or hardware-validated. Original reference: 01-home.svg / 01b-home-compact.svg. R2 supersedes incompatible geometry in R1. Native mockups: [a4](../annotated-mockups/a4/01-home.svg) / [metalio](../annotated-mockups/metalio/01-home.svg). French example strings only; EN/FR/PT2 actual translations mandatory.

## Intent and composition

Resume reading is the primary task; book cover and text form one large action. Restore the approved editorial composition, not an unframed version of the old widget grid.

System status, title, active book, weekly time and streak, yearly goal, four-destination navigation. No empty full-width Also reading placeholder.

## Layout contract

Coordinates are portrait reference pixels for 552×768 A4; Metalio uses the physical-density conversion and independent vertical layout defined in [responsive layouts](../responsive-layouts.md). status 0–46; heading 46–132; book 132–352; metrics 368–476; goal 492–552; sync 552–606; optional secondary content only on Metalio; navigation bottom 80. Apply actual measured font line height, safe insets and footer clipping. Shared components in [components](../components.md). SVG text sizes are reference em sizes, not a demand for a new font rasterizer. Targets are normative for structure and relative placement; if content does not fit, paginate/reflow, never shrink below readable metrics. Small text and secondary non-action elements must remain distinct from touch targets.

## Interaction contract

Tap book opens exact current position; sync icon invokes existing sync action with feedback; metric opens stats if supported; goal opens goals if supported; page navigation retains user widgets. Home button/Back follows current firmware semantics; physical up/down traverses actions in reading order.

## Required state coverage

No active book: one clear Open library action; zero metrics show 0 h / 0 days and explicit empty history; unavailable goal omitted or shown as not configured, never fabricated. Offline sync shows last known state. Long titles wrap twice, author ellipsis; no clipped progress. Metalio can show up to two other books if data exists.

## Acceptance

- Same fixture, locale and device geometry as the target; compare old / R2 target / actual simulator in one report.
- Verify composition, relative prominence, shared tokens, clipping, focus order, navigation and reachability. A simpler inherited list cannot substitute for a required grid without approved exception.
- Check EN, FR, PT2, default and large UI scale, long labels, empty/loading/error states relevant to this screen, touch and physical inputs. Preserve existing capabilities, settings and data.
- Measure incremental firmware flash, static/peak RAM, largest free block, render and refresh behavior with equal baseline conditions. No new full-screen buffer. Hardware acceptance required; simulator only proves software layout.
- Any omitted or unsupported item has an explicit dependency, measured or code-backed reason, proposed alternative and approval before marking complete. No fictional production values.
