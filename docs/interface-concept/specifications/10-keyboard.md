# Search / Recherche — R3

**Status:** approved visual direction, vector reference, implementation and physical validation pending. Mockups contain fictional test data. English and French only. Actual feature availability gates actions.

## Design and behavior

Existing EN/FR keyboard semantics, accent and alternate layouts. Keyboard-only exception to 76-unit minimum: ten keys share ~5mm physical width. Backspace, space and confirm explicit. Physical navigation remains reachable. Text cursor and long input scroll.

## States and constraints

Empty input validation; long text scroll; password mask and no logging; alternate accent/symbol pages; large scale may paginate.

No additional state artwork in this revision; state behavior above remains mandatory.

## Exact placement and hit map

Every native rectangle below is derived from the corresponding visual source and recorded in JSON; coordinates are top-left, pixels, right/bottom exclusive. Text sizes are target em sizes, not measured glyph heights. Baselines, alignment, fill, corner radii and icon IDs are in JSON. The renderer must use actual font metrics, wrap or paginate instead of clipping; no unapproved aesthetic simplification. Focus order is the listed logical order, and physical mappings must follow existing device capabilities. All normal targets ≥76 reference units except the explicit compact keyboard. Parent blocks and text/icon rectangles are not additional touch actions.

### A4 / EN

