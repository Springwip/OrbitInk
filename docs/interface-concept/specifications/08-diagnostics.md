# Diagnostics / Diagnostics — R3

**Status:** approved visual direction, vector reference, implementation and physical validation pending. Mockups contain fictional test data. English and French only. Actual feature availability gates actions.

## Design and behavior

Use actual battery/flash/RAM/PSRAM, not fictional CPU or desktop-size RAM from moodboard. No healthy badge unless supported by measured criteria. Details use existing diagnostics snapshot. Export and benchmark actions are explicit; logging stays opt-in.

## States and constraints

Unknown dash + reason; real errors visible; simulation explicitly labelled in evidence; no fake health; benchmark/export busy or failure feedback.

Additional rendered state studies: error (both applicable devices and languages). All other applicable states must be captured in simulator acceptance.

## Exact placement and hit map

Every native rectangle below is derived from the corresponding visual source and recorded in JSON; coordinates are top-left, pixels, right/bottom exclusive. Text sizes are target em sizes, not measured glyph heights. Baselines, alignment, fill, corner radii and icon IDs are in JSON. The renderer must use actual font metrics, wrap or paginate instead of clipping; no unapproved aesthetic simplification. Focus order is the listed logical order, and physical mappings must follow existing device capabilities. All normal targets ≥76 reference units except the explicit compact keyboard. Parent blocks and text/icon rectangles are not additional touch actions.

### A4 / EN

