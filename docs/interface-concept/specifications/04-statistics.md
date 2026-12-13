# Statistics / Statistiques — R3

**Status:** approved visual direction, vector reference, implementation and physical validation pending. Mockups contain fictional test data. English and French only. Actual feature availability gates actions.

## Design and behavior

Statistics is reached via weekly or streak card from Home, with Back to prior focus. Week/month/year switch only for actual aggregates. A missing period is disabled with reason. Chart uses real scale and baseline; zero and unknown distinct.

## States and constraints

Unavailable period disabled; zero activity clear message; missing comparison omitted; chart labels local; do not calculate nonexistent values.

Additional rendered state studies: empty (both applicable devices and languages). All other applicable states must be captured in simulator acceptance.

## Exact placement and hit map

Every native rectangle below is derived from the corresponding visual source and recorded in JSON; coordinates are top-left, pixels, right/bottom exclusive. Text sizes are target em sizes, not measured glyph heights. Baselines, alignment, fill, corner radii and icon IDs are in JSON. The renderer must use actual font metrics, wrap or paginate instead of clipping; no unapproved aesthetic simplification. Focus order is the listed logical order, and physical mappings must follow existing device capabilities. All normal targets ≥76 reference units except the explicit compact keyboard. Parent blocks and text/icon rectangles are not additional touch actions.

### A4 / EN