[Visual](../visual-mockups/a4/en/10-keyboard.svg) · [Exact JSON geometry](../technical-layouts/a4/en/10-keyboard.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Battery |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| header-back-icon | icon | 43, 72 | 26 × 26 | back · Back |
| screen-title | text | 104, 52 | 424 × 55 | Search · 40px / 700 |
| input-field | block | 24, 132 | 504 × 80 | #FAFAF7 |
| input-value | text | 38, 138 | 476 × 66 | Typography\| · 30px / 600 |
| input-help | text | 24, 224 | 504 × 54 | Enter a title or author · 23px / 400 |
| key-bg-0-0 | block | 26, 428 | 46 × 70 | #FAFAF7 |
| key-label-0-0 | text | 27, 430 | 44 × 66 | Q · 26px / 600 |
| key-bg-0-1 | block | 76, 428 | 47 × 70 | #FAFAF7 |
| key-label-0-1 | text | 77, 430 | 45 × 66 | W · 26px / 600 |
| key-bg-0-2 | block | 127, 428 | 46 × 70 | #FAFAF7 |
| key-label-0-2 | text | 128, 430 | 44 × 66 | E · 26px / 600 |
| key-bg-0-3 | block | 177, 428 | 47 × 70 | #FAFAF7 |
| key-label-0-3 | text | 178, 430 | 45 × 66 | R · 26px / 600 |
| key-bg-0-4 | block | 228, 428 | 46 × 70 | #FAFAF7 |
| key-label-0-4 | text | 229, 430 | 44 × 66 | T · 26px / 600 |
| key-bg-0-5 | block | 278, 428 | 46 × 70 | #FAFAF7 |
| key-label-0-5 | text | 279, 430 | 44 × 66 | Y · 26px / 600 |
| key-bg-0-6 | block | 328, 428 | 47 × 70 | #FAFAF7 |
| key-label-0-6 | text | 329, 430 | 45 × 66 | U · 26px / 600 |
| key-bg-0-7 | block | 379, 428 | 46 × 70 | #FAFAF7 |
| key-label-0-7 | text | 380, 430 | 44 × 66 | I · 26px / 600 |
| key-bg-0-8 | block | 429, 428 | 47 × 70 | #FAFAF7 |
| key-label-0-8 | text | 430, 430 | 45 × 66 | O · 26px / 600 |
| key-bg-0-9 | block | 480, 428 | 46 × 70 | #FAFAF7 |
| key-label-0-9 | text | 481, 430 | 44 × 66 | P · 26px / 600 |
| key-bg-1-0 | block | 26, 504 | 52 × 70 | #FAFAF7 |
| key-label-1-0 | text | 27, 506 | 50 × 66 | A · 26px / 600 |
| key-bg-1-1 | block | 82, 504 | 52 × 70 | #FAFAF7 |
| key-label-1-1 | text | 83, 506 | 50 × 66 | S · 26px / 600 |
| key-bg-1-2 | block | 138, 504 | 52 × 70 | #FAFAF7 |
| key-label-1-2 | text | 139, 506 | 50 × 66 | D · 26px / 600 |
| key-bg-1-3 | block | 194, 504 | 52 × 70 | #FAFAF7 |
| key-label-1-3 | text | 195, 506 | 50 × 66 | F · 26px / 600 |
| key-bg-1-4 | block | 250, 504 | 52 × 70 | #FAFAF7 |
| key-label-1-4 | text | 251, 506 | 50 × 66 | G · 26px / 600 |
| key-bg-1-5 | block | 306, 504 | 52 × 70 | #FAFAF7 |
| key-label-1-5 | text | 307, 506 | 50 × 66 | H · 26px / 600 |
| key-bg-1-6 | block | 362, 504 | 52 × 70 | #FAFAF7 |
| key-label-1-6 | text | 363, 506 | 50 × 66 | J · 26px / 600 |
| key-bg-1-7 | block | 418, 504 | 52 × 70 | #FAFAF7 |
| key-label-1-7 | text | 419, 506 | 50 × 66 | K · 26px / 600 |
| key-bg-1-8 | block | 474, 504 | 52 × 70 | #FAFAF7 |
| key-label-1-8 | text | 475, 506 | 50 × 66 | L · 26px / 600 |
| key-bg-2-0 | block | 26, 580 | 68 × 70 | #FAFAF7 |
| key-label-2-0 | text | 27, 582 | 66 × 66 | Z · 26px / 600 |
| key-bg-2-1 | block | 98, 580 | 68 × 70 | #FAFAF7 |
| key-label-2-1 | text | 99, 582 | 66 × 66 | X · 26px / 600 |
| key-bg-2-2 | block | 170, 580 | 68 × 70 | #FAFAF7 |
| key-label-2-2 | text | 171, 582 | 66 × 66 | C · 26px / 600 |
| key-bg-2-3 | block | 242, 580 | 68 × 70 | #FAFAF7 |
| key-label-2-3 | text | 243, 582 | 66 × 66 | V · 26px / 600 |
| key-bg-2-4 | block | 314, 580 | 68 × 70 | #FAFAF7 |
| key-label-2-4 | text | 315, 582 | 66 × 66 | B · 26px / 600 |
| key-bg-2-5 | block | 386, 580 | 68 × 70 | #FAFAF7 |
| key-label-2-5 | text | 387, 582 | 66 × 66 | N · 26px / 600 |
| key-bg-2-6 | block | 458, 580 | 68 × 70 | #FAFAF7 |
| key-label-2-6 | text | 459, 582 | 66 × 66 | M · 26px / 600 |
| symbols-bg | block | 24, 662 | 100 × 76 | #FAFAF7 |
| symbols-label | text | 32, 666 | 84 × 68 | 123 · 23px / 600 |
| space-bg | block | 132, 662 | 176 × 76 | #FAFAF7 |
| space-label | text | 140, 666 | 160 × 68 | Space · 23px / 600 |
| backspace-bg | block | 316, 662 | 92 × 76 | #FAFAF7 |
| backspace-icon | icon | 349, 687 | 26 × 26 | backspace · Backspace |
| enter-bg | block | 416, 662 | 112 × 76 | #202020 |
| enter-label | text | 424, 666 | 96 × 68 | Done · 23px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 24, 48, 76, 76 | Return to previous screen and focus |
| 2 | key-0-0 | 24, 428, 50, 76 | Insert character Q; exception: Keyboard compact keys; actual accuracy must be tested |
| 3 | key-0-1 | 74, 428, 51, 76 | Insert character W; exception: Keyboard compact keys; actual accuracy must be tested |
| 4 | key-0-2 | 125, 428, 50, 76 | Insert character E; exception: Keyboard compact keys; actual accuracy must be tested |
| 5 | key-0-3 | 175, 428, 51, 76 | Insert character R; exception: Keyboard compact keys; actual accuracy must be tested |
| 6 | key-0-4 | 226, 428, 50, 76 | Insert character T; exception: Keyboard compact keys; actual accuracy must be tested |
| 7 | key-0-5 | 276, 428, 50, 76 | Insert character Y; exception: Keyboard compact keys; actual accuracy must be tested |
| 8 | key-0-6 | 326, 428, 51, 76 | Insert character U; exception: Keyboard compact keys; actual accuracy must be tested |
| 9 | key-0-7 | 377, 428, 50, 76 | Insert character I; exception: Keyboard compact keys; actual accuracy must be tested |
| 10 | key-0-8 | 427, 428, 51, 76 | Insert character O; exception: Keyboard compact keys; actual accuracy must be tested |
| 11 | key-0-9 | 478, 428, 50, 76 | Insert character P; exception: Keyboard compact keys; actual accuracy must be tested |
| 12 | key-1-0 | 24, 504, 56, 76 | Insert character A; exception: Keyboard compact keys; actual accuracy must be tested |
| 13 | key-1-1 | 80, 504, 56, 76 | Insert character S; exception: Keyboard compact keys; actual accuracy must be tested |
| 14 | key-1-2 | 136, 504, 56, 76 | Insert character D; exception: Keyboard compact keys; actual accuracy must be tested |
| 15 | key-1-3 | 192, 504, 56, 76 | Insert character F; exception: Keyboard compact keys; actual accuracy must be tested |
| 16 | key-1-4 | 248, 504, 56, 76 | Insert character G; exception: Keyboard compact keys; actual accuracy must be tested |
| 17 | key-1-5 | 304, 504, 56, 76 | Insert character H; exception: Keyboard compact keys; actual accuracy must be tested |
| 18 | key-1-6 | 360, 504, 56, 76 | Insert character J; exception: Keyboard compact keys; actual accuracy must be tested |
| 19 | key-1-7 | 416, 504, 56, 76 | Insert character K; exception: Keyboard compact keys; actual accuracy must be tested |
| 20 | key-1-8 | 472, 504, 56, 76 | Insert character L; exception: Keyboard compact keys; actual accuracy must be tested |
| 21 | key-2-0 | 24, 580, 72, 76 | Insert character Z; exception: Keyboard compact keys; actual accuracy must be tested |
| 22 | key-2-1 | 96, 580, 72, 76 | Insert character X; exception: Keyboard compact keys; actual accuracy must be tested |
| 23 | key-2-2 | 168, 580, 72, 76 | Insert character C; exception: Keyboard compact keys; actual accuracy must be tested |
| 24 | key-2-3 | 240, 580, 72, 76 | Insert character V; exception: Keyboard compact keys; actual accuracy must be tested |
| 25 | key-2-4 | 312, 580, 72, 76 | Insert character B; exception: Keyboard compact keys; actual accuracy must be tested |
| 26 | key-2-5 | 384, 580, 72, 76 | Insert character N; exception: Keyboard compact keys; actual accuracy must be tested |
| 27 | key-2-6 | 456, 580, 72, 76 | Insert character M; exception: Keyboard compact keys; actual accuracy must be tested |
| 28 | symbols | 24, 662, 100, 76 | Switch to symbols or accents |
| 29 | space | 132, 662, 176, 76 | Insert space |
| 30 | backspace | 316, 662, 92, 76 | Delete previous character |
| 31 | enter | 416, 662, 112, 76 | Submit valid input |

### A4 / FR

[Visual](../visual-mockups/a4/fr/10-keyboard.svg) · [Exact JSON geometry](../technical-layouts/a4/fr/10-keyboard.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Batterie |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| header-back-icon | icon | 43, 72 | 26 × 26 | back · Retour |
| screen-title | text | 104, 52 | 424 × 55 | Recherche · 40px / 700 |
| input-field | block | 24, 132 | 504 × 80 | #FAFAF7 |
| input-value | text | 38, 138 | 476 × 66 | Projet\| · 30px / 600 |
| input-help | text | 24, 224 | 504 × 54 | Saisir un titre ou un auteur · 23px / 400 |
| key-bg-0-0 | block | 26, 428 | 46 × 70 | #FAFAF7 |
| key-label-0-0 | text | 27, 430 | 44 × 66 | A · 26px / 600 |
| key-bg-0-1 | block | 76, 428 | 47 × 70 | #FAFAF7 |
| key-label-0-1 | text | 77, 430 | 45 × 66 | Z · 26px / 600 |
| key-bg-0-2 | block | 127, 428 | 46 × 70 | #FAFAF7 |
| key-label-0-2 | text | 128, 430 | 44 × 66 | E · 26px / 600 |
| key-bg-0-3 | block | 177, 428 | 47 × 70 | #FAFAF7 |
| key-label-0-3 | text | 178, 430 | 45 × 66 | R · 26px / 600 |
| key-bg-0-4 | block | 228, 428 | 46 × 70 | #FAFAF7 |
| key-label-0-4 | text | 229, 430 | 44 × 66 | T · 26px / 600 |
| key-bg-0-5 | block | 278, 428 | 46 × 70 | #FAFAF7 |
| key-label-0-5 | text | 279, 430 | 44 × 66 | Y · 26px / 600 |
| key-bg-0-6 | block | 328, 428 | 47 × 70 | #FAFAF7 |
| key-label-0-6 | text | 329, 430 | 45 × 66 | U · 26px / 600 |
| key-bg-0-7 | block | 379, 428 | 46 × 70 | #FAFAF7 |
| key-label-0-7 | text | 380, 430 | 44 × 66 | I · 26px / 600 |
| key-bg-0-8 | block | 429, 428 | 47 × 70 | #FAFAF7 |
| key-label-0-8 | text | 430, 430 | 45 × 66 | O · 26px / 600 |
| key-bg-0-9 | block | 480, 428 | 46 × 70 | #FAFAF7 |
| key-label-0-9 | text | 481, 430 | 44 × 66 | P · 26px / 600 |
| key-bg-1-0 | block | 26, 504 | 46 × 70 | #FAFAF7 |
| key-label-1-0 | text | 27, 506 | 44 × 66 | Q · 26px / 600 |
| key-bg-1-1 | block | 76, 504 | 47 × 70 | #FAFAF7 |
| key-label-1-1 | text | 77, 506 | 45 × 66 | S · 26px / 600 |
| key-bg-1-2 | block | 127, 504 | 46 × 70 | #FAFAF7 |
| key-label-1-2 | text | 128, 506 | 44 × 66 | D · 26px / 600 |
| key-bg-1-3 | block | 177, 504 | 47 × 70 | #FAFAF7 |
| key-label-1-3 | text | 178, 506 | 45 × 66 | F · 26px / 600 |
| key-bg-1-4 | block | 228, 504 | 46 × 70 | #FAFAF7 |
| key-label-1-4 | text | 229, 506 | 44 × 66 | G · 26px / 600 |
| key-bg-1-5 | block | 278, 504 | 46 × 70 | #FAFAF7 |
| key-label-1-5 | text | 279, 506 | 44 × 66 | H · 26px / 600 |
| key-bg-1-6 | block | 328, 504 | 47 × 70 | #FAFAF7 |
| key-label-1-6 | text | 329, 506 | 45 × 66 | J · 26px / 600 |
| key-bg-1-7 | block | 379, 504 | 46 × 70 | #FAFAF7 |
| key-label-1-7 | text | 380, 506 | 44 × 66 | K · 26px / 600 |
| key-bg-1-8 | block | 429, 504 | 47 × 70 | #FAFAF7 |
| key-label-1-8 | text | 430, 506 | 45 × 66 | L · 26px / 600 |
| key-bg-1-9 | block | 480, 504 | 46 × 70 | #FAFAF7 |
| key-label-1-9 | text | 481, 506 | 44 × 66 | M · 26px / 600 |
| key-bg-2-0 | block | 26, 580 | 80 × 70 | #FAFAF7 |
| key-label-2-0 | text | 27, 582 | 78 × 66 | W · 26px / 600 |
| key-bg-2-1 | block | 110, 580 | 80 × 70 | #FAFAF7 |
| key-label-2-1 | text | 111, 582 | 78 × 66 | X · 26px / 600 |
| key-bg-2-2 | block | 194, 580 | 80 × 70 | #FAFAF7 |
| key-label-2-2 | text | 195, 582 | 78 × 66 | C · 26px / 600 |
| key-bg-2-3 | block | 278, 580 | 80 × 70 | #FAFAF7 |
| key-label-2-3 | text | 279, 582 | 78 × 66 | V · 26px / 600 |
| key-bg-2-4 | block | 362, 580 | 80 × 70 | #FAFAF7 |
| key-label-2-4 | text | 363, 582 | 78 × 66 | B · 26px / 600 |
| key-bg-2-5 | block | 446, 580 | 80 × 70 | #FAFAF7 |
| key-label-2-5 | text | 447, 582 | 78 × 66 | N · 26px / 600 |
| symbols-bg | block | 24, 662 | 100 × 76 | #FAFAF7 |
| symbols-label | text | 32, 666 | 84 × 68 | 123 / é · 23px / 600 |
| space-bg | block | 132, 662 | 176 × 76 | #FAFAF7 |
| space-label | text | 140, 666 | 160 × 68 | Espace · 23px / 600 |
| backspace-bg | block | 316, 662 | 92 × 76 | #FAFAF7 |
| backspace-icon | icon | 349, 687 | 26 × 26 | backspace · Effacer |
| enter-bg | block | 416, 662 | 112 × 76 | #202020 |
| enter-label | text | 424, 666 | 96 × 68 | Valider · 23px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 24, 48, 76, 76 | Return to previous screen and focus |
| 2 | key-0-0 | 24, 428, 50, 76 | Insert character A; exception: Keyboard compact keys; actual accuracy must be tested |
| 3 | key-0-1 | 74, 428, 51, 76 | Insert character Z; exception: Keyboard compact keys; actual accuracy must be tested |
| 4 | key-0-2 | 125, 428, 50, 76 | Insert character E; exception: Keyboard compact keys; actual accuracy must be tested |
| 5 | key-0-3 | 175, 428, 51, 76 | Insert character R; exception: Keyboard compact keys; actual accuracy must be tested |
| 6 | key-0-4 | 226, 428, 50, 76 | Insert character T; exception: Keyboard compact keys; actual accuracy must be tested |
| 7 | key-0-5 | 276, 428, 50, 76 | Insert character Y; exception: Keyboard compact keys; actual accuracy must be tested |
| 8 | key-0-6 | 326, 428, 51, 76 | Insert character U; exception: Keyboard compact keys; actual accuracy must be tested |
| 9 | key-0-7 | 377, 428, 50, 76 | Insert character I; exception: Keyboard compact keys; actual accuracy must be tested |
| 10 | key-0-8 | 427, 428, 51, 76 | Insert character O; exception: Keyboard compact keys; actual accuracy must be tested |
| 11 | key-0-9 | 478, 428, 50, 76 | Insert character P; exception: Keyboard compact keys; actual accuracy must be tested |
| 12 | key-1-0 | 24, 504, 50, 76 | Insert character Q; exception: Keyboard compact keys; actual accuracy must be tested |
| 13 | key-1-1 | 74, 504, 51, 76 | Insert character S; exception: Keyboard compact keys; actual accuracy must be tested |
| 14 | key-1-2 | 125, 504, 50, 76 | Insert character D; exception: Keyboard compact keys; actual accuracy must be tested |
| 15 | key-1-3 | 175, 504, 51, 76 | Insert character F; exception: Keyboard compact keys; actual accuracy must be tested |
| 16 | key-1-4 | 226, 504, 50, 76 | Insert character G; exception: Keyboard compact keys; actual accuracy must be tested |
| 17 | key-1-5 | 276, 504, 50, 76 | Insert character H; exception: Keyboard compact keys; actual accuracy must be tested |
| 18 | key-1-6 | 326, 504, 51, 76 | Insert character J; exception: Keyboard compact keys; actual accuracy must be tested |
| 19 | key-1-7 | 377, 504, 50, 76 | Insert character K; exception: Keyboard compact keys; actual accuracy must be tested |
| 20 | key-1-8 | 427, 504, 51, 76 | Insert character L; exception: Keyboard compact keys; actual accuracy must be tested |
| 21 | key-1-9 | 478, 504, 50, 76 | Insert character M; exception: Keyboard compact keys; actual accuracy must be tested |
| 22 | key-2-0 | 24, 580, 84, 76 | Insert character W; exception: Keyboard compact keys; actual accuracy must be tested |
| 23 | key-2-1 | 108, 580, 84, 76 | Insert character X; exception: Keyboard compact keys; actual accuracy must be tested |
| 24 | key-2-2 | 192, 580, 84, 76 | Insert character C; exception: Keyboard compact keys; actual accuracy must be tested |
| 25 | key-2-3 | 276, 580, 84, 76 | Insert character V; exception: Keyboard compact keys; actual accuracy must be tested |
| 26 | key-2-4 | 360, 580, 84, 76 | Insert character B; exception: Keyboard compact keys; actual accuracy must be tested |
| 27 | key-2-5 | 444, 580, 84, 76 | Insert character N; exception: Keyboard compact keys; actual accuracy must be tested |
| 28 | symbols | 24, 662, 100, 76 | Switch to symbols or accents |
| 29 | space | 132, 662, 176, 76 | Insert space |
| 30 | backspace | 316, 662, 92, 76 | Delete previous character |
| 31 | enter | 416, 662, 112, 76 | Submit valid input |

### METALIO / EN

[Visual](../visual-mockups/metalio/en/10-keyboard.svg) · [Exact JSON geometry](../technical-layouts/metalio/en/10-keyboard.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Battery |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| header-back-icon | icon | 53, 89 | 33 × 32 | back · Back |
| screen-title | text | 129, 64 | 525 × 69 | Search · 50px / 700 |
| input-field | block | 30, 164 | 624 × 99 | #FAFAF7 |
| input-value | text | 47, 171 | 590 × 82 | Typography\| · 37px / 600 |
| input-help | text | 30, 278 | 624 × 66 | Enter a title or author · 29px / 400 |
| key-bg-0-0 | block | 32, 795 | 58 × 86 | #FAFAF7 |
| key-label-0-0 | text | 33, 797 | 55 × 82 | Q · 32px / 600 |
| key-bg-0-1 | block | 95, 795 | 57 × 86 | #FAFAF7 |
| key-label-0-1 | text | 96, 797 | 55 × 82 | W · 32px / 600 |
| key-bg-0-2 | block | 157, 795 | 58 × 86 | #FAFAF7 |
| key-label-0-2 | text | 158, 797 | 55 × 82 | E · 32px / 600 |
| key-bg-0-3 | block | 220, 795 | 57 × 86 | #FAFAF7 |
| key-label-0-3 | text | 221, 797 | 55 × 82 | R · 32px / 600 |
| key-bg-0-4 | block | 282, 795 | 58 × 86 | #FAFAF7 |
| key-label-0-4 | text | 283, 797 | 55 × 82 | T · 32px / 600 |
| key-bg-0-5 | block | 344, 795 | 58 × 86 | #FAFAF7 |
| key-label-0-5 | text | 346, 797 | 55 × 82 | Y · 32px / 600 |
| key-bg-0-6 | block | 407, 795 | 57 × 86 | #FAFAF7 |
| key-label-0-6 | text | 408, 797 | 55 × 82 | U · 32px / 600 |
| key-bg-0-7 | block | 469, 795 | 58 × 86 | #FAFAF7 |
| key-label-0-7 | text | 471, 797 | 55 × 82 | I · 32px / 600 |
| key-bg-0-8 | block | 532, 795 | 57 × 86 | #FAFAF7 |
| key-label-0-8 | text | 533, 797 | 55 × 82 | O · 32px / 600 |
| key-bg-0-9 | block | 594, 795 | 58 × 86 | #FAFAF7 |
| key-label-0-9 | text | 596, 797 | 55 × 82 | P · 32px / 600 |
| key-bg-1-0 | block | 32, 889 | 65 × 87 | #FAFAF7 |
| key-label-1-0 | text | 33, 891 | 62 × 82 | A · 32px / 600 |
| key-bg-1-1 | block | 102, 889 | 64 × 87 | #FAFAF7 |
| key-label-1-1 | text | 103, 891 | 62 × 82 | S · 32px / 600 |
| key-bg-1-2 | block | 171, 889 | 64 × 87 | #FAFAF7 |
| key-label-1-2 | text | 172, 891 | 62 × 82 | D · 32px / 600 |
| key-bg-1-3 | block | 240, 889 | 65 × 87 | #FAFAF7 |
| key-label-1-3 | text | 242, 891 | 62 × 82 | F · 32px / 600 |
| key-bg-1-4 | block | 310, 889 | 64 × 87 | #FAFAF7 |
| key-label-1-4 | text | 311, 891 | 62 × 82 | G · 32px / 600 |
| key-bg-1-5 | block | 379, 889 | 65 × 87 | #FAFAF7 |
| key-label-1-5 | text | 380, 891 | 62 × 82 | H · 32px / 600 |
| key-bg-1-6 | block | 449, 889 | 64 × 87 | #FAFAF7 |
| key-label-1-6 | text | 450, 891 | 62 × 82 | J · 32px / 600 |
| key-bg-1-7 | block | 518, 889 | 64 × 87 | #FAFAF7 |
| key-label-1-7 | text | 519, 891 | 62 × 82 | K · 32px / 600 |
| key-bg-1-8 | block | 587, 889 | 65 × 87 | #FAFAF7 |
| key-label-1-8 | text | 589, 891 | 62 × 82 | L · 32px / 600 |
| key-bg-2-0 | block | 32, 983 | 84 × 87 | #FAFAF7 |
| key-label-2-0 | text | 33, 986 | 82 × 81 | Z · 32px / 600 |
| key-bg-2-1 | block | 121, 983 | 85 × 87 | #FAFAF7 |
| key-label-2-1 | text | 123, 986 | 81 × 81 | X · 32px / 600 |
| key-bg-2-2 | block | 211, 983 | 84 × 87 | #FAFAF7 |
| key-label-2-2 | text | 212, 986 | 82 × 81 | C · 32px / 600 |
| key-bg-2-3 | block | 300, 983 | 84 × 87 | #FAFAF7 |
| key-label-2-3 | text | 301, 986 | 82 × 81 | V · 32px / 600 |
| key-bg-2-4 | block | 389, 983 | 84 × 87 | #FAFAF7 |
| key-label-2-4 | text | 390, 986 | 82 × 81 | B · 32px / 600 |
| key-bg-2-5 | block | 478, 983 | 85 × 87 | #FAFAF7 |
| key-label-2-5 | text | 480, 986 | 81 × 81 | N · 32px / 600 |
| key-bg-2-6 | block | 568, 983 | 84 × 87 | #FAFAF7 |
| key-label-2-6 | text | 569, 986 | 82 × 81 | M · 32px / 600 |
| symbols-bg | block | 30, 1085 | 124 × 94 | #FAFAF7 |
| symbols-label | text | 40, 1090 | 104 × 84 | 123 · 29px / 600 |
| space-bg | block | 164, 1085 | 218 × 94 | #FAFAF7 |
| space-label | text | 173, 1090 | 199 × 84 | Space · 29px / 600 |
| backspace-bg | block | 392, 1085 | 114 × 94 | #FAFAF7 |
| backspace-icon | icon | 432, 1116 | 33 × 32 | backspace · Backspace |
| enter-bg | block | 515, 1085 | 139 × 94 | #202020 |
| enter-label | text | 525, 1090 | 119 × 84 | Done · 29px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 30, 59, 94, 95 | Return to previous screen and focus |
| 2 | key-0-0 | 30, 795, 62, 94 | Insert character Q; exception: Keyboard compact keys; actual accuracy must be tested |
| 3 | key-0-1 | 92, 795, 63, 94 | Insert character W; exception: Keyboard compact keys; actual accuracy must be tested |
| 4 | key-0-2 | 155, 795, 62, 94 | Insert character E; exception: Keyboard compact keys; actual accuracy must be tested |
| 5 | key-0-3 | 217, 795, 63, 94 | Insert character R; exception: Keyboard compact keys; actual accuracy must be tested |
| 6 | key-0-4 | 280, 795, 62, 94 | Insert character T; exception: Keyboard compact keys; actual accuracy must be tested |
| 7 | key-0-5 | 342, 795, 62, 94 | Insert character Y; exception: Keyboard compact keys; actual accuracy must be tested |
| 8 | key-0-6 | 404, 795, 63, 94 | Insert character U; exception: Keyboard compact keys; actual accuracy must be tested |
| 9 | key-0-7 | 467, 795, 62, 94 | Insert character I; exception: Keyboard compact keys; actual accuracy must be tested |
| 10 | key-0-8 | 529, 795, 63, 94 | Insert character O; exception: Keyboard compact keys; actual accuracy must be tested |
| 11 | key-0-9 | 592, 795, 62, 94 | Insert character P; exception: Keyboard compact keys; actual accuracy must be tested |
| 12 | key-1-0 | 30, 889, 69, 94 | Insert character A; exception: Keyboard compact keys; actual accuracy must be tested |
| 13 | key-1-1 | 99, 889, 70, 94 | Insert character S; exception: Keyboard compact keys; actual accuracy must be tested |
| 14 | key-1-2 | 169, 889, 69, 94 | Insert character D; exception: Keyboard compact keys; actual accuracy must be tested |
| 15 | key-1-3 | 238, 889, 69, 94 | Insert character F; exception: Keyboard compact keys; actual accuracy must be tested |
| 16 | key-1-4 | 307, 889, 70, 94 | Insert character G; exception: Keyboard compact keys; actual accuracy must be tested |
| 17 | key-1-5 | 377, 889, 69, 94 | Insert character H; exception: Keyboard compact keys; actual accuracy must be tested |
| 18 | key-1-6 | 446, 889, 69, 94 | Insert character J; exception: Keyboard compact keys; actual accuracy must be tested |
| 19 | key-1-7 | 515, 889, 70, 94 | Insert character K; exception: Keyboard compact keys; actual accuracy must be tested |
| 20 | key-1-8 | 585, 889, 69, 94 | Insert character L; exception: Keyboard compact keys; actual accuracy must be tested |
| 21 | key-2-0 | 30, 983, 89, 94 | Insert character Z; exception: Keyboard compact keys; actual accuracy must be tested |
| 22 | key-2-1 | 119, 983, 89, 94 | Insert character X; exception: Keyboard compact keys; actual accuracy must be tested |
| 23 | key-2-2 | 208, 983, 89, 94 | Insert character C; exception: Keyboard compact keys; actual accuracy must be tested |
| 24 | key-2-3 | 297, 983, 90, 94 | Insert character V; exception: Keyboard compact keys; actual accuracy must be tested |
| 25 | key-2-4 | 387, 983, 89, 94 | Insert character B; exception: Keyboard compact keys; actual accuracy must be tested |
| 26 | key-2-5 | 476, 983, 89, 94 | Insert character N; exception: Keyboard compact keys; actual accuracy must be tested |
| 27 | key-2-6 | 565, 983, 89, 94 | Insert character M; exception: Keyboard compact keys; actual accuracy must be tested |
| 28 | symbols | 30, 1085, 124, 94 | Switch to symbols or accents |
| 29 | space | 164, 1085, 218, 94 | Insert space |
| 30 | backspace | 392, 1085, 114, 94 | Delete previous character |
| 31 | enter | 515, 1085, 139, 94 | Submit valid input |

### METALIO / FR

[Visual](../visual-mockups/metalio/fr/10-keyboard.svg) · [Exact JSON geometry](../technical-layouts/metalio/fr/10-keyboard.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Batterie |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| header-back-icon | icon | 53, 89 | 33 × 32 | back · Retour |
| screen-title | text | 129, 64 | 525 × 69 | Recherche · 50px / 700 |
| input-field | block | 30, 164 | 624 × 99 | #FAFAF7 |
| input-value | text | 47, 171 | 590 × 82 | Projet\| · 37px / 600 |
| input-help | text | 30, 278 | 624 × 66 | Saisir un titre ou un auteur · 29px / 400 |
| key-bg-0-0 | block | 32, 795 | 58 × 86 | #FAFAF7 |
| key-label-0-0 | text | 33, 797 | 55 × 82 | A · 32px / 600 |
| key-bg-0-1 | block | 95, 795 | 57 × 86 | #FAFAF7 |
| key-label-0-1 | text | 96, 797 | 55 × 82 | Z · 32px / 600 |
| key-bg-0-2 | block | 157, 795 | 58 × 86 | #FAFAF7 |
| key-label-0-2 | text | 158, 797 | 55 × 82 | E · 32px / 600 |
| key-bg-0-3 | block | 220, 795 | 57 × 86 | #FAFAF7 |
| key-label-0-3 | text | 221, 797 | 55 × 82 | R · 32px / 600 |
| key-bg-0-4 | block | 282, 795 | 58 × 86 | #FAFAF7 |
| key-label-0-4 | text | 283, 797 | 55 × 82 | T · 32px / 600 |
| key-bg-0-5 | block | 344, 795 | 58 × 86 | #FAFAF7 |
| key-label-0-5 | text | 346, 797 | 55 × 82 | Y · 32px / 600 |
| key-bg-0-6 | block | 407, 795 | 57 × 86 | #FAFAF7 |
| key-label-0-6 | text | 408, 797 | 55 × 82 | U · 32px / 600 |
| key-bg-0-7 | block | 469, 795 | 58 × 86 | #FAFAF7 |
| key-label-0-7 | text | 471, 797 | 55 × 82 | I · 32px / 600 |
| key-bg-0-8 | block | 532, 795 | 57 × 86 | #FAFAF7 |
| key-label-0-8 | text | 533, 797 | 55 × 82 | O · 32px / 600 |
| key-bg-0-9 | block | 594, 795 | 58 × 86 | #FAFAF7 |
| key-label-0-9 | text | 596, 797 | 55 × 82 | P · 32px / 600 |
| key-bg-1-0 | block | 32, 889 | 58 × 87 | #FAFAF7 |
| key-label-1-0 | text | 33, 891 | 55 × 82 | Q · 32px / 600 |
| key-bg-1-1 | block | 95, 889 | 57 × 87 | #FAFAF7 |
| key-label-1-1 | text | 96, 891 | 55 × 82 | S · 32px / 600 |
| key-bg-1-2 | block | 157, 889 | 58 × 87 | #FAFAF7 |
| key-label-1-2 | text | 158, 891 | 55 × 82 | D · 32px / 600 |
| key-bg-1-3 | block | 220, 889 | 57 × 87 | #FAFAF7 |
| key-label-1-3 | text | 221, 891 | 55 × 82 | F · 32px / 600 |
| key-bg-1-4 | block | 282, 889 | 58 × 87 | #FAFAF7 |
| key-label-1-4 | text | 283, 891 | 55 × 82 | G · 32px / 600 |
| key-bg-1-5 | block | 344, 889 | 58 × 87 | #FAFAF7 |
| key-label-1-5 | text | 346, 891 | 55 × 82 | H · 32px / 600 |
| key-bg-1-6 | block | 407, 889 | 57 × 87 | #FAFAF7 |
| key-label-1-6 | text | 408, 891 | 55 × 82 | J · 32px / 600 |
| key-bg-1-7 | block | 469, 889 | 58 × 87 | #FAFAF7 |
| key-label-1-7 | text | 471, 891 | 55 × 82 | K · 32px / 600 |
| key-bg-1-8 | block | 532, 889 | 57 × 87 | #FAFAF7 |
| key-label-1-8 | text | 533, 891 | 55 × 82 | L · 32px / 600 |
| key-bg-1-9 | block | 594, 889 | 58 × 87 | #FAFAF7 |
| key-label-1-9 | text | 596, 891 | 55 × 82 | M · 32px / 600 |
| key-bg-2-0 | block | 32, 983 | 99 × 87 | #FAFAF7 |
| key-label-2-0 | text | 33, 986 | 97 × 81 | W · 32px / 600 |
| key-bg-2-1 | block | 136, 983 | 99 × 87 | #FAFAF7 |
| key-label-2-1 | text | 138, 986 | 96 × 81 | X · 32px / 600 |
| key-bg-2-2 | block | 240, 983 | 100 × 87 | #FAFAF7 |
| key-label-2-2 | text | 242, 986 | 96 × 81 | C · 32px / 600 |
| key-bg-2-3 | block | 344, 983 | 100 × 87 | #FAFAF7 |
| key-label-2-3 | text | 346, 986 | 96 × 81 | V · 32px / 600 |
| key-bg-2-4 | block | 449, 983 | 99 × 87 | #FAFAF7 |
| key-label-2-4 | text | 450, 986 | 96 × 81 | B · 32px / 600 |
| key-bg-2-5 | block | 553, 983 | 99 × 87 | #FAFAF7 |
| key-label-2-5 | text | 554, 986 | 97 × 81 | N · 32px / 600 |
| symbols-bg | block | 30, 1085 | 124 × 94 | #FAFAF7 |
| symbols-label | text | 40, 1090 | 104 × 84 | 123 / é · 29px / 600 |
| space-bg | block | 164, 1085 | 218 × 94 | #FAFAF7 |
| space-label | text | 173, 1090 | 199 × 84 | Espace · 29px / 600 |
| backspace-bg | block | 392, 1085 | 114 × 94 | #FAFAF7 |
| backspace-icon | icon | 432, 1116 | 33 × 32 | backspace · Effacer |
| enter-bg | block | 515, 1085 | 139 × 94 | #202020 |
| enter-label | text | 525, 1090 | 119 × 84 | Valider · 29px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 30, 59, 94, 95 | Return to previous screen and focus |
| 2 | key-0-0 | 30, 795, 62, 94 | Insert character A; exception: Keyboard compact keys; actual accuracy must be tested |
| 3 | key-0-1 | 92, 795, 63, 94 | Insert character Z; exception: Keyboard compact keys; actual accuracy must be tested |
| 4 | key-0-2 | 155, 795, 62, 94 | Insert character E; exception: Keyboard compact keys; actual accuracy must be tested |
| 5 | key-0-3 | 217, 795, 63, 94 | Insert character R; exception: Keyboard compact keys; actual accuracy must be tested |
| 6 | key-0-4 | 280, 795, 62, 94 | Insert character T; exception: Keyboard compact keys; actual accuracy must be tested |
| 7 | key-0-5 | 342, 795, 62, 94 | Insert character Y; exception: Keyboard compact keys; actual accuracy must be tested |
| 8 | key-0-6 | 404, 795, 63, 94 | Insert character U; exception: Keyboard compact keys; actual accuracy must be tested |
| 9 | key-0-7 | 467, 795, 62, 94 | Insert character I; exception: Keyboard compact keys; actual accuracy must be tested |
| 10 | key-0-8 | 529, 795, 63, 94 | Insert character O; exception: Keyboard compact keys; actual accuracy must be tested |
| 11 | key-0-9 | 592, 795, 62, 94 | Insert character P; exception: Keyboard compact keys; actual accuracy must be tested |
| 12 | key-1-0 | 30, 889, 62, 94 | Insert character Q; exception: Keyboard compact keys; actual accuracy must be tested |
| 13 | key-1-1 | 92, 889, 63, 94 | Insert character S; exception: Keyboard compact keys; actual accuracy must be tested |
| 14 | key-1-2 | 155, 889, 62, 94 | Insert character D; exception: Keyboard compact keys; actual accuracy must be tested |
| 15 | key-1-3 | 217, 889, 63, 94 | Insert character F; exception: Keyboard compact keys; actual accuracy must be tested |
| 16 | key-1-4 | 280, 889, 62, 94 | Insert character G; exception: Keyboard compact keys; actual accuracy must be tested |
| 17 | key-1-5 | 342, 889, 62, 94 | Insert character H; exception: Keyboard compact keys; actual accuracy must be tested |
| 18 | key-1-6 | 404, 889, 63, 94 | Insert character J; exception: Keyboard compact keys; actual accuracy must be tested |
| 19 | key-1-7 | 467, 889, 62, 94 | Insert character K; exception: Keyboard compact keys; actual accuracy must be tested |
| 20 | key-1-8 | 529, 889, 63, 94 | Insert character L; exception: Keyboard compact keys; actual accuracy must be tested |
| 21 | key-1-9 | 592, 889, 62, 94 | Insert character M; exception: Keyboard compact keys; actual accuracy must be tested |
| 22 | key-2-0 | 30, 983, 104, 94 | Insert character W; exception: Keyboard compact keys; actual accuracy must be tested |
| 23 | key-2-1 | 134, 983, 104, 94 | Insert character X; exception: Keyboard compact keys; actual accuracy must be tested |
| 24 | key-2-2 | 238, 983, 104, 94 | Insert character C; exception: Keyboard compact keys; actual accuracy must be tested |
| 25 | key-2-3 | 342, 983, 104, 94 | Insert character V; exception: Keyboard compact keys; actual accuracy must be tested |
| 26 | key-2-4 | 446, 983, 104, 94 | Insert character B; exception: Keyboard compact keys; actual accuracy must be tested |
| 27 | key-2-5 | 550, 983, 104, 94 | Insert character N; exception: Keyboard compact keys; actual accuracy must be tested |
| 28 | symbols | 30, 1085, 124, 94 | Switch to symbols or accents |
| 29 | space | 164, 1085, 218, 94 | Insert space |
| 30 | backspace | 392, 1085, 114, 94 | Delete previous character |
| 31 | enter | 515, 1085, 139, 94 | Submit valid input |


## Acceptance

Compare exact device and language fixtures against R3, then check large UI scale, long text, normal/empty/error states, touch and physical controls. Use current data and existing capabilities; no runtime SVG renderer or new framebuffer. Report cumulative flash, RAM/PSRAM, render and refresh deltas, preserve OTA margin. Simulator is not hardware proof. Any significant deviation requires explicit justification and approval. See [acceptance](../visual-acceptance.md).
