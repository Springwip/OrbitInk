# Réglages — UI specification R2

**Status:** required design target, not implemented or hardware-validated. Original reference: 07-settings.svg. R2 supersedes incompatible geometry in R1. Native mockups: [a4](../annotated-mockups/a4/07-settings.svg) / [metalio](../annotated-mockups/metalio/07-settings.svg). French example strings only; EN/FR/PT2 actual translations mandatory.

## Intent and composition

Use consistent category rows with icon, title, secondary description, chevron. Avoid duplicated setting destinations.

Display, Reading, Controls, BookOrbit, System, Diagnostics, About/Updates; footer nav. Submenus use same row grammar; toggles and selectors display actual value.

## Layout contract

Coordinates are portrait reference pixels for 552×768 A4; Metalio uses the physical-density conversion and independent vertical layout defined in [responsive layouts](../responsive-layouts.md). header 0–110; seven 80px rows start 118; footer bottom 80; if font scale/translation needs more height, paginate, never cover footer. Apply actual measured font line height, safe insets and footer clipping. Shared components in [components](../components.md). SVG text sizes are reference em sizes, not a demand for a new font rasterizer. Targets are normative for structure and relative placement; if content does not fit, paginate/reflow, never shrink below readable metrics. Small text and secondary non-action elements must remain distinct from touch targets.

## Interaction contract

Tap row enters submenu; up/down focus and confirm; Back goes parent; toggles commit only on activation; destructive reset confirmation; restore prior scroll and focus.

## Required state coverage

Long translated labels use subtitle wrap or pagination; hardware-specific unsupported controls hidden or explicitly disabled; preserve all existing settings and UI scale. Never silently remove advanced options.

## Acceptance

- Same fixture, locale and device geometry as the target; compare old / R2 target / actual simulator in one report.
- Verify composition, relative prominence, shared tokens, clipping, focus order, navigation and reachability. A simpler inherited list cannot substitute for a required grid without approved exception.
- Check EN, FR, PT2, default and large UI scale, long labels, empty/loading/error states relevant to this screen, touch and physical inputs. Preserve existing capabilities, settings and data.
- Measure incremental firmware flash, static/peak RAM, largest free block, render and refresh behavior with equal baseline conditions. No new full-screen buffer. Hardware acceptance required; simulator only proves software layout.
- Any omitted or unsupported item has an explicit dependency, measured or code-backed reason, proposed alternative and approval before marking complete. No fictional production values.
