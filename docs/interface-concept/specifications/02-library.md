# Library / Bibliothèque — R3

**Status:** approved visual direction, vector reference, implementation and physical validation pending. Mockups contain fictional test data. English and French only. Actual feature availability gates actions.

## Design and behavior

Two-column default cover grid for physical readability; retain list mode and all sorting/filtering. Each whole tile opens book; long press uses existing context menu; segmented status applies to grid/list. Grid row-major physical focus. Catalog is separate main destination.

## States and constraints

Empty library: import/catalog action. Empty filter: reset filter. Missing cover: original placeholder; title/author wrap or ellipsize. Loading cached items; retry on error.

Additional rendered state studies: empty (both applicable devices and languages). All other applicable states must be captured in simulator acceptance.

## Exact placement and hit map

Every native rectangle below is derived from the corresponding visual source and recorded in JSON; coordinates are top-left, pixels, right/bottom exclusive. Text sizes are target em sizes, not measured glyph heights. Baselines, alignment, fill, corner radii and icon IDs are in JSON. The renderer must use actual font metrics, wrap or paginate instead of clipping; no unapproved aesthetic simplification. Focus order is the listed logical order, and physical mappings must follow existing device capabilities. All normal targets ≥76 reference units except the explicit compact keyboard. Parent blocks and text/icon rectangles are not additional touch actions.

### A4 / EN

