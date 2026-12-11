# Firmware — UI specification R2

**Status:** required design target, not implemented or hardware-validated. Original reference: New supplemental concept. R2 supersedes incompatible geometry in R1. Native mockups: [a4](../annotated-mockups/a4/11-firmware.svg) / [metalio](../annotated-mockups/metalio/11-firmware.svg). French example strings only; EN/FR/PT2 actual translations mandatory.

## Intent and composition

Clear device/channel/current version and separate update/rollback actions with safe confirmations.

Installed version and channel; available release only if verified; check/update, previous version if safe, details and recovery guidance.

## Layout contract

Coordinates are portrait reference pixels for 552×768 A4; Metalio uses the physical-density conversion and independent vertical layout defined in [responsive layouts](../responsive-layouts.md). header 0–110; 90px info rows; actions 410–578; warnings below; paginate if text wraps. Apply actual measured font line height, safe insets and footer clipping. Shared components in [components](../components.md). SVG text sizes are reference em sizes, not a demand for a new font rasterizer. Targets are normative for structure and relative placement; if content does not fit, paginate/reflow, never shrink below readable metrics. Small text and secondary non-action elements must remain distinct from touch targets.

## Interaction contract

Existing board/channel/signature/hash checks remain; confirm update/rollback, battery and free slot preflight; during write only safe cancel if supported; reboot after successful verification.

## Required state coverage

No update, offline, incompatible version, no previous slot, interrupted transfer, failed verification; show actionable reason. Rollback does not imply data rollback; compatibility warnings explicit. Do not invent recoverability.

## Acceptance

- Same fixture, locale and device geometry as the target; compare old / R2 target / actual simulator in one report.
- Verify composition, relative prominence, shared tokens, clipping, focus order, navigation and reachability. A simpler inherited list cannot substitute for a required grid without approved exception.
- Check EN, FR, PT2, default and large UI scale, long labels, empty/loading/error states relevant to this screen, touch and physical inputs. Preserve existing capabilities, settings and data.
- Measure incremental firmware flash, static/peak RAM, largest free block, render and refresh behavior with equal baseline conditions. No new full-screen buffer. Hardware acceptance required; simulator only proves software layout.
- Any omitted or unsupported item has an explicit dependency, measured or code-backed reason, proposed alternative and approval before marking complete. No fictional production values.