[Visual](../visual-mockups/a4/en/04-statistics.svg) · [Exact JSON geometry](../technical-layouts/a4/en/04-statistics.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Battery |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| header-back-icon | icon | 43, 72 | 26 × 26 | back · Back |
| screen-title | text | 104, 52 | 424 × 55 | Statistics · 40px / 700 |
| period-bg-0 | block | 26, 132 | 164 × 76 | #202020 |
| period-text-0 | text | 31, 138 | 154 × 64 | Week · 21px / 700 |
| period-bg-1 | block | 194, 132 | 164 × 76 | #FAFAF7 |
| period-text-1 | text | 199, 138 | 154 × 64 | Month · 21px / 600 |
| period-bg-2 | block | 362, 132 | 164 × 76 | #FAFAF7 |
| period-text-2 | text | 367, 138 | 154 × 64 | Year · 21px / 600 |
| total | text | 24, 229 | 340 × 76 | 5 h 28 · 60px / 700 |
| total-label | text | 24, 307 | 340 × 34 | Reading time · 24px / 400 |
| average | text | 372, 237 | 156 × 48 | 47 m · 35px / 700 |
| average-label | text | 350, 291 | 178 × 30 | Daily average · 20px / 400 |
| chart-axis | block | 70, 470 | 458 × 2 | #B8B8B8 |
| chart-y0 | text | 24, 459 | 40 × 23 | 0 · 17px / 400 |
| chart-y1 | text | 24, 423 | 40 × 23 | 30 · 17px / 400 |
| chart-grid1 | block | 70, 434 | 458 × 2 | #D6D6D2 |
| chart-y2 | text | 24, 387 | 40 × 23 | 60 · 17px / 400 |
| chart-grid2 | block | 70, 398 | 458 × 2 | #D6D6D2 |
| chart-y3 | text | 24, 351 | 40 × 23 | 90 · 17px / 400 |
| chart-grid3 | block | 70, 362 | 458 × 2 | #D6D6D2 |
| chart-bar0 | block | 84, 429 | 38 × 41 | #202020 |
| chart-day0 | text | 73, 481 | 60 × 27 | M · 19px / 600 |
| chart-bar1 | block | 148, 416 | 38 × 54 | #202020 |
| chart-day1 | text | 137, 481 | 60 × 27 | T · 19px / 600 |
| chart-bar2 | block | 212, 436 | 38 × 34 | #202020 |
| chart-day2 | text | 201, 481 | 60 × 27 | W · 19px / 600 |
| chart-bar3 | block | 276, 399 | 38 × 71 | #202020 |
| chart-day3 | text | 265, 481 | 60 × 27 | T · 19px / 600 |
| chart-bar4 | block | 340, 421 | 38 × 49 | #202020 |
| chart-day4 | text | 329, 481 | 60 × 27 | F · 19px / 600 |
| chart-bar5 | block | 404, 364 | 38 × 106 | #202020 |
| chart-day5 | text | 393, 481 | 60 × 27 | S · 19px / 600 |
| chart-bar6 | block | 468, 430 | 38 × 40 | #202020 |
| chart-day6 | text | 457, 481 | 60 × 27 | S · 19px / 600 |
| books-finished-card | block | 24, 520 | 246 × 116 | #FAFAF7 |
| books-finished-icon | icon | 36, 532 | 26 × 26 | finished · Finished book |
| books-finished-label | text | 69, 528 | 191 × 34 | Finished · 20px / 600 |
| books-finished-value | text | 36, 563 | 222 × 46 | 3 · 37px / 700 |
| books-finished-detail | text | 36, 608 | 222 × 22 | books · 18px / 400 |
| pages-card | block | 282, 520 | 246 × 116 | #FAFAF7 |
| pages-icon | icon | 294, 532 | 26 × 26 | book · Book |
| pages-label | text | 327, 528 | 191 × 34 | Pages read · 20px / 600 |
| pages-value | text | 294, 563 | 222 × 46 | 1 842 · 37px / 700 |
| goal-symbol | icon | 24, 662 | 26 × 26 | goal · Annual goal |
| goal-note | text | 60, 654 | 468 × 44 | Annual goal · 34 / 52 · 23px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 24, 48, 76, 76 | Return to previous screen and focus |
| 2 | period-0 | 24, 132, 168, 76 | Select Week; preserve view and filter |
| 3 | period-1 | 192, 132, 168, 76 | Select Month; preserve view and filter |
| 4 | period-2 | 360, 132, 168, 76 | Select Year; preserve view and filter |

### A4 / FR

[Visual](../visual-mockups/a4/fr/04-statistics.svg) · [Exact JSON geometry](../technical-layouts/a4/fr/04-statistics.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Batterie |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| header-back-icon | icon | 43, 72 | 26 × 26 | back · Retour |
| screen-title | text | 104, 52 | 424 × 55 | Statistiques · 40px / 700 |
| period-bg-0 | block | 26, 132 | 164 × 76 | #202020 |
| period-text-0 | text | 31, 138 | 154 × 64 | Semaine · 21px / 700 |
| period-bg-1 | block | 194, 132 | 164 × 76 | #FAFAF7 |
| period-text-1 | text | 199, 138 | 154 × 64 | Mois · 21px / 600 |
| period-bg-2 | block | 362, 132 | 164 × 76 | #FAFAF7 |
| period-text-2 | text | 367, 138 | 154 × 64 | Année · 21px / 600 |
| total | text | 24, 229 | 340 × 76 | 5 h 28 · 60px / 700 |
| total-label | text | 24, 307 | 340 × 34 | Temps de lecture · 24px / 400 |
| average | text | 372, 237 | 156 × 48 | 47 m · 35px / 700 |
| average-label | text | 350, 291 | 178 × 30 | Moyenne / jour · 20px / 400 |
| chart-axis | block | 70, 470 | 458 × 2 | #B8B8B8 |
| chart-y0 | text | 24, 459 | 40 × 23 | 0 · 17px / 400 |
| chart-y1 | text | 24, 423 | 40 × 23 | 30 · 17px / 400 |
| chart-grid1 | block | 70, 434 | 458 × 2 | #D6D6D2 |
| chart-y2 | text | 24, 387 | 40 × 23 | 60 · 17px / 400 |
| chart-grid2 | block | 70, 398 | 458 × 2 | #D6D6D2 |
| chart-y3 | text | 24, 351 | 40 × 23 | 90 · 17px / 400 |
| chart-grid3 | block | 70, 362 | 458 × 2 | #D6D6D2 |
| chart-bar0 | block | 84, 429 | 38 × 41 | #202020 |
| chart-day0 | text | 73, 481 | 60 × 27 | L · 19px / 600 |
| chart-bar1 | block | 148, 416 | 38 × 54 | #202020 |
| chart-day1 | text | 137, 481 | 60 × 27 | M · 19px / 600 |
| chart-bar2 | block | 212, 436 | 38 × 34 | #202020 |
| chart-day2 | text | 201, 481 | 60 × 27 | M · 19px / 600 |
| chart-bar3 | block | 276, 399 | 38 × 71 | #202020 |
| chart-day3 | text | 265, 481 | 60 × 27 | J · 19px / 600 |
| chart-bar4 | block | 340, 421 | 38 × 49 | #202020 |
| chart-day4 | text | 329, 481 | 60 × 27 | V · 19px / 600 |
| chart-bar5 | block | 404, 364 | 38 × 106 | #202020 |
| chart-day5 | text | 393, 481 | 60 × 27 | S · 19px / 600 |
| chart-bar6 | block | 468, 430 | 38 × 40 | #202020 |
| chart-day6 | text | 457, 481 | 60 × 27 | D · 19px / 600 |
| books-finished-card | block | 24, 520 | 246 × 116 | #FAFAF7 |
| books-finished-icon | icon | 36, 532 | 26 × 26 | finished · Livre terminé |
| books-finished-label | text | 69, 528 | 191 × 34 | Terminés · 20px / 600 |
| books-finished-value | text | 36, 563 | 222 × 46 | 3 · 37px / 700 |
| books-finished-detail | text | 36, 608 | 222 × 22 | livres · 18px / 400 |
| pages-card | block | 282, 520 | 246 × 116 | #FAFAF7 |
| pages-icon | icon | 294, 532 | 26 × 26 | book · Livre |
| pages-label | text | 327, 528 | 191 × 34 | Pages lues · 20px / 600 |
| pages-value | text | 294, 563 | 222 × 46 | 1 842 · 37px / 700 |
| goal-symbol | icon | 24, 662 | 26 × 26 | goal · Objectif |
| goal-note | text | 60, 654 | 468 × 44 | Objectif annuel · 34 / 52 · 23px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 24, 48, 76, 76 | Return to previous screen and focus |
| 2 | period-0 | 24, 132, 168, 76 | Select Semaine; preserve view and filter |
| 3 | period-1 | 192, 132, 168, 76 | Select Mois; preserve view and filter |
| 4 | period-2 | 360, 132, 168, 76 | Select Année; preserve view and filter |

### METALIO / EN

[Visual](../visual-mockups/metalio/en/04-statistics.svg) · [Exact JSON geometry](../technical-layouts/metalio/en/04-statistics.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Battery |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| header-back-icon | icon | 53, 89 | 33 × 32 | back · Back |
| screen-title | text | 129, 64 | 525 × 69 | Statistics · 50px / 700 |
| period-bg-0 | block | 32, 164 | 203 × 94 | #202020 |
| period-text-0 | text | 38, 171 | 191 × 79 | Week · 26px / 700 |
| period-bg-1 | block | 240, 164 | 204 × 94 | #FAFAF7 |
| period-text-1 | text | 247, 171 | 190 × 79 | Month · 26px / 600 |
| period-bg-2 | block | 449, 164 | 203 × 94 | #FAFAF7 |
| period-text-2 | text | 455, 171 | 191 × 79 | Year · 26px / 600 |
| total | text | 30, 284 | 421 × 94 | 5 h 28 · 74px / 700 |
| total-label | text | 30, 380 | 421 × 43 | Reading time · 30px / 400 |
| average | text | 461, 294 | 193 × 59 | 47 m · 43px / 700 |
| average-label | text | 434, 361 | 220 × 37 | Daily average · 25px / 400 |
| chart-axis | block | 87, 582 | 567 × 3 | #B8B8B8 |
| chart-y0 | text | 30, 569 | 49 × 28 | 0 · 21px / 400 |
| chart-y1 | text | 30, 524 | 49 × 29 | 30 · 21px / 400 |
| chart-grid1 | block | 87, 538 | 567 × 2 | #D6D6D2 |
| chart-y2 | text | 30, 480 | 49 × 28 | 60 · 21px / 400 |
| chart-grid2 | block | 87, 493 | 567 × 3 | #D6D6D2 |
| chart-y3 | text | 30, 435 | 49 × 28 | 90 · 21px / 400 |
| chart-grid3 | block | 87, 449 | 567 × 2 | #D6D6D2 |
| chart-bar0 | block | 104, 532 | 47 × 50 | #202020 |
| chart-day0 | text | 90, 596 | 75 × 33 | M · 24px / 600 |
| chart-bar1 | block | 183, 515 | 47 × 67 | #202020 |
| chart-day1 | text | 170, 596 | 74 × 33 | T · 24px / 600 |
| chart-bar2 | block | 263, 541 | 47 × 41 | #202020 |
| chart-day2 | text | 249, 596 | 74 × 33 | W · 24px / 600 |
| chart-bar3 | block | 342, 495 | 47 × 87 | #202020 |
| chart-day3 | text | 328, 596 | 75 × 33 | T · 24px / 600 |
| chart-bar4 | block | 421, 521 | 47 × 61 | #202020 |
| chart-day4 | text | 408, 596 | 74 × 33 | F · 24px / 600 |
| chart-bar5 | block | 501, 452 | 47 × 130 | #202020 |
| chart-day5 | text | 487, 596 | 74 × 33 | S · 24px / 600 |
| chart-bar6 | block | 580, 533 | 47 × 49 | #202020 |
| chart-day6 | text | 566, 596 | 75 × 33 | S · 24px / 600 |
| books-finished-card | block | 30, 644 | 305 × 144 | #FAFAF7 |
| books-finished-icon | icon | 45, 659 | 32 × 32 | finished · Finished book |
| books-finished-label | text | 86, 654 | 236 × 42 | Finished · 25px / 600 |
| books-finished-value | text | 45, 698 | 275 × 57 | 3 · 46px / 700 |
| books-finished-detail | text | 45, 753 | 275 × 28 | books · 22px / 400 |
| pages-card | block | 349, 644 | 305 × 144 | #FAFAF7 |
| pages-icon | icon | 364, 659 | 33 × 32 | book · Book |
| pages-label | text | 405, 654 | 237 × 42 | Pages read · 25px / 600 |
| pages-value | text | 364, 698 | 275 × 57 | 1 842 · 46px / 700 |
| avg-session-card | block | 30, 805 | 305 × 144 | #FAFAF7 |
| avg-session-icon | icon | 45, 820 | 32 × 33 | clock · Time |
| avg-session-label | text | 86, 815 | 236 × 42 | Avg. session · 25px / 600 |
| avg-session-value | text | 45, 859 | 275 × 57 | 38 m · 46px / 700 |
| record-card | block | 349, 805 | 305 × 144 | #FAFAF7 |
| record-icon | icon | 364, 820 | 33 × 33 | streak · Reading streak |
| record-label | text | 405, 815 | 237 × 42 | Best streak · 25px / 600 |
| record-value | text | 364, 859 | 275 × 57 | 24 d · 46px / 700 |
| goal-symbol | icon | 30, 989 | 32 × 32 | goal · Annual goal |
| goal-note | text | 74, 979 | 580 × 54 | Annual goal · 34 / 52 · 29px / 600 |
| goal-stat-progress-track | block | 30, 1048 | 624 × 9 | #D6D6D2 |
| goal-stat-progress-fill | block | 30, 1048 | 408 × 9 | #202020 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 30, 59, 94, 95 | Return to previous screen and focus |
| 2 | period-0 | 30, 164, 208, 94 | Select Week; preserve view and filter |
| 3 | period-1 | 238, 164, 208, 94 | Select Month; preserve view and filter |
| 4 | period-2 | 446, 164, 208, 94 | Select Year; preserve view and filter |

### METALIO / FR

[Visual](../visual-mockups/metalio/fr/04-statistics.svg) · [Exact JSON geometry](../technical-layouts/metalio/fr/04-statistics.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Batterie |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| header-back-icon | icon | 53, 89 | 33 × 32 | back · Retour |
| screen-title | text | 129, 64 | 525 × 69 | Statistiques · 50px / 700 |
| period-bg-0 | block | 32, 164 | 203 × 94 | #202020 |
| period-text-0 | text | 38, 171 | 191 × 79 | Semaine · 26px / 700 |
| period-bg-1 | block | 240, 164 | 204 × 94 | #FAFAF7 |
| period-text-1 | text | 247, 171 | 190 × 79 | Mois · 26px / 600 |
| period-bg-2 | block | 449, 164 | 203 × 94 | #FAFAF7 |
| period-text-2 | text | 455, 171 | 191 × 79 | Année · 26px / 600 |
| total | text | 30, 284 | 421 × 94 | 5 h 28 · 74px / 700 |
| total-label | text | 30, 380 | 421 × 43 | Temps de lecture · 30px / 400 |
| average | text | 461, 294 | 193 × 59 | 47 m · 43px / 700 |
| average-label | text | 434, 361 | 220 × 37 | Moyenne / jour · 25px / 400 |
| chart-axis | block | 87, 582 | 567 × 3 | #B8B8B8 |
| chart-y0 | text | 30, 569 | 49 × 28 | 0 · 21px / 400 |
| chart-y1 | text | 30, 524 | 49 × 29 | 30 · 21px / 400 |
| chart-grid1 | block | 87, 538 | 567 × 2 | #D6D6D2 |
| chart-y2 | text | 30, 480 | 49 × 28 | 60 · 21px / 400 |
| chart-grid2 | block | 87, 493 | 567 × 3 | #D6D6D2 |
| chart-y3 | text | 30, 435 | 49 × 28 | 90 · 21px / 400 |
| chart-grid3 | block | 87, 449 | 567 × 2 | #D6D6D2 |
| chart-bar0 | block | 104, 532 | 47 × 50 | #202020 |
| chart-day0 | text | 90, 596 | 75 × 33 | L · 24px / 600 |
| chart-bar1 | block | 183, 515 | 47 × 67 | #202020 |
| chart-day1 | text | 170, 596 | 74 × 33 | M · 24px / 600 |
| chart-bar2 | block | 263, 541 | 47 × 41 | #202020 |
| chart-day2 | text | 249, 596 | 74 × 33 | M · 24px / 600 |
| chart-bar3 | block | 342, 495 | 47 × 87 | #202020 |
| chart-day3 | text | 328, 596 | 75 × 33 | J · 24px / 600 |
| chart-bar4 | block | 421, 521 | 47 × 61 | #202020 |
| chart-day4 | text | 408, 596 | 74 × 33 | V · 24px / 600 |
| chart-bar5 | block | 501, 452 | 47 × 130 | #202020 |
| chart-day5 | text | 487, 596 | 74 × 33 | S · 24px / 600 |
| chart-bar6 | block | 580, 533 | 47 × 49 | #202020 |
| chart-day6 | text | 566, 596 | 75 × 33 | D · 24px / 600 |
| books-finished-card | block | 30, 644 | 305 × 144 | #FAFAF7 |
| books-finished-icon | icon | 45, 659 | 32 × 32 | finished · Livre terminé |
| books-finished-label | text | 86, 654 | 236 × 42 | Terminés · 25px / 600 |
| books-finished-value | text | 45, 698 | 275 × 57 | 3 · 46px / 700 |
| books-finished-detail | text | 45, 753 | 275 × 28 | livres · 22px / 400 |
| pages-card | block | 349, 644 | 305 × 144 | #FAFAF7 |
| pages-icon | icon | 364, 659 | 33 × 32 | book · Livre |
| pages-label | text | 405, 654 | 237 × 42 | Pages lues · 25px / 600 |
| pages-value | text | 364, 698 | 275 × 57 | 1 842 · 46px / 700 |
| avg-session-card | block | 30, 805 | 305 × 144 | #FAFAF7 |
| avg-session-icon | icon | 45, 820 | 32 × 33 | clock · Durée |
| avg-session-label | text | 86, 815 | 236 × 42 | Session moy. · 25px / 600 |
| avg-session-value | text | 45, 859 | 275 × 57 | 38 m · 46px / 700 |
| record-card | block | 349, 805 | 305 × 144 | #FAFAF7 |
| record-icon | icon | 364, 820 | 33 × 33 | streak · Série |
| record-label | text | 405, 815 | 237 × 42 | Record · 25px / 600 |
| record-value | text | 364, 859 | 275 × 57 | 24 d · 46px / 700 |
| goal-symbol | icon | 30, 989 | 32 × 32 | goal · Objectif |
| goal-note | text | 74, 979 | 580 × 54 | Objectif annuel · 34 / 52 · 29px / 600 |
| goal-stat-progress-track | block | 30, 1048 | 624 × 9 | #D6D6D2 |
| goal-stat-progress-fill | block | 30, 1048 | 408 × 9 | #202020 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 30, 59, 94, 95 | Return to previous screen and focus |
| 2 | period-0 | 30, 164, 208, 94 | Select Semaine; preserve view and filter |
| 3 | period-1 | 238, 164, 208, 94 | Select Mois; preserve view and filter |
| 4 | period-2 | 446, 164, 208, 94 | Select Année; preserve view and filter |


## Acceptance

Compare exact device and language fixtures against R3, then check large UI scale, long text, normal/empty/error states, touch and physical controls. Use current data and existing capabilities; no runtime SVG renderer or new framebuffer. Report cumulative flash, RAM/PSRAM, render and refresh deltas, preserve OTA margin. Simulator is not hardware proof. Any significant deviation requires explicit justification and approval. See [acceptance](../visual-acceptance.md).
