# Annotations / Annotations — R3

**Status:** approved visual direction, vector reference, implementation and physical validation pending. Mockups contain fictional test data. English and French only. Actual feature availability gates actions.

## Design and behavior

Unified entry to supported types only. Tap excerpt jumps to exact recorded position; delete requires confirmation; unavailable locations report error. Preserve existing synchronization.

## States and constraints

Empty category helpful message; long excerpt wrap; unsupported highlight type hidden; sync conflict existing policy.

Additional rendered state studies: empty (both applicable devices and languages). All other applicable states must be captured in simulator acceptance.

## Exact placement and hit map

Every native rectangle below is derived from the corresponding visual source and recorded in JSON; coordinates are top-left, pixels, right/bottom exclusive. Text sizes are target em sizes, not measured glyph heights. Baselines, alignment, fill, corner radii and icon IDs are in JSON. The renderer must use actual font metrics, wrap or paginate instead of clipping; no unapproved aesthetic simplification. Focus order is the listed logical order, and physical mappings must follow existing device capabilities. All normal targets ≥76 reference units except the explicit compact keyboard. Parent blocks and text/icon rectangles are not additional touch actions.

### A4 / EN

[Visual](../visual-mockups/a4/en/09-annotations.svg) · [Exact JSON geometry](../technical-layouts/a4/en/09-annotations.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Battery |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| header-back-icon | icon | 43, 72 | 26 × 26 | back · Back |
| screen-title | text | 104, 52 | 424 × 55 | Annotations · 40px / 700 |
| annotation-type-bg-0 | block | 26, 132 | 164 × 76 | #202020 |
| annotation-type-text-0 | text | 31, 138 | 154 × 64 | Bookmarks · 21px / 700 |
| annotation-type-bg-1 | block | 194, 132 | 164 × 76 | #FAFAF7 |
| annotation-type-text-1 | text | 199, 138 | 154 × 64 | Highlights · 21px / 600 |
| annotation-type-bg-2 | block | 362, 132 | 164 × 76 | #FAFAF7 |
| annotation-type-text-2 | text | 367, 138 | 154 × 64 | Clippings · 21px / 600 |
| annotation0-icon | icon | 28, 261 | 26 × 26 | bookmark · Bookmark |
| annotation0-title | text | 70, 231 | 410 × 33 | Chapter 3 · 26px / 700 |
| annotation0-sub | text | 70, 266 | 410 × 51 | The beginning of the journey… · 19px / 400 |
| annotation0-chevron | icon | 496, 261 | 26 × 26 | chevron_right · Next item |
| annotation0-rule | block | 24, 320 | 504 × 2 | #B8B8B8 |
| annotation1-icon | icon | 28, 365 | 26 × 26 | bookmark · Bookmark |
| annotation1-title | text | 70, 335 | 410 × 33 | Chapter 8 · 26px / 700 |
| annotation1-sub | text | 70, 370 | 410 × 51 | An unexpected discovery… · 19px / 400 |
| annotation1-chevron | icon | 496, 365 | 26 × 26 | chevron_right · Next item |
| annotation1-rule | block | 24, 424 | 504 × 2 | #B8B8B8 |
| annotation2-icon | icon | 28, 469 | 26 × 26 | bookmark · Bookmark |
| annotation2-title | text | 70, 439 | 410 × 33 | Chapter 18 · 26px / 700 |
| annotation2-sub | text | 70, 474 | 410 × 51 | Time seemed suspended… · 19px / 400 |
| annotation2-chevron | icon | 496, 469 | 26 × 26 | chevron_right · Next item |
| annotation2-rule | block | 24, 528 | 504 × 2 | #B8B8B8 |
| annotation-back-bg | block | 24, 668 | 504 × 76 | #FAFAF7 |
| annotation-back-icon | icon | 38, 693 | 26 × 26 | back · Back |
| annotation-back-label | text | 72, 672 | 446 × 68 | Return to book · 23px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 24, 48, 76, 76 | Return to previous screen and focus |
| 2 | annotation-type-0 | 24, 132, 168, 76 | Select Bookmarks; preserve view and filter |
| 3 | annotation-type-1 | 192, 132, 168, 76 | Select Highlights; preserve view and filter |
| 4 | annotation-type-2 | 360, 132, 168, 76 | Select Clippings; preserve view and filter |
| 5 | annotation0 | 24, 226, 504, 96 | Jump to saved book position |
| 6 | annotation1 | 24, 330, 504, 96 | Jump to saved book position |
| 7 | annotation2 | 24, 434, 504, 96 | Jump to saved book position |
| 8 | annotation-back | 24, 668, 504, 76 | Restore previous reading context |

### A4 / FR

[Visual](../visual-mockups/a4/fr/09-annotations.svg) · [Exact JSON geometry](../technical-layouts/a4/fr/09-annotations.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Batterie |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| header-back-icon | icon | 43, 72 | 26 × 26 | back · Retour |
| screen-title | text | 104, 52 | 424 × 55 | Annotations · 40px / 700 |
| annotation-type-bg-0 | block | 26, 132 | 164 × 76 | #202020 |
| annotation-type-text-0 | text | 31, 138 | 154 × 64 | Signets · 21px / 700 |
| annotation-type-bg-1 | block | 194, 132 | 164 × 76 | #FAFAF7 |
| annotation-type-text-1 | text | 199, 138 | 154 × 64 | Surlignés · 21px / 600 |
| annotation-type-bg-2 | block | 362, 132 | 164 × 76 | #FAFAF7 |
| annotation-type-text-2 | text | 367, 138 | 154 × 64 | Extraits · 21px / 600 |
| annotation0-icon | icon | 28, 261 | 26 × 26 | bookmark · Signet |
| annotation0-title | text | 70, 231 | 410 × 33 | Chapitre 3 · 26px / 700 |
| annotation0-sub | text | 70, 266 | 410 × 51 | Le début du voyage… · 19px / 400 |
| annotation0-chevron | icon | 496, 261 | 26 × 26 | chevron_right · Élément suivant |
| annotation0-rule | block | 24, 320 | 504 × 2 | #B8B8B8 |
| annotation1-icon | icon | 28, 365 | 26 × 26 | bookmark · Signet |
| annotation1-title | text | 70, 335 | 410 × 33 | Chapitre 8 · 26px / 700 |
| annotation1-sub | text | 70, 370 | 410 × 51 | Une découverte inattendue… · 19px / 400 |
| annotation1-chevron | icon | 496, 365 | 26 × 26 | chevron_right · Élément suivant |
| annotation1-rule | block | 24, 424 | 504 × 2 | #B8B8B8 |
| annotation2-icon | icon | 28, 469 | 26 × 26 | bookmark · Signet |
| annotation2-title | text | 70, 439 | 410 × 33 | Chapitre 18 · 26px / 700 |
| annotation2-sub | text | 70, 474 | 410 × 51 | Le temps semblait suspendu… · 19px / 400 |
| annotation2-chevron | icon | 496, 469 | 26 × 26 | chevron_right · Élément suivant |
| annotation2-rule | block | 24, 528 | 504 × 2 | #B8B8B8 |
| annotation-back-bg | block | 24, 668 | 504 × 76 | #FAFAF7 |
| annotation-back-icon | icon | 38, 693 | 26 × 26 | back · Retour |
| annotation-back-label | text | 72, 672 | 446 × 68 | Retour à la lecture · 23px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 24, 48, 76, 76 | Return to previous screen and focus |
| 2 | annotation-type-0 | 24, 132, 168, 76 | Select Signets; preserve view and filter |
| 3 | annotation-type-1 | 192, 132, 168, 76 | Select Surlignés; preserve view and filter |
| 4 | annotation-type-2 | 360, 132, 168, 76 | Select Extraits; preserve view and filter |
| 5 | annotation0 | 24, 226, 504, 96 | Jump to saved book position |
| 6 | annotation1 | 24, 330, 504, 96 | Jump to saved book position |
| 7 | annotation2 | 24, 434, 504, 96 | Jump to saved book position |
| 8 | annotation-back | 24, 668, 504, 76 | Restore previous reading context |

### METALIO / EN

[Visual](../visual-mockups/metalio/en/09-annotations.svg) · [Exact JSON geometry](../technical-layouts/metalio/en/09-annotations.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Battery |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| header-back-icon | icon | 53, 89 | 33 × 32 | back · Back |
| screen-title | text | 129, 64 | 525 × 69 | Annotations · 50px / 700 |
| annotation-type-bg-0 | block | 32, 164 | 203 × 94 | #202020 |
| annotation-type-text-0 | text | 38, 171 | 191 × 79 | Bookmarks · 26px / 700 |
| annotation-type-bg-1 | block | 240, 164 | 204 × 94 | #FAFAF7 |
| annotation-type-text-1 | text | 247, 171 | 190 × 79 | Highlights · 26px / 600 |
| annotation-type-bg-2 | block | 449, 164 | 203 × 94 | #FAFAF7 |
| annotation-type-text-2 | text | 455, 171 | 191 × 79 | Clippings · 26px / 600 |
| annotation0-icon | icon | 35, 323 | 32 × 33 | bookmark · Bookmark |
| annotation0-title | text | 87, 286 | 508 × 41 | Chapter 3 · 32px / 700 |
| annotation0-sub | text | 87, 330 | 508 × 63 | The beginning of the journey… · 24px / 400 |
| annotation0-chevron | icon | 615, 323 | 32 × 33 | chevron_right · Next item |
| annotation0-rule | block | 30, 397 | 624 × 2 | #B8B8B8 |
| annotation1-icon | icon | 35, 452 | 32 × 33 | bookmark · Bookmark |
| annotation1-title | text | 87, 415 | 508 × 41 | Chapter 8 · 32px / 700 |
| annotation1-sub | text | 87, 458 | 508 × 64 | An unexpected discovery… · 24px / 400 |
| annotation1-chevron | icon | 615, 452 | 32 × 33 | chevron_right · Next item |
| annotation1-rule | block | 30, 525 | 624 × 3 | #B8B8B8 |
| annotation2-icon | icon | 35, 581 | 32 × 32 | bookmark · Bookmark |
| annotation2-title | text | 87, 544 | 508 × 41 | Chapter 18 · 32px / 700 |
| annotation2-sub | text | 87, 587 | 508 × 64 | Time seemed suspended… · 24px / 400 |
| annotation2-chevron | icon | 615, 581 | 32 × 32 | chevron_right · Next item |
| annotation2-rule | block | 30, 654 | 624 × 3 | #B8B8B8 |
| annotation-back-bg | block | 30, 1092 | 624 × 94 | #FAFAF7 |
| annotation-back-icon | icon | 47, 1123 | 32 × 32 | back · Back |
| annotation-back-label | text | 89, 1097 | 553 × 84 | Return to book · 29px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 30, 59, 94, 95 | Return to previous screen and focus |
| 2 | annotation-type-0 | 30, 164, 208, 94 | Select Bookmarks; preserve view and filter |
| 3 | annotation-type-1 | 238, 164, 208, 94 | Select Highlights; preserve view and filter |
| 4 | annotation-type-2 | 446, 164, 208, 94 | Select Clippings; preserve view and filter |
| 5 | annotation0 | 30, 280, 624, 119 | Jump to saved book position |
| 6 | annotation1 | 30, 409, 624, 119 | Jump to saved book position |
| 7 | annotation2 | 30, 538, 624, 119 | Jump to saved book position |
| 8 | annotation-back | 30, 1092, 624, 94 | Restore previous reading context |

### METALIO / FR

[Visual](../visual-mockups/metalio/fr/09-annotations.svg) · [Exact JSON geometry](../technical-layouts/metalio/fr/09-annotations.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Batterie |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| header-back-icon | icon | 53, 89 | 33 × 32 | back · Retour |
| screen-title | text | 129, 64 | 525 × 69 | Annotations · 50px / 700 |
| annotation-type-bg-0 | block | 32, 164 | 203 × 94 | #202020 |
| annotation-type-text-0 | text | 38, 171 | 191 × 79 | Signets · 26px / 700 |
| annotation-type-bg-1 | block | 240, 164 | 204 × 94 | #FAFAF7 |
| annotation-type-text-1 | text | 247, 171 | 190 × 79 | Surlignés · 26px / 600 |
| annotation-type-bg-2 | block | 449, 164 | 203 × 94 | #FAFAF7 |
| annotation-type-text-2 | text | 455, 171 | 191 × 79 | Extraits · 26px / 600 |
| annotation0-icon | icon | 35, 323 | 32 × 33 | bookmark · Signet |
| annotation0-title | text | 87, 286 | 508 × 41 | Chapitre 3 · 32px / 700 |
| annotation0-sub | text | 87, 330 | 508 × 63 | Le début du voyage… · 24px / 400 |
| annotation0-chevron | icon | 615, 323 | 32 × 33 | chevron_right · Élément suivant |
| annotation0-rule | block | 30, 397 | 624 × 2 | #B8B8B8 |
| annotation1-icon | icon | 35, 452 | 32 × 33 | bookmark · Signet |
| annotation1-title | text | 87, 415 | 508 × 41 | Chapitre 8 · 32px / 700 |
| annotation1-sub | text | 87, 458 | 508 × 64 | Une découverte inattendue… · 24px / 400 |
| annotation1-chevron | icon | 615, 452 | 32 × 33 | chevron_right · Élément suivant |
| annotation1-rule | block | 30, 525 | 624 × 3 | #B8B8B8 |
| annotation2-icon | icon | 35, 581 | 32 × 32 | bookmark · Signet |
| annotation2-title | text | 87, 544 | 508 × 41 | Chapitre 18 · 32px / 700 |
| annotation2-sub | text | 87, 587 | 508 × 64 | Le temps semblait suspendu… · 24px / 400 |
| annotation2-chevron | icon | 615, 581 | 32 × 32 | chevron_right · Élément suivant |
| annotation2-rule | block | 30, 654 | 624 × 3 | #B8B8B8 |
| annotation-back-bg | block | 30, 1092 | 624 × 94 | #FAFAF7 |
| annotation-back-icon | icon | 47, 1123 | 32 × 32 | back · Retour |
| annotation-back-label | text | 89, 1097 | 553 × 84 | Retour à la lecture · 29px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 30, 59, 94, 95 | Return to previous screen and focus |
| 2 | annotation-type-0 | 30, 164, 208, 94 | Select Signets; preserve view and filter |
| 3 | annotation-type-1 | 238, 164, 208, 94 | Select Surlignés; preserve view and filter |
| 4 | annotation-type-2 | 446, 164, 208, 94 | Select Extraits; preserve view and filter |
| 5 | annotation0 | 30, 280, 624, 119 | Jump to saved book position |
| 6 | annotation1 | 30, 409, 624, 119 | Jump to saved book position |
| 7 | annotation2 | 30, 538, 624, 119 | Jump to saved book position |
| 8 | annotation-back | 30, 1092, 624, 94 | Restore previous reading context |


## Acceptance

Compare exact device and language fixtures against R3, then check large UI scale, long text, normal/empty/error states, touch and physical controls. Use current data and existing capabilities; no runtime SVG renderer or new framebuffer. Report cumulative flash, RAM/PSRAM, render and refresh deltas, preserve OTA margin. Simulator is not hardware proof. Any significant deviation requires explicit justification and approval. See [acceptance](../visual-acceptance.md).