[Visual](../visual-mockups/a4/en/02-library.svg) · [Exact JSON geometry](../technical-layouts/a4/en/02-library.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Battery |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| screen-title | text | 24, 52 | 416 × 55 | Library · 40px / 700 |
| header-action-icon | icon | 477, 74 | 26 × 26 | search · Search |
| filter-bg-0 | block | 26, 130 | 164 × 76 | #202020 |
| filter-text-0 | text | 31, 136 | 154 × 64 | All · 21px / 700 |
| filter-bg-1 | block | 194, 130 | 164 × 76 | #FAFAF7 |
| filter-text-1 | text | 199, 136 | 154 × 64 | Unfinished · 21px / 600 |
| filter-bg-2 | block | 362, 130 | 164 × 76 | #FAFAF7 |
| filter-text-2 | text | 367, 136 | 154 × 64 | Finished · 21px / 600 |
| sort-icon | icon | 24, 232 | 26 × 26 | sort · Sort |
| sort-label | text | 60, 216 | 300 × 76 | Recently opened · 22px / 600 |
| grid-selected | block | 366, 216 | 76 × 76 | #202020 |
| grid-icon | icon | 391, 241 | 26 × 26 | grid · Cover grid |
| list-bg | block | 452, 216 | 76 × 76 | #FAFAF7 |
| list-icon | icon | 477, 241 | 26 × 26 | list · List view |
| library-cover0 | block | 93, 304 | 108 × 132 | #242424 |
| library-cover0-illustration | cover artwork | 99, 310 | 96 × 120 |  |
| library-cover0-cover-title | text | 98, 312 | 98 × 38 | KERNING / & LIGATURE · 11px / 700 |
| library-cover0-cover-author | text | 97, 412 | 100 × 19 | A. WATT · 10px / 400 |
| library-title0 | text | 28, 437 | 238 × 28 | Kerning & Ligature · 20px / 700 |
| library-author0 | text | 28, 464 | 238 × 22 | Avery Watt · 18px / 400 |
| library-progress0-track | block | 39, 488 | 216 × 7 | #D6D6D2 |
| library-progress0-fill | block | 39, 488 | 50 × 7 | #202020 |
| library-cover1 | block | 351, 304 | 108 × 132 | #DFDFDA |
| library-cover1-illustration | cover artwork | 357, 310 | 96 × 120 |  |
| library-cover1-cover-title | text | 356, 312 | 98 × 38 | LA SAGA / TOME 1 · 11px / 700 |
| library-cover1-cover-author | text | 355, 412 | 100 × 19 | AUTEUR TEST · 10px / 400 |
| library-title1 | text | 286, 437 | 238 × 28 | La Saga, tome 1 · 20px / 700 |
| library-author1 | text | 286, 464 | 238 × 22 | Auteur Test · 18px / 400 |
| library-progress1-track | block | 297, 488 | 216 × 7 | #D6D6D2 |
| library-progress1-fill | block | 297, 488 | 216 × 7 | #202020 |
| library-cover2 | block | 93, 496 | 108 × 132 | #242424 |
| library-cover2-illustration | cover artwork | 99, 502 | 96 × 120 |  |
| library-cover2-cover-title | text | 98, 504 | 98 × 38 | LA SAGA / TOME 2 · 11px / 700 |
| library-cover2-cover-author | text | 97, 604 | 100 × 19 | AUTEUR TEST · 10px / 400 |
| library-title2 | text | 28, 629 | 238 × 28 | La Saga, tome 2 · 20px / 700 |
| library-author2 | text | 28, 656 | 238 × 22 | Auteur Test · 18px / 400 |
| library-progress2-track | block | 39, 680 | 216 × 7 | #D6D6D2 |
| library-progress2-fill | block | 39, 680 | 26 × 7 | #202020 |
| library-cover3 | block | 351, 496 | 108 × 132 | #DFDFDA |
| library-cover3-illustration | cover artwork | 357, 502 | 96 × 120 |  |
| library-cover3-cover-title | text | 356, 504 | 98 × 38 | THE ELEMENTS / OF STYLE · 11px / 700 |
| library-cover3-cover-author | text | 355, 604 | 100 × 19 | STRUNK · 10px / 400 |
| library-title3 | text | 286, 629 | 238 × 28 | The Elements of Style · 20px / 700 |
| library-author3 | text | 286, 656 | 238 × 22 | Strunk & White · 18px / 400 |
| library-progress3-track | block | 297, 680 | 216 × 7 | #D6D6D2 |
| library-progress3-fill | block | 297, 680 | 168 × 7 | #202020 |
| nav-rule | block | 24, 688 | 504 × 2 | #B8B8B8 |
| nav-icon-0 | icon | 74, 701 | 26 × 26 | home · Home |
| nav-label-0 | text | 26, 732 | 122 × 29 | Home · 19px / 400 |
| nav-active-1 | block | 193, 689 | 40 × 3 | #202020 |
| nav-icon-1 | icon | 200, 701 | 26 × 26 | library · Library |
| nav-label-1 | text | 152, 732 | 122 × 29 | Library · 19px / 700 |
| nav-icon-2 | icon | 326, 701 | 26 × 26 | catalog · BookOrbit catalog |
| nav-label-2 | text | 278, 732 | 122 × 29 | BookOrbit · 19px / 400 |
| nav-icon-3 | icon | 452, 701 | 26 × 26 | settings · Settings |
| nav-label-3 | text | 404, 732 | 122 × 29 | Settings · 19px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-action | 452, 48, 76, 76 | Open local library search |
| 2 | filter-0 | 24, 130, 168, 76 | Select All; preserve view and filter |
| 3 | filter-1 | 192, 130, 168, 76 | Select Unfinished; preserve view and filter |
| 4 | filter-2 | 360, 130, 168, 76 | Select Finished; preserve view and filter |
| 5 | sort | 24, 216, 330, 76 | Open existing sort options |
| 6 | grid | 366, 216, 76, 76 | Switch to grid mode |
| 7 | list | 452, 216, 76, 76 | Switch to list mode |
| 8 | book-tile0 | 24, 304, 246, 192 | Open book; long press existing book actions |
| 9 | book-tile1 | 282, 304, 246, 192 | Open book; long press existing book actions |
| 10 | book-tile2 | 24, 496, 246, 192 | Open book; long press existing book actions |
| 11 | book-tile3 | 282, 496, 246, 192 | Open book; long press existing book actions |
| 12 | nav-home | 24, 688, 126, 80 | Navigate to home; retain previous destination state |
| 13 | nav-library | 150, 688, 126, 80 | Navigate to library; retain previous destination state |
| 14 | nav-catalog | 276, 688, 126, 80 | Navigate to catalog; retain previous destination state |
| 15 | nav-settings | 402, 688, 126, 80 | Navigate to settings; retain previous destination state |

### A4 / FR

[Visual](../visual-mockups/a4/fr/02-library.svg) · [Exact JSON geometry](../technical-layouts/a4/fr/02-library.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Batterie |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| screen-title | text | 24, 52 | 416 × 55 | Bibliothèque · 40px / 700 |
| header-action-icon | icon | 477, 74 | 26 × 26 | search · Rechercher |
| filter-bg-0 | block | 26, 130 | 164 × 76 | #202020 |
| filter-text-0 | text | 31, 136 | 154 × 64 | Tous · 21px / 700 |
| filter-bg-1 | block | 194, 130 | 164 × 76 | #FAFAF7 |
| filter-text-1 | text | 199, 136 | 154 × 64 | Non terminés · 21px / 600 |
| filter-bg-2 | block | 362, 130 | 164 × 76 | #FAFAF7 |
| filter-text-2 | text | 367, 136 | 154 × 64 | Terminés · 21px / 600 |
| sort-icon | icon | 24, 232 | 26 × 26 | sort · Trier |
| sort-label | text | 60, 216 | 300 × 76 | Ouverts récemment · 22px / 600 |
| grid-selected | block | 366, 216 | 76 × 76 | #202020 |
| grid-icon | icon | 391, 241 | 26 × 26 | grid · Grille |
| list-bg | block | 452, 216 | 76 × 76 | #FAFAF7 |
| list-icon | icon | 477, 241 | 26 × 26 | list · Liste |
| library-cover0 | block | 93, 304 | 108 × 132 | #242424 |
| library-cover0-illustration | cover artwork | 99, 310 | 96 × 120 |  |
| library-cover0-cover-title | text | 98, 312 | 98 × 38 | KERNING / & LIGATURE · 11px / 700 |
| library-cover0-cover-author | text | 97, 412 | 100 × 19 | A. WATT · 10px / 400 |
| library-title0 | text | 28, 437 | 238 × 28 | Kerning & Ligature · 20px / 700 |
| library-author0 | text | 28, 464 | 238 × 22 | Avery Watt · 18px / 400 |
| library-progress0-track | block | 39, 488 | 216 × 7 | #D6D6D2 |
| library-progress0-fill | block | 39, 488 | 50 × 7 | #202020 |
| library-cover1 | block | 351, 304 | 108 × 132 | #DFDFDA |
| library-cover1-illustration | cover artwork | 357, 310 | 96 × 120 |  |
| library-cover1-cover-title | text | 356, 312 | 98 × 38 | LA SAGA / TOME 1 · 11px / 700 |
| library-cover1-cover-author | text | 355, 412 | 100 × 19 | AUTEUR TEST · 10px / 400 |
| library-title1 | text | 286, 437 | 238 × 28 | La Saga, tome 1 · 20px / 700 |
| library-author1 | text | 286, 464 | 238 × 22 | Auteur Test · 18px / 400 |
| library-progress1-track | block | 297, 488 | 216 × 7 | #D6D6D2 |
| library-progress1-fill | block | 297, 488 | 216 × 7 | #202020 |
| library-cover2 | block | 93, 496 | 108 × 132 | #242424 |
| library-cover2-illustration | cover artwork | 99, 502 | 96 × 120 |  |
| library-cover2-cover-title | text | 98, 504 | 98 × 38 | LA SAGA / TOME 2 · 11px / 700 |
| library-cover2-cover-author | text | 97, 604 | 100 × 19 | AUTEUR TEST · 10px / 400 |
| library-title2 | text | 28, 629 | 238 × 28 | La Saga, tome 2 · 20px / 700 |
| library-author2 | text | 28, 656 | 238 × 22 | Auteur Test · 18px / 400 |
| library-progress2-track | block | 39, 680 | 216 × 7 | #D6D6D2 |
| library-progress2-fill | block | 39, 680 | 26 × 7 | #202020 |
| library-cover3 | block | 351, 496 | 108 × 132 | #DFDFDA |
| library-cover3-illustration | cover artwork | 357, 502 | 96 × 120 |  |
| library-cover3-cover-title | text | 356, 504 | 98 × 38 | THE ELEMENTS / OF STYLE · 11px / 700 |
| library-cover3-cover-author | text | 355, 604 | 100 × 19 | STRUNK · 10px / 400 |
| library-title3 | text | 286, 629 | 238 × 28 | The Elements of Style · 20px / 700 |
| library-author3 | text | 286, 656 | 238 × 22 | Strunk & White · 18px / 400 |
| library-progress3-track | block | 297, 680 | 216 × 7 | #D6D6D2 |
| library-progress3-fill | block | 297, 680 | 168 × 7 | #202020 |
| nav-rule | block | 24, 688 | 504 × 2 | #B8B8B8 |
| nav-icon-0 | icon | 74, 701 | 26 × 26 | home · Accueil |
| nav-label-0 | text | 26, 732 | 122 × 29 | Accueil · 19px / 400 |
| nav-active-1 | block | 193, 689 | 40 × 3 | #202020 |
| nav-icon-1 | icon | 200, 701 | 26 × 26 | library · Bibliothèque |
| nav-label-1 | text | 152, 732 | 122 × 29 | Livres · 19px / 700 |
| nav-icon-2 | icon | 326, 701 | 26 × 26 | catalog · Catalogue BookOrbit |
| nav-label-2 | text | 278, 732 | 122 × 29 | BookOrbit · 19px / 400 |
| nav-icon-3 | icon | 452, 701 | 26 × 26 | settings · Réglages |
| nav-label-3 | text | 404, 732 | 122 × 29 | Réglages · 19px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-action | 452, 48, 76, 76 | Open local library search |
| 2 | filter-0 | 24, 130, 168, 76 | Select Tous; preserve view and filter |
| 3 | filter-1 | 192, 130, 168, 76 | Select Non terminés; preserve view and filter |
| 4 | filter-2 | 360, 130, 168, 76 | Select Terminés; preserve view and filter |
| 5 | sort | 24, 216, 330, 76 | Open existing sort options |
| 6 | grid | 366, 216, 76, 76 | Switch to grid mode |
| 7 | list | 452, 216, 76, 76 | Switch to list mode |
| 8 | book-tile0 | 24, 304, 246, 192 | Open book; long press existing book actions |
| 9 | book-tile1 | 282, 304, 246, 192 | Open book; long press existing book actions |
| 10 | book-tile2 | 24, 496, 246, 192 | Open book; long press existing book actions |
| 11 | book-tile3 | 282, 496, 246, 192 | Open book; long press existing book actions |
| 12 | nav-home | 24, 688, 126, 80 | Navigate to home; retain previous destination state |
| 13 | nav-library | 150, 688, 126, 80 | Navigate to library; retain previous destination state |
| 14 | nav-catalog | 276, 688, 126, 80 | Navigate to catalog; retain previous destination state |
| 15 | nav-settings | 402, 688, 126, 80 | Navigate to settings; retain previous destination state |

### METALIO / EN

[Visual](../visual-mockups/metalio/en/02-library.svg) · [Exact JSON geometry](../technical-layouts/metalio/en/02-library.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Battery |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| screen-title | text | 30, 64 | 515 × 69 | Library · 50px / 700 |
| header-action-icon | icon | 591, 92 | 32 × 32 | search · Search |
| filter-bg-0 | block | 32, 161 | 203 × 94 | #202020 |
| filter-text-0 | text | 38, 169 | 191 × 79 | All · 26px / 700 |
| filter-bg-1 | block | 240, 161 | 204 × 94 | #FAFAF7 |
| filter-text-1 | text | 247, 169 | 190 × 79 | Unfinished · 26px / 600 |
| filter-bg-2 | block | 449, 161 | 203 × 94 | #FAFAF7 |
| filter-text-2 | text | 455, 169 | 191 × 79 | Finished · 26px / 600 |
| sort-icon | icon | 30, 287 | 32 × 33 | sort · Sort |
| sort-label | text | 74, 268 | 372 × 94 | Recently opened · 27px / 600 |
| grid-selected | block | 454, 268 | 94 × 94 | #202020 |
| grid-icon | icon | 485, 299 | 32 × 32 | grid · Cover grid |
| list-bg | block | 560, 268 | 94 × 94 | #FAFAF7 |
| list-icon | icon | 591, 299 | 32 × 32 | list · List view |
| library-cover0 | block | 115, 377 | 134 × 163 | #242424 |
| library-cover0-illustration | cover artwork | 123, 384 | 119 × 149 |  |
| library-cover0-cover-title | text | 121, 387 | 122 × 47 | KERNING / & LIGATURE · 14px / 700 |
| library-cover0-cover-author | text | 120, 511 | 124 × 23 | A. WATT · 12px / 400 |
| library-title0 | text | 35, 542 | 295 × 34 | Kerning & Ligature · 25px / 700 |
| library-author0 | text | 35, 575 | 295 × 27 | Avery Watt · 22px / 400 |
| library-progress0-track | block | 48, 605 | 268 × 8 | #D6D6D2 |
| library-progress0-fill | block | 48, 605 | 62 × 8 | #202020 |
| library-cover1 | block | 435, 377 | 134 × 163 | #DFDFDA |
| library-cover1-illustration | cover artwork | 442, 384 | 119 × 149 |  |
| library-cover1-cover-title | text | 441, 387 | 122 × 47 | LA SAGA / TOME 1 · 14px / 700 |
| library-cover1-cover-author | text | 440, 511 | 124 × 23 | AUTEUR TEST · 12px / 400 |
| library-title1 | text | 354, 542 | 295 × 34 | La Saga, tome 1 · 25px / 700 |
| library-author1 | text | 354, 575 | 295 × 27 | Auteur Test · 22px / 400 |
| library-progress1-track | block | 368, 605 | 268 × 8 | #D6D6D2 |
| library-progress1-fill | block | 368, 605 | 268 × 8 | #202020 |
| library-cover2 | block | 115, 615 | 134 × 163 | #242424 |
| library-cover2-illustration | cover artwork | 123, 622 | 119 × 149 |  |
| library-cover2-cover-title | text | 121, 625 | 122 × 47 | LA SAGA / TOME 2 · 14px / 700 |
| library-cover2-cover-author | text | 120, 748 | 124 × 24 | AUTEUR TEST · 12px / 400 |
| library-title2 | text | 35, 779 | 295 × 35 | La Saga, tome 2 · 25px / 700 |
| library-author2 | text | 35, 813 | 295 × 27 | Auteur Test · 22px / 400 |
| library-progress2-track | block | 48, 843 | 268 × 8 | #D6D6D2 |
| library-progress2-fill | block | 48, 843 | 32 × 8 | #202020 |
| library-cover3 | block | 435, 615 | 134 × 163 | #DFDFDA |
| library-cover3-illustration | cover artwork | 442, 622 | 119 × 149 |  |
| library-cover3-cover-title | text | 441, 625 | 122 × 47 | THE ELEMENTS / OF STYLE · 14px / 700 |
| library-cover3-cover-author | text | 440, 748 | 124 × 24 | STRUNK · 12px / 400 |
| library-title3 | text | 354, 779 | 295 × 35 | The Elements of Style · 25px / 700 |
| library-author3 | text | 354, 813 | 295 × 27 | Strunk & White · 22px / 400 |
| library-progress3-track | block | 368, 843 | 268 × 8 | #D6D6D2 |
| library-progress3-fill | block | 368, 843 | 209 × 8 | #202020 |
| library-cover4 | block | 115, 853 | 134 × 163 | #242424 |
| library-cover4-illustration | cover artwork | 123, 860 | 119 × 149 |  |
| library-cover4-cover-title | text | 121, 862 | 122 × 48 | THINKING / WITH TYPE · 14px / 700 |
| library-cover4-cover-author | text | 120, 986 | 124 × 24 | E. LUPTON · 12px / 400 |
| library-title4 | text | 35, 1017 | 295 × 35 | Thinking with Type · 25px / 700 |
| library-author4 | text | 35, 1051 | 295 × 27 | Ellen Lupton · 22px / 400 |
| library-progress4-track | block | 48, 1081 | 268 × 8 | #D6D6D2 |
| library-progress4-fill | block | 48, 1081 | 97 × 8 | #202020 |
| library-cover5 | block | 435, 853 | 134 × 163 | #DFDFDA |
| library-cover5-illustration | cover artwork | 442, 860 | 119 × 149 |  |
| library-cover5-cover-title | text | 441, 862 | 122 × 48 | THE SILO · 14px / 700 |
| library-cover5-cover-author | text | 440, 986 | 124 × 24 | H. HOWEY · 12px / 400 |
| library-title5 | text | 354, 1017 | 295 × 35 | Le Silo · 25px / 700 |
| library-author5 | text | 354, 1051 | 295 × 27 | Hugh Howey · 22px / 400 |
| library-progress5-track | block | 368, 1081 | 268 × 8 | #D6D6D2 |
| library-progress5-fill | block | 368, 1081 | 161 × 8 | #202020 |
| nav-rule | block | 30, 1117 | 624 × 2 | #B8B8B8 |
| nav-icon-0 | icon | 92, 1133 | 32 × 32 | home · Home |
| nav-label-0 | text | 32, 1171 | 151 × 36 | Home · 24px / 400 |
| nav-active-1 | block | 239, 1118 | 50 × 4 | #202020 |
| nav-icon-1 | icon | 248, 1133 | 32 × 32 | library · Library |
| nav-label-1 | text | 188, 1171 | 152 × 36 | Library · 24px / 700 |
| nav-icon-2 | icon | 404, 1133 | 32 × 32 | catalog · BookOrbit catalog |
| nav-label-2 | text | 344, 1171 | 152 × 36 | BookOrbit · 24px / 400 |
| nav-icon-3 | icon | 560, 1133 | 32 × 32 | settings · Settings |
| nav-label-3 | text | 501, 1171 | 151 × 36 | Settings · 24px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-action | 560, 59, 94, 95 | Open local library search |
| 2 | filter-0 | 30, 161, 208, 94 | Select All; preserve view and filter |
| 3 | filter-1 | 238, 161, 208, 94 | Select Unfinished; preserve view and filter |
| 4 | filter-2 | 446, 161, 208, 94 | Select Finished; preserve view and filter |
| 5 | sort | 30, 268, 409, 94 | Open existing sort options |
| 6 | grid | 454, 268, 94, 94 | Switch to grid mode |
| 7 | list | 560, 268, 94, 94 | Switch to list mode |
| 8 | book-tile0 | 30, 377, 305, 238 | Open book; long press existing book actions |
| 9 | book-tile1 | 349, 377, 305, 238 | Open book; long press existing book actions |
| 10 | book-tile2 | 30, 615, 305, 238 | Open book; long press existing book actions |
| 11 | book-tile3 | 349, 615, 305, 238 | Open book; long press existing book actions |
| 12 | book-tile4 | 30, 853, 305, 237 | Open book; long press existing book actions |
| 13 | book-tile5 | 349, 853, 305, 237 | Open book; long press existing book actions |
| 14 | nav-home | 30, 1117, 156, 99 | Navigate to home; retain previous destination state |
| 15 | nav-library | 186, 1117, 156, 99 | Navigate to library; retain previous destination state |
| 16 | nav-catalog | 342, 1117, 156, 99 | Navigate to catalog; retain previous destination state |
| 17 | nav-settings | 498, 1117, 156, 99 | Navigate to settings; retain previous destination state |

### METALIO / FR

[Visual](../visual-mockups/metalio/fr/02-library.svg) · [Exact JSON geometry](../technical-layouts/metalio/fr/02-library.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Batterie |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| screen-title | text | 30, 64 | 515 × 69 | Bibliothèque · 50px / 700 |
| header-action-icon | icon | 591, 92 | 32 × 32 | search · Rechercher |
| filter-bg-0 | block | 32, 161 | 203 × 94 | #202020 |
| filter-text-0 | text | 38, 169 | 191 × 79 | Tous · 26px / 700 |
| filter-bg-1 | block | 240, 161 | 204 × 94 | #FAFAF7 |
| filter-text-1 | text | 247, 169 | 190 × 79 | Non terminés · 26px / 600 |
| filter-bg-2 | block | 449, 161 | 203 × 94 | #FAFAF7 |
| filter-text-2 | text | 455, 169 | 191 × 79 | Terminés · 26px / 600 |
| sort-icon | icon | 30, 287 | 32 × 33 | sort · Trier |
| sort-label | text | 74, 268 | 372 × 94 | Ouverts récemment · 27px / 600 |
| grid-selected | block | 454, 268 | 94 × 94 | #202020 |
| grid-icon | icon | 485, 299 | 32 × 32 | grid · Grille |
| list-bg | block | 560, 268 | 94 × 94 | #FAFAF7 |
| list-icon | icon | 591, 299 | 32 × 32 | list · Liste |
| library-cover0 | block | 115, 377 | 134 × 163 | #242424 |
| library-cover0-illustration | cover artwork | 123, 384 | 119 × 149 |  |
| library-cover0-cover-title | text | 121, 387 | 122 × 47 | KERNING / & LIGATURE · 14px / 700 |
| library-cover0-cover-author | text | 120, 511 | 124 × 23 | A. WATT · 12px / 400 |
| library-title0 | text | 35, 542 | 295 × 34 | Kerning & Ligature · 25px / 700 |
| library-author0 | text | 35, 575 | 295 × 27 | Avery Watt · 22px / 400 |
| library-progress0-track | block | 48, 605 | 268 × 8 | #D6D6D2 |
| library-progress0-fill | block | 48, 605 | 62 × 8 | #202020 |
| library-cover1 | block | 435, 377 | 134 × 163 | #DFDFDA |
| library-cover1-illustration | cover artwork | 442, 384 | 119 × 149 |  |
| library-cover1-cover-title | text | 441, 387 | 122 × 47 | LA SAGA / TOME 1 · 14px / 700 |
| library-cover1-cover-author | text | 440, 511 | 124 × 23 | AUTEUR TEST · 12px / 400 |
| library-title1 | text | 354, 542 | 295 × 34 | La Saga, tome 1 · 25px / 700 |
| library-author1 | text | 354, 575 | 295 × 27 | Auteur Test · 22px / 400 |
| library-progress1-track | block | 368, 605 | 268 × 8 | #D6D6D2 |
| library-progress1-fill | block | 368, 605 | 268 × 8 | #202020 |
| library-cover2 | block | 115, 615 | 134 × 163 | #242424 |
| library-cover2-illustration | cover artwork | 123, 622 | 119 × 149 |  |
| library-cover2-cover-title | text | 121, 625 | 122 × 47 | LA SAGA / TOME 2 · 14px / 700 |
| library-cover2-cover-author | text | 120, 748 | 124 × 24 | AUTEUR TEST · 12px / 400 |
| library-title2 | text | 35, 779 | 295 × 35 | La Saga, tome 2 · 25px / 700 |
| library-author2 | text | 35, 813 | 295 × 27 | Auteur Test · 22px / 400 |
| library-progress2-track | block | 48, 843 | 268 × 8 | #D6D6D2 |
| library-progress2-fill | block | 48, 843 | 32 × 8 | #202020 |
| library-cover3 | block | 435, 615 | 134 × 163 | #DFDFDA |
| library-cover3-illustration | cover artwork | 442, 622 | 119 × 149 |  |
| library-cover3-cover-title | text | 441, 625 | 122 × 47 | THE ELEMENTS / OF STYLE · 14px / 700 |
| library-cover3-cover-author | text | 440, 748 | 124 × 24 | STRUNK · 12px / 400 |
| library-title3 | text | 354, 779 | 295 × 35 | The Elements of Style · 25px / 700 |
| library-author3 | text | 354, 813 | 295 × 27 | Strunk & White · 22px / 400 |
| library-progress3-track | block | 368, 843 | 268 × 8 | #D6D6D2 |
| library-progress3-fill | block | 368, 843 | 209 × 8 | #202020 |
| library-cover4 | block | 115, 853 | 134 × 163 | #242424 |
| library-cover4-illustration | cover artwork | 123, 860 | 119 × 149 |  |
| library-cover4-cover-title | text | 121, 862 | 122 × 48 | THINKING / WITH TYPE · 14px / 700 |
| library-cover4-cover-author | text | 120, 986 | 124 × 24 | E. LUPTON · 12px / 400 |
| library-title4 | text | 35, 1017 | 295 × 35 | Thinking with Type · 25px / 700 |
| library-author4 | text | 35, 1051 | 295 × 27 | Ellen Lupton · 22px / 400 |
| library-progress4-track | block | 48, 1081 | 268 × 8 | #D6D6D2 |
| library-progress4-fill | block | 48, 1081 | 97 × 8 | #202020 |
| library-cover5 | block | 435, 853 | 134 × 163 | #DFDFDA |
| library-cover5-illustration | cover artwork | 442, 860 | 119 × 149 |  |
| library-cover5-cover-title | text | 441, 862 | 122 × 48 | THE SILO · 14px / 700 |
| library-cover5-cover-author | text | 440, 986 | 124 × 24 | H. HOWEY · 12px / 400 |
| library-title5 | text | 354, 1017 | 295 × 35 | Le Silo · 25px / 700 |
| library-author5 | text | 354, 1051 | 295 × 27 | Hugh Howey · 22px / 400 |
| library-progress5-track | block | 368, 1081 | 268 × 8 | #D6D6D2 |
| library-progress5-fill | block | 368, 1081 | 161 × 8 | #202020 |
| nav-rule | block | 30, 1117 | 624 × 2 | #B8B8B8 |
| nav-icon-0 | icon | 92, 1133 | 32 × 32 | home · Accueil |
| nav-label-0 | text | 32, 1171 | 151 × 36 | Accueil · 24px / 400 |
| nav-active-1 | block | 239, 1118 | 50 × 4 | #202020 |
| nav-icon-1 | icon | 248, 1133 | 32 × 32 | library · Bibliothèque |
| nav-label-1 | text | 188, 1171 | 152 × 36 | Livres · 24px / 700 |
| nav-icon-2 | icon | 404, 1133 | 32 × 32 | catalog · Catalogue BookOrbit |
| nav-label-2 | text | 344, 1171 | 152 × 36 | BookOrbit · 24px / 400 |
| nav-icon-3 | icon | 560, 1133 | 32 × 32 | settings · Réglages |
| nav-label-3 | text | 501, 1171 | 151 × 36 | Réglages · 24px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-action | 560, 59, 94, 95 | Open local library search |
| 2 | filter-0 | 30, 161, 208, 94 | Select Tous; preserve view and filter |
| 3 | filter-1 | 238, 161, 208, 94 | Select Non terminés; preserve view and filter |
| 4 | filter-2 | 446, 161, 208, 94 | Select Terminés; preserve view and filter |
| 5 | sort | 30, 268, 409, 94 | Open existing sort options |
| 6 | grid | 454, 268, 94, 94 | Switch to grid mode |
| 7 | list | 560, 268, 94, 94 | Switch to list mode |
| 8 | book-tile0 | 30, 377, 305, 238 | Open book; long press existing book actions |
| 9 | book-tile1 | 349, 377, 305, 238 | Open book; long press existing book actions |
| 10 | book-tile2 | 30, 615, 305, 238 | Open book; long press existing book actions |
| 11 | book-tile3 | 349, 615, 305, 238 | Open book; long press existing book actions |
| 12 | book-tile4 | 30, 853, 305, 237 | Open book; long press existing book actions |
| 13 | book-tile5 | 349, 853, 305, 237 | Open book; long press existing book actions |
| 14 | nav-home | 30, 1117, 156, 99 | Navigate to home; retain previous destination state |
| 15 | nav-library | 186, 1117, 156, 99 | Navigate to library; retain previous destination state |
| 16 | nav-catalog | 342, 1117, 156, 99 | Navigate to catalog; retain previous destination state |
| 17 | nav-settings | 498, 1117, 156, 99 | Navigate to settings; retain previous destination state |


## Acceptance

Compare exact device and language fixtures against R3, then check large UI scale, long text, normal/empty/error states, touch and physical controls. Use current data and existing capabilities; no runtime SVG renderer or new framebuffer. Report cumulative flash, RAM/PSRAM, render and refresh deltas, preserve OTA margin. Simulator is not hardware proof. Any significant deviation requires explicit justification and approval. See [acceptance](../visual-acceptance.md).
