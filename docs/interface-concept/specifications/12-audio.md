# Audio Metalio — UI specification R2

**Status:** required design target, not implemented or hardware-validated. Original reference: New supplemental concept. R2 supersedes incompatible geometry in R1. Native mockups: [metalio](../annotated-mockups/metalio/12-audio.svg). French example strings only; EN/FR/PT2 actual translations mandatory.

## Intent and composition

Metalio-only proposed screen, conditional on real playback and API support. No A4 audio code or assets.

Cover, title/author, chapter, elapsed/remaining, seek, play/pause, skip controls, chapter list and playback rate if supported.

## Layout contract

Coordinates are portrait reference pixels for 552×768 A4; Metalio uses the physical-density conversion and independent vertical layout defined in [responsive layouts](../responsive-layouts.md). Metalio only: header 0–110; cover 150–430; metadata 450–530; progress 550–640; controls 662–746; chapters 770–846 (reference units). Apply actual measured font line height, safe insets and footer clipping. Shared components in [components](../components.md). SVG text sizes are reference em sizes, not a demand for a new font rasterizer. Targets are normative for structure and relative placement; if content does not fit, paginate/reflow, never shrink below readable metrics. Small text and secondary non-action elements must remain distinct from touch targets.

## Interaction contract

Play/pause and seek only actual player capabilities; physical controls mapped after testing; persist progress through verified local/server mechanisms; no sync if unsupported.

## Required state coverage

No audio, unavailable source, buffer, offline, unsupported codec, failed playback; never display controls for unsupported hardware. Hardware remains unvalidated.

## Acceptance

- Same fixture, locale and device geometry as the target; compare old / R2 target / actual simulator in one report.
- Verify composition, relative prominence, shared tokens, clipping, focus order, navigation and reachability. A simpler inherited list cannot substitute for a required grid without approved exception.
- Check EN, FR, PT2, default and large UI scale, long labels, empty/loading/error states relevant to this screen, touch and physical inputs. Preserve existing capabilities, settings and data.
- Measure incremental firmware flash, static/peak RAM, largest free block, render and refresh behavior with equal baseline conditions. No new full-screen buffer. Hardware acceptance required; simulator only proves software layout.
- Any omitted or unsupported item has an explicit dependency, measured or code-backed reason, proposed alternative and approval before marking complete. No fictional production values.