[Visual](../visual-mockups/a4/en/08-diagnostics.svg) · [Exact JSON geometry](../technical-layouts/a4/en/08-diagnostics.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Battery |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| header-back-icon | icon | 43, 72 | 26 × 26 | back · Back |
| screen-title | text | 104, 52 | 424 × 55 | Diagnostics · 40px / 700 |
| health-card | block | 24, 132 | 504 × 76 | #FAFAF7 |
| health-icon | icon | 38, 157 | 26 × 26 | info · About |
| health-label | text | 78, 136 | 438 × 68 | Device summary · 26px / 600 |
| battery-card | block | 24, 220 | 246 × 116 | #FAFAF7 |
| battery-icon | icon | 36, 232 | 26 × 26 | battery · Battery |
| battery-label | text | 69, 228 | 191 × 34 | Battery · 20px / 600 |
| battery-value | text | 36, 263 | 222 × 46 | 84% · 37px / 700 |
| flash-card | block | 282, 220 | 246 × 116 | #FAFAF7 |
| flash-icon | icon | 294, 232 | 26 × 26 | storage · Storage |
| flash-label | text | 327, 228 | 191 × 34 | Flash · 20px / 600 |
| flash-value | text | 294, 263 | 222 × 46 | 92.4% · 37px / 700 |
| ram-card | block | 24, 348 | 246 × 116 | #FAFAF7 |
| ram-icon | icon | 36, 360 | 26 × 26 | memory · Memory |
| ram-label | text | 69, 356 | 191 × 34 | Free RAM · 20px / 600 |
| ram-value | text | 36, 391 | 222 × 46 | 157 Kio · 37px / 700 |
| psram-card | block | 282, 348 | 246 × 116 | #FAFAF7 |
| psram-icon | icon | 294, 360 | 26 × 26 | memory · Memory |
| psram-label | text | 327, 356 | 191 × 34 | PSRAM · 20px / 600 |
| psram-value | text | 294, 391 | 222 × 46 | 4.2 Mio · 37px / 700 |
| vcom-icon | icon | 28, 501 | 26 × 26 | check · Check |
| vcom-title | text | 70, 481 | 330 × 66 | VCOM · 26px / 700 |
| vcom-value | text | 400, 481 | 128 × 66 | 3 / 3 · 22px / 600 |
| vcom-rule | block | 24, 550 | 504 × 2 | #B8B8B8 |
| sync-icon | icon | 28, 581 | 26 × 26 | sync · Synchronize |
| sync-title | text | 70, 561 | 330 × 66 | BookOrbit · 26px / 700 |
| sync-value | text | 400, 561 | 128 × 66 | Up to date · 22px / 600 |
| sync-rule | block | 24, 630 | 504 × 2 | #B8B8B8 |
| export-bg | block | 24, 668 | 246 × 76 | #202020 |
| export-icon | icon | 38, 693 | 26 × 26 | export · Export report |
| export-label | text | 72, 672 | 188 × 68 | Export · 23px / 600 |
| benchmarks-bg | block | 282, 668 | 246 × 76 | #FAFAF7 |
| benchmarks-icon | icon | 296, 693 | 26 × 26 | benchmark · Benchmark |
| benchmarks-label | text | 330, 672 | 188 × 68 | Tests · 23px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 24, 48, 76, 76 | Return to previous screen and focus |
| 2 | diagnostic-details | 24, 132, 504, 76 | Open existing detailed diagnostics |
| 3 | export | 24, 668, 246, 76 | Export actual diagnostic report |
| 4 | benchmarks | 282, 668, 246, 76 | Open existing benchmark controls |

### A4 / FR

[Visual](../visual-mockups/a4/fr/08-diagnostics.svg) · [Exact JSON geometry](../technical-layouts/a4/fr/08-diagnostics.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Batterie |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| header-back-icon | icon | 43, 72 | 26 × 26 | back · Retour |
| screen-title | text | 104, 52 | 424 × 55 | Diagnostics · 40px / 700 |
| health-card | block | 24, 132 | 504 × 76 | #FAFAF7 |
| health-icon | icon | 38, 157 | 26 × 26 | info · À propos |
| health-label | text | 78, 136 | 438 × 68 | Résumé de l’appareil · 26px / 600 |
| battery-card | block | 24, 220 | 246 × 116 | #FAFAF7 |
| battery-icon | icon | 36, 232 | 26 × 26 | battery · Batterie |
| battery-label | text | 69, 228 | 191 × 34 | Batterie · 20px / 600 |
| battery-value | text | 36, 263 | 222 × 46 | 84% · 37px / 700 |
| flash-card | block | 282, 220 | 246 × 116 | #FAFAF7 |
| flash-icon | icon | 294, 232 | 26 × 26 | storage · Stockage |
| flash-label | text | 327, 228 | 191 × 34 | Flash · 20px / 600 |
| flash-value | text | 294, 263 | 222 × 46 | 92.4% · 37px / 700 |
| ram-card | block | 24, 348 | 246 × 116 | #FAFAF7 |
| ram-icon | icon | 36, 360 | 26 × 26 | memory · Mémoire |
| ram-label | text | 69, 356 | 191 × 34 | RAM libre · 20px / 600 |
| ram-value | text | 36, 391 | 222 × 46 | 157 Kio · 37px / 700 |
| psram-card | block | 282, 348 | 246 × 116 | #FAFAF7 |
| psram-icon | icon | 294, 360 | 26 × 26 | memory · Mémoire |
| psram-label | text | 327, 356 | 191 × 34 | PSRAM · 20px / 600 |
| psram-value | text | 294, 391 | 222 × 46 | 4.2 Mio · 37px / 700 |
| vcom-icon | icon | 28, 501 | 26 × 26 | check · Validé |
| vcom-title | text | 70, 481 | 330 × 66 | VCOM · 26px / 700 |
| vcom-value | text | 400, 481 | 128 × 66 | 3 / 3 · 22px / 600 |
| vcom-rule | block | 24, 550 | 504 × 2 | #B8B8B8 |
| sync-icon | icon | 28, 581 | 26 × 26 | sync · Synchroniser |
| sync-title | text | 70, 561 | 330 × 66 | BookOrbit · 26px / 700 |
| sync-value | text | 400, 561 | 128 × 66 | À jour · 22px / 600 |
| sync-rule | block | 24, 630 | 504 × 2 | #B8B8B8 |
| export-bg | block | 24, 668 | 246 × 76 | #202020 |
| export-icon | icon | 38, 693 | 26 × 26 | export · Exporter |
| export-label | text | 72, 672 | 188 × 68 | Exporter · 23px / 600 |
| benchmarks-bg | block | 282, 668 | 246 × 76 | #FAFAF7 |
| benchmarks-icon | icon | 296, 693 | 26 × 26 | benchmark · Banc d’essai |
| benchmarks-label | text | 330, 672 | 188 × 68 | Tests · 23px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 24, 48, 76, 76 | Return to previous screen and focus |
| 2 | diagnostic-details | 24, 132, 504, 76 | Open existing detailed diagnostics |
| 3 | export | 24, 668, 246, 76 | Export actual diagnostic report |
| 4 | benchmarks | 282, 668, 246, 76 | Open existing benchmark controls |

### METALIO / EN

[Visual](../visual-mockups/metalio/en/08-diagnostics.svg) · [Exact JSON geometry](../technical-layouts/metalio/en/08-diagnostics.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Battery |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| header-back-icon | icon | 53, 89 | 33 × 32 | back · Back |
| screen-title | text | 129, 64 | 525 × 69 | Diagnostics · 50px / 700 |
| health-card | block | 30, 164 | 624 × 94 | #FAFAF7 |
| health-icon | icon | 47, 195 | 32 × 32 | info · About |
| health-label | text | 97, 169 | 542 × 84 | Device summary · 32px / 600 |
| battery-card | block | 30, 273 | 305 × 143 | #FAFAF7 |
| battery-icon | icon | 45, 287 | 32 × 33 | battery · Battery |
| battery-label | text | 86, 283 | 236 × 42 | Battery · 25px / 600 |
| battery-value | text | 45, 326 | 275 × 57 | 84% · 46px / 700 |
| flash-card | block | 349, 273 | 305 × 143 | #FAFAF7 |
| flash-icon | icon | 364, 287 | 33 × 33 | storage · Storage |
| flash-label | text | 405, 283 | 237 × 42 | Flash · 25px / 600 |
| flash-value | text | 364, 326 | 275 × 57 | 92.4% · 46px / 700 |
| ram-card | block | 30, 431 | 305 × 144 | #FAFAF7 |
| ram-icon | icon | 45, 446 | 32 × 32 | memory · Memory |
| ram-label | text | 86, 441 | 236 × 42 | Free RAM · 25px / 600 |
| ram-value | text | 45, 485 | 275 × 57 | 157 Kio · 46px / 700 |
| psram-card | block | 349, 431 | 305 × 144 | #FAFAF7 |
| psram-icon | icon | 364, 446 | 33 × 32 | memory · Memory |
| psram-label | text | 405, 441 | 237 × 42 | PSRAM · 25px / 600 |
| psram-value | text | 364, 485 | 275 × 57 | 4.2 Mio · 46px / 700 |
| vcom-icon | icon | 35, 621 | 32 × 32 | check · Check |
| vcom-title | text | 87, 596 | 409 × 82 | VCOM · 32px / 700 |
| vcom-value | text | 496, 596 | 158 × 82 | 3 / 3 · 27px / 600 |
| vcom-rule | block | 30, 682 | 624 × 2 | #B8B8B8 |
| sync-icon | icon | 35, 720 | 32 × 32 | sync · Synchronize |
| sync-title | text | 87, 695 | 409 × 82 | BookOrbit · 32px / 700 |
| sync-value | text | 496, 695 | 158 × 82 | Up to date · 27px / 600 |
| sync-rule | block | 30, 781 | 624 × 2 | #B8B8B8 |
| export-bg | block | 30, 1092 | 305 × 94 | #202020 |
| export-icon | icon | 47, 1123 | 32 × 32 | export · Export report |
| export-label | text | 89, 1097 | 233 × 84 | Export · 29px / 600 |
| benchmarks-bg | block | 349, 1092 | 305 × 94 | #FAFAF7 |
| benchmarks-icon | icon | 367, 1123 | 32 × 32 | benchmark · Benchmark |
| benchmarks-label | text | 409, 1097 | 233 × 84 | Tests · 29px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 30, 59, 94, 95 | Return to previous screen and focus |
| 2 | diagnostic-details | 30, 164, 624, 94 | Open existing detailed diagnostics |
| 3 | export | 30, 1092, 305, 94 | Export actual diagnostic report |
| 4 | benchmarks | 349, 1092, 305, 94 | Open existing benchmark controls |

### METALIO / FR

[Visual](../visual-mockups/metalio/fr/08-diagnostics.svg) · [Exact JSON geometry](../technical-layouts/metalio/fr/08-diagnostics.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Batterie |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| header-back-icon | icon | 53, 89 | 33 × 32 | back · Retour |
| screen-title | text | 129, 64 | 525 × 69 | Diagnostics · 50px / 700 |
| health-card | block | 30, 164 | 624 × 94 | #FAFAF7 |
| health-icon | icon | 47, 195 | 32 × 32 | info · À propos |
| health-label | text | 97, 169 | 542 × 84 | Résumé de l’appareil · 32px / 600 |
| battery-card | block | 30, 273 | 305 × 143 | #FAFAF7 |
| battery-icon | icon | 45, 287 | 32 × 33 | battery · Batterie |
| battery-label | text | 86, 283 | 236 × 42 | Batterie · 25px / 600 |
| battery-value | text | 45, 326 | 275 × 57 | 84% · 46px / 700 |
| flash-card | block | 349, 273 | 305 × 143 | #FAFAF7 |
| flash-icon | icon | 364, 287 | 33 × 33 | storage · Stockage |
| flash-label | text | 405, 283 | 237 × 42 | Flash · 25px / 600 |
| flash-value | text | 364, 326 | 275 × 57 | 92.4% · 46px / 700 |
| ram-card | block | 30, 431 | 305 × 144 | #FAFAF7 |
| ram-icon | icon | 45, 446 | 32 × 32 | memory · Mémoire |
| ram-label | text | 86, 441 | 236 × 42 | RAM libre · 25px / 600 |
| ram-value | text | 45, 485 | 275 × 57 | 157 Kio · 46px / 700 |
| psram-card | block | 349, 431 | 305 × 144 | #FAFAF7 |
| psram-icon | icon | 364, 446 | 33 × 32 | memory · Mémoire |
| psram-label | text | 405, 441 | 237 × 42 | PSRAM · 25px / 600 |
| psram-value | text | 364, 485 | 275 × 57 | 4.2 Mio · 46px / 700 |
| vcom-icon | icon | 35, 621 | 32 × 32 | check · Validé |
| vcom-title | text | 87, 596 | 409 × 82 | VCOM · 32px / 700 |
| vcom-value | text | 496, 596 | 158 × 82 | 3 / 3 · 27px / 600 |
| vcom-rule | block | 30, 682 | 624 × 2 | #B8B8B8 |
| sync-icon | icon | 35, 720 | 32 × 32 | sync · Synchroniser |
| sync-title | text | 87, 695 | 409 × 82 | BookOrbit · 32px / 700 |
| sync-value | text | 496, 695 | 158 × 82 | À jour · 27px / 600 |
| sync-rule | block | 30, 781 | 624 × 2 | #B8B8B8 |
| export-bg | block | 30, 1092 | 305 × 94 | #202020 |
| export-icon | icon | 47, 1123 | 32 × 32 | export · Exporter |
| export-label | text | 89, 1097 | 233 × 84 | Exporter · 29px / 600 |
| benchmarks-bg | block | 349, 1092 | 305 × 94 | #FAFAF7 |
| benchmarks-icon | icon | 367, 1123 | 32 × 32 | benchmark · Banc d’essai |
| benchmarks-label | text | 409, 1097 | 233 × 84 | Tests · 29px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 30, 59, 94, 95 | Return to previous screen and focus |
| 2 | diagnostic-details | 30, 164, 624, 94 | Open existing detailed diagnostics |
| 3 | export | 30, 1092, 305, 94 | Export actual diagnostic report |
| 4 | benchmarks | 349, 1092, 305, 94 | Open existing benchmark controls |


## Acceptance

Compare exact device and language fixtures against R3, then check large UI scale, long text, normal/empty/error states, touch and physical controls. Use current data and existing capabilities; no runtime SVG renderer or new framebuffer. Report cumulative flash, RAM/PSRAM, render and refresh deltas, preserve OTA margin. Simulator is not hardware proof. Any significant deviation requires explicit justification and approval. See [acceptance](../visual-acceptance.md).
