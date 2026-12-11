# Startup / Démarrage — R3

**Status:** approved visual direction, vector reference, implementation and physical validation pending. Mockups contain fictional test data. English and French only. Actual feature availability gates actions.

## Design and behavior

Use exact existing brand SVG, not the incorrect generated moodboard mark. Boot status reflects actual operation; no imposed delay. Existing custom sleep cover and safe recovery remain intact.

## States and constraints

SD missing, boot failure, update/recovery and sleep separate states; no unverified recovery action.

Additional rendered state studies: error (both applicable devices and languages). All other applicable states must be captured in simulator acceptance.

## Exact placement and hit map

Every native rectangle below is derived from the corresponding visual source and recorded in JSON; coordinates are top-left, pixels, right/bottom exclusive. Text sizes are target em sizes, not measured glyph heights. Baselines, alignment, fill, corner radii and icon IDs are in JSON. The renderer must use actual font metrics, wrap or paginate instead of clipping; no unapproved aesthetic simplification. Focus order is the listed logical order, and physical mappings must follow existing device capabilities. All normal targets ≥76 reference units except the explicit compact keyboard. Parent blocks and text/icon rectangles are not additional touch actions.

### A4 / EN

[Visual](../visual-mockups/a4/en/13-system.svg) · [Exact JSON geometry](../technical-layouts/a4/en/13-system.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| official-logo | official brand | 184, 236 | 184 × 184 | assets/branding/orbitink-mark.svg |
| boot-name | text | 24, 429 | 504 × 62 | ORBITINK · 48px / 700 |
| boot-tagline | text | 24, 494 | 504 × 40 | Your reading. In sync. · 24px / 400 |
| boot-state | text | 24, 663 | 504 × 48 | Starting… · 25px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| — | — | — | No input on this state |

### A4 / FR

[Visual](../visual-mockups/a4/fr/13-system.svg) · [Exact JSON geometry](../technical-layouts/a4/fr/13-system.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| official-logo | official brand | 184, 236 | 184 × 184 | assets/branding/orbitink-mark.svg |
| boot-name | text | 24, 429 | 504 × 62 | ORBITINK · 48px / 700 |
| boot-tagline | text | 24, 494 | 504 × 40 | Your reading. In sync. · 24px / 400 |
| boot-state | text | 24, 663 | 504 × 48 | Démarrage… · 25px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| — | — | — | No input on this state |

### METALIO / EN

[Visual](../visual-mockups/metalio/en/13-system.svg) · [Exact JSON geometry](../technical-layouts/metalio/en/13-system.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| official-logo | official brand | 228, 425 | 228 × 228 | assets/branding/orbitink-mark.svg |
| boot-name | text | 30, 664 | 624 × 77 | ORBITINK · 59px / 700 |
| boot-tagline | text | 30, 744 | 624 × 50 | Your reading. In sync. · 30px / 400 |
| boot-state | text | 30, 1086 | 624 × 59 | Starting… · 31px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| — | — | — | No input on this state |

### METALIO / FR

[Visual](../visual-mockups/metalio/fr/13-system.svg) · [Exact JSON geometry](../technical-layouts/metalio/fr/13-system.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| official-logo | official brand | 228, 425 | 228 × 228 | assets/branding/orbitink-mark.svg |
| boot-name | text | 30, 664 | 624 × 77 | ORBITINK · 59px / 700 |
| boot-tagline | text | 30, 744 | 624 × 50 | Your reading. In sync. · 30px / 400 |
| boot-state | text | 30, 1086 | 624 × 59 | Démarrage… · 31px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| — | — | — | No input on this state |


## Acceptance

Compare exact device and language fixtures against R3, then check large UI scale, long text, normal/empty/error states, touch and physical controls. Use current data and existing capabilities; no runtime SVG renderer or new framebuffer. Report cumulative flash, RAM/PSRAM, render and refresh deltas, preserve OTA margin. Simulator is not hardware proof. Any significant deviation requires explicit justification and approval. See [acceptance](../visual-acceptance.md).
