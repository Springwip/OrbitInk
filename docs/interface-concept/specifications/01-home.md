# My reading / Mes lectures — R3

**Status:** approved visual direction, vector reference, implementation and physical validation pending. Mockups contain fictional test data. English and French only. Actual feature availability gates actions.

## Design and behavior

Resume book at exact position; preserve custom widget pages; show real progress, weekly reading, streak and annual goal when available. Entire dark book card is one action; Resume is its visual label, not a second hitbox. Secondary metrics open actual statistics; sync header invokes existing sync.

## States and constraints

No book: clear Open library action; zero activity shows 0, unknown dash; unconfigured goal not fabricated; offline shows last known sync; long titles two lines and ellipsis; preserve custom pages.

Additional rendered state studies: empty, offline (both applicable devices and languages). All other applicable states must be captured in simulator acceptance.

## Exact placement and hit map

Every native rectangle below is derived from the corresponding visual source and recorded in JSON; coordinates are top-left, pixels, right/bottom exclusive. Text sizes are target em sizes, not measured glyph heights. Baselines, alignment, fill, corner radii and icon IDs are in JSON. The renderer must use actual font metrics, wrap or paginate instead of clipping; no unapproved aesthetic simplification. Focus order is the listed logical order, and physical mappings must follow existing device capabilities. All normal targets ≥76 reference units except the explicit compact keyboard. Parent blocks and text/icon rectangles are not additional touch actions.

### A4 / EN

[Visual](../visual-mockups/a4/en/01-home.svg) · [Exact JSON geometry](../technical-layouts/a4/en/01-home.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Battery |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| screen-title | text | 24, 52 | 416 × 55 | My reading · 40px / 700 |
| screen-subtitle | text | 24, 106 | 504 × 25 | Good afternoon · 19px / 400 |
| header-action-icon | icon | 477, 74 | 26 × 26 | sync · Synchronize |
| resume-card | block | 24, 142 | 504 × 220 | #202020 |
| active-cover | block | 38, 155 | 132 × 194 | #242424 |
| active-cover-illustration | cover artwork | 44, 161 | 120 × 182 |  |
| active-cover-cover-title | text | 43, 163 | 122 × 40 | KERNING / & LIGATURE · 14px / 700 |
| active-cover-cover-author | text | 42, 325 | 124 × 19 | A. WATT · 11px / 400 |
| resume-kicker | text | 184, 154 | 330 × 25 | READING · 18px / 600 |
| book-title | text | 184, 181 | 330 × 67 | Kerning & Ligature / Edge Cases · 30px / 700 |
| book-author | text | 184, 249 | 330 × 29 | Avery Watt · 22px / 400 |
| book-progress-track | block | 184, 285 | 266 × 7 | #626262 |
| book-progress-fill | block | 184, 285 | 170 × 7 | #FFFFFF |
| book-percent | text | 454, 273 | 60 × 32 | 64% · 22px / 700 |
| resume-pill | block | 184, 310 | 166 × 36 | #FFFFFF |
| resume-play | icon | 195, 318 | 20 × 20 | play · Play |
| resume-caption | text | 221, 310 | 121 × 36 | Resume · 19px / 700 |
| time-remaining | text | 358, 307 | 156 × 42 | 3 h 12 left · 19px / 400 |
| week-card | block | 24, 374 | 246 × 120 | #FAFAF7 |
| week-icon | icon | 36, 386 | 26 × 26 | calendar · Calendar |
| week-label | text | 69, 382 | 191 × 34 | This week · 20px / 600 |
| week-value | text | 36, 417 | 222 × 46 | 5 h 28 · 37px / 700 |
| week-bar0 | block | 187, 472 | 6 × 10 | #202020 |
| week-bar1 | block | 197, 464 | 6 × 18 | #202020 |
| week-bar2 | block | 207, 469 | 6 × 13 | #202020 |
| week-bar3 | block | 217, 458 | 6 × 24 | #202020 |
| week-bar4 | block | 227, 447 | 6 × 35 | #202020 |
| week-bar5 | block | 237, 468 | 6 × 14 | #202020 |
| week-bar6 | block | 247, 474 | 6 × 8 | #202020 |
| streak-card | block | 282, 374 | 246 × 120 | #FAFAF7 |
| streak-icon | icon | 294, 386 | 26 × 26 | streak · Reading streak |
| streak-label | text | 327, 382 | 191 × 34 | Streak · 20px / 600 |
| streak-value | text | 294, 417 | 222 × 46 | 7 days · 37px / 700 |
| streak-dot0 | indicator | 295, 469 | 11 × 11 |  |
| streak-dot1 | indicator | 315, 469 | 11 × 11 |  |
| streak-dot2 | indicator | 335, 469 | 11 × 11 |  |
| streak-dot3 | indicator | 355, 469 | 11 × 11 |  |
| streak-dot4 | indicator | 375, 469 | 11 × 11 |  |
| streak-dot5 | indicator | 395, 469 | 11 × 11 |  |
| streak-dot6 | indicator | 415, 469 | 11 × 11 |  |
| goal-card | block | 24, 506 | 504 × 108 | #FAFAF7 |
| goal-icon | icon | 36, 518 | 26 × 26 | goal · Annual goal |
| goal-label | text | 70, 513 | 440 × 33 | Annual goal · 22px / 600 |
| goal-value | text | 36, 548 | 400 × 31 | 34 of 52 books · 27px / 700 |
| goal-percent | text | 441, 548 | 73 × 31 | 65% · 24px / 700 |
| goal-progress-track | block | 36, 592 | 478 × 7 | #D6D6D2 |
| goal-progress-fill | block | 36, 592 | 313 × 7 | #202020 |
| sync-status-icon | icon | 24, 635 | 26 × 26 | success · Success |
| sync-status | text | 60, 630 | 468 × 39 | Last sync · Today, 13:58 · 21px / 400 |
| nav-rule | block | 24, 688 | 504 × 2 | #B8B8B8 |
| nav-active-0 | block | 67, 689 | 40 × 3 | #202020 |
| nav-icon-0 | icon | 74, 701 | 26 × 26 | home · Home |
| nav-label-0 | text | 26, 732 | 122 × 29 | Home · 19px / 700 |
| nav-icon-1 | icon | 200, 701 | 26 × 26 | library · Library |
| nav-label-1 | text | 152, 732 | 122 × 29 | Library · 19px / 400 |
| nav-icon-2 | icon | 326, 701 | 26 × 26 | catalog · BookOrbit catalog |
| nav-label-2 | text | 278, 732 | 122 × 29 | BookOrbit · 19px / 400 |
| nav-icon-3 | icon | 452, 701 | 26 × 26 | settings · Settings |
| nav-label-3 | text | 404, 732 | 122 × 29 | Settings · 19px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-action | 452, 48, 76, 76 | Trigger existing BookOrbit synchronization; display actual outcome |
| 2 | resume | 24, 142, 504, 220 | Open active book at persisted position; pill is decorative within this hit rectangle |
| 3 | week | 24, 374, 246, 120 | Open reading statistics week view |
| 4 | streak | 282, 374, 246, 120 | Open reading statistics streak detail if supported, otherwise statistics |
| 5 | annual-goal | 24, 506, 504, 108 | Open existing goal detail/settings if supported; otherwise read-only |
| 6 | nav-home | 24, 688, 126, 80 | Navigate to home; retain previous destination state |
| 7 | nav-library | 150, 688, 126, 80 | Navigate to library; retain previous destination state |
| 8 | nav-catalog | 276, 688, 126, 80 | Navigate to catalog; retain previous destination state |
| 9 | nav-settings | 402, 688, 126, 80 | Navigate to settings; retain previous destination state |

### A4 / FR

[Visual](../visual-mockups/a4/fr/01-home.svg) · [Exact JSON geometry](../technical-layouts/a4/fr/01-home.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Batterie |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| screen-title | text | 24, 52 | 416 × 55 | Mes lectures · 40px / 700 |
| screen-subtitle | text | 24, 106 | 504 × 25 | Bon après-midi · 19px / 400 |
| header-action-icon | icon | 477, 74 | 26 × 26 | sync · Synchroniser |
| resume-card | block | 24, 142 | 504 × 220 | #202020 |
| active-cover | block | 38, 155 | 132 × 194 | #242424 |
| active-cover-illustration | cover artwork | 44, 161 | 120 × 182 |  |
| active-cover-cover-title | text | 43, 163 | 122 × 40 | KERNING / & LIGATURE · 14px / 700 |
| active-cover-cover-author | text | 42, 325 | 124 × 19 | A. WATT · 11px / 400 |
| resume-kicker | text | 184, 154 | 330 × 25 | EN COURS · 18px / 600 |
| book-title | text | 184, 181 | 330 × 67 | Kerning & Ligature / Edge Cases · 30px / 700 |
| book-author | text | 184, 249 | 330 × 29 | Avery Watt · 22px / 400 |
| book-progress-track | block | 184, 285 | 266 × 7 | #626262 |
| book-progress-fill | block | 184, 285 | 170 × 7 | #FFFFFF |
| book-percent | text | 454, 273 | 60 × 32 | 64% · 22px / 700 |
| resume-pill | block | 184, 310 | 166 × 36 | #FFFFFF |
| resume-play | icon | 195, 318 | 20 × 20 | play · Lecture |
| resume-caption | text | 221, 310 | 121 × 36 | Reprendre · 19px / 700 |
| time-remaining | text | 358, 307 | 156 × 42 | Reste 3 h 12 · 19px / 400 |
| week-card | block | 24, 374 | 246 × 120 | #FAFAF7 |
| week-icon | icon | 36, 386 | 26 × 26 | calendar · Calendrier |
| week-label | text | 69, 382 | 191 × 34 | Cette semaine · 20px / 600 |
| week-value | text | 36, 417 | 222 × 46 | 5 h 28 · 37px / 700 |
| week-bar0 | block | 187, 472 | 6 × 10 | #202020 |
| week-bar1 | block | 197, 464 | 6 × 18 | #202020 |
| week-bar2 | block | 207, 469 | 6 × 13 | #202020 |
| week-bar3 | block | 217, 458 | 6 × 24 | #202020 |
| week-bar4 | block | 227, 447 | 6 × 35 | #202020 |
| week-bar5 | block | 237, 468 | 6 × 14 | #202020 |
| week-bar6 | block | 247, 474 | 6 × 8 | #202020 |
| streak-card | block | 282, 374 | 246 × 120 | #FAFAF7 |
| streak-icon | icon | 294, 386 | 26 × 26 | streak · Série |
| streak-label | text | 327, 382 | 191 × 34 | Série · 20px / 600 |
| streak-value | text | 294, 417 | 222 × 46 | 7 jours · 37px / 700 |
| streak-dot0 | indicator | 295, 469 | 11 × 11 |  |
| streak-dot1 | indicator | 315, 469 | 11 × 11 |  |
| streak-dot2 | indicator | 335, 469 | 11 × 11 |  |
| streak-dot3 | indicator | 355, 469 | 11 × 11 |  |
| streak-dot4 | indicator | 375, 469 | 11 × 11 |  |
| streak-dot5 | indicator | 395, 469 | 11 × 11 |  |
| streak-dot6 | indicator | 415, 469 | 11 × 11 |  |
| goal-card | block | 24, 506 | 504 × 108 | #FAFAF7 |
| goal-icon | icon | 36, 518 | 26 × 26 | goal · Objectif |
| goal-label | text | 70, 513 | 440 × 33 | Objectif annuel · 22px / 600 |
| goal-value | text | 36, 548 | 400 × 31 | 34 / 52 livres · 27px / 700 |
| goal-percent | text | 441, 548 | 73 × 31 | 65% · 24px / 700 |
| goal-progress-track | block | 36, 592 | 478 × 7 | #D6D6D2 |
| goal-progress-fill | block | 36, 592 | 313 × 7 | #202020 |
| sync-status-icon | icon | 24, 635 | 26 × 26 | success · Réussite |
| sync-status | text | 60, 630 | 468 × 39 | Dernière synchro · 13:58 · 21px / 400 |
| nav-rule | block | 24, 688 | 504 × 2 | #B8B8B8 |
| nav-active-0 | block | 67, 689 | 40 × 3 | #202020 |
| nav-icon-0 | icon | 74, 701 | 26 × 26 | home · Accueil |
| nav-label-0 | text | 26, 732 | 122 × 29 | Accueil · 19px / 700 |
| nav-icon-1 | icon | 200, 701 | 26 × 26 | library · Bibliothèque |
| nav-label-1 | text | 152, 732 | 122 × 29 | Livres · 19px / 400 |
| nav-icon-2 | icon | 326, 701 | 26 × 26 | catalog · Catalogue BookOrbit |
| nav-label-2 | text | 278, 732 | 122 × 29 | BookOrbit · 19px / 400 |
| nav-icon-3 | icon | 452, 701 | 26 × 26 | settings · Réglages |
| nav-label-3 | text | 404, 732 | 122 × 29 | Réglages · 19px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-action | 452, 48, 76, 76 | Trigger existing BookOrbit synchronization; display actual outcome |
| 2 | resume | 24, 142, 504, 220 | Open active book at persisted position; pill is decorative within this hit rectangle |
| 3 | week | 24, 374, 246, 120 | Open reading statistics week view |
| 4 | streak | 282, 374, 246, 120 | Open reading statistics streak detail if supported, otherwise statistics |
| 5 | annual-goal | 24, 506, 504, 108 | Open existing goal detail/settings if supported; otherwise read-only |
| 6 | nav-home | 24, 688, 126, 80 | Navigate to home; retain previous destination state |
| 7 | nav-library | 150, 688, 126, 80 | Navigate to library; retain previous destination state |
| 8 | nav-catalog | 276, 688, 126, 80 | Navigate to catalog; retain previous destination state |
| 9 | nav-settings | 402, 688, 126, 80 | Navigate to settings; retain previous destination state |

### METALIO / EN

[Visual](../visual-mockups/metalio/en/01-home.svg) · [Exact JSON geometry](../technical-layouts/metalio/en/01-home.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Battery |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| screen-title | text | 30, 64 | 515 × 69 | My reading · 50px / 700 |
| screen-subtitle | text | 30, 131 | 624 × 31 | Good afternoon · 24px / 400 |
| header-action-icon | icon | 591, 92 | 32 × 32 | sync · Synchronize |
| resume-card | block | 30, 176 | 624 × 273 | #202020 |
| active-cover | block | 47, 192 | 164 × 240 | #242424 |
| active-cover-illustration | cover artwork | 55, 200 | 148 × 225 |  |
| active-cover-cover-title | text | 53, 202 | 151 × 50 | KERNING / & LIGATURE · 17px / 700 |
| active-cover-cover-author | text | 52, 403 | 154 × 23 | A. WATT · 14px / 400 |
| resume-kicker | text | 228, 191 | 409 × 31 | READING · 22px / 600 |
| book-title | text | 228, 224 | 409 × 83 | Kerning & Ligature / Edge Cases · 37px / 700 |
| book-author | text | 228, 309 | 409 × 35 | Avery Watt · 27px / 400 |
| book-progress-track | block | 228, 353 | 330 × 9 | #626262 |
| book-progress-fill | block | 228, 353 | 211 × 9 | #FFFFFF |
| book-percent | text | 563, 338 | 74 × 40 | 64% · 27px / 700 |
| resume-pill | block | 228, 384 | 206 × 45 | #FFFFFF |
| resume-play | icon | 242, 394 | 24 × 25 | play · Play |
| resume-caption | text | 274, 384 | 150 × 45 | Resume · 24px / 700 |
| time-remaining | text | 444, 380 | 193 × 52 | 3 h 12 left · 24px / 400 |
| week-card | block | 30, 463 | 305 × 149 | #FAFAF7 |
| week-icon | icon | 45, 478 | 32 × 33 | calendar · Calendar |
| week-label | text | 86, 473 | 236 × 42 | This week · 25px / 600 |
| week-value | text | 45, 517 | 275 × 57 | 5 h 28 · 46px / 700 |
| week-bar0 | block | 232, 585 | 7 × 12 | #202020 |
| week-bar1 | block | 244, 575 | 8 × 22 | #202020 |
| week-bar2 | block | 257, 581 | 7 × 16 | #202020 |
| week-bar3 | block | 269, 568 | 7 × 29 | #202020 |
| week-bar4 | block | 281, 554 | 8 × 43 | #202020 |
| week-bar5 | block | 294, 580 | 7 × 17 | #202020 |
| week-bar6 | block | 306, 587 | 8 × 10 | #202020 |
| streak-card | block | 349, 463 | 305 × 149 | #FAFAF7 |
| streak-icon | icon | 364, 478 | 33 × 33 | streak · Reading streak |
| streak-label | text | 405, 473 | 237 × 42 | Streak · 25px / 600 |
| streak-value | text | 364, 517 | 275 × 57 | 7 days · 46px / 700 |
| streak-dot0 | indicator | 366, 581 | 13 × 14 |  |
| streak-dot1 | indicator | 390, 581 | 14 × 14 |  |
| streak-dot2 | indicator | 415, 581 | 14 × 14 |  |
| streak-dot3 | indicator | 440, 581 | 14 × 14 |  |
| streak-dot4 | indicator | 465, 581 | 13 × 14 |  |
| streak-dot5 | indicator | 489, 581 | 14 × 14 |  |
| streak-dot6 | indicator | 514, 581 | 14 × 14 |  |
| goal-card | block | 30, 627 | 624 × 134 | #FAFAF7 |
| goal-icon | icon | 45, 642 | 32 × 32 | goal · Annual goal |
| goal-label | text | 87, 636 | 545 × 41 | Annual goal · 27px / 600 |
| goal-value | text | 45, 679 | 495 × 38 | 34 of 52 books · 33px / 700 |
| goal-percent | text | 546, 679 | 91 × 38 | 65% · 30px / 700 |
| goal-progress-track | block | 45, 734 | 592 × 8 | #D6D6D2 |
| goal-progress-fill | block | 45, 734 | 387 × 8 | #202020 |
| also-reading-label | text | 30, 784 | 624 × 50 | Also reading · 33px / 700 |
| also-cover0 | block | 30, 850 | 59 × 84 | #DFDFDA |
| also-cover0-illustration | cover artwork | 37, 857 | 45 × 70 |  |
| also-cover0-cover-title | text | 36, 860 | 47 × 24 | LA SAGA / TOME 1 · 6px / 700 |
| also-cover0-cover-author | text | 35, 905 | 49 × 23 | AUTEUR TEST · 5px / 400 |
| also-title0 | text | 105, 851 | 484 × 37 | La Saga, tome 1 · 31px / 600 |
| also-author0 | text | 105, 893 | 484 × 34 | Auteur Test · 100% · 25px / 400 |
| also-chevron0 | icon | 615, 876 | 32 × 32 | chevron_right · Next item |
| also-rule0 | block | 30, 941 | 624 × 2 | #B8B8B8 |
| also-cover1 | block | 30, 954 | 59 × 84 | #242424 |
| also-cover1-illustration | cover artwork | 37, 962 | 45 × 69 |  |
| also-cover1-cover-title | text | 36, 964 | 47 × 24 | LA SAGA / TOME 2 · 6px / 700 |
| also-cover1-cover-author | text | 35, 1009 | 49 × 23 | AUTEUR TEST · 5px / 400 |
| also-title1 | text | 105, 955 | 484 × 38 | La Saga, tome 2 · 31px / 600 |
| also-author1 | text | 105, 998 | 484 × 33 | Auteur Test · 12% · 25px / 400 |
| also-chevron1 | icon | 615, 980 | 32 × 32 | chevron_right · Next item |
| also-rule1 | block | 30, 1045 | 624 × 2 | #B8B8B8 |
| sync-status-icon | icon | 30, 1061 | 32 × 32 | success · Success |
| sync-status | text | 74, 1055 | 580 × 48 | Last sync · Today, 13:58 · 26px / 400 |
| nav-rule | block | 30, 1117 | 624 × 2 | #B8B8B8 |
| nav-active-0 | block | 83, 1118 | 50 × 4 | #202020 |
| nav-icon-0 | icon | 92, 1133 | 32 × 32 | home · Home |
| nav-label-0 | text | 32, 1171 | 151 × 36 | Home · 24px / 700 |
| nav-icon-1 | icon | 248, 1133 | 32 × 32 | library · Library |
| nav-label-1 | text | 188, 1171 | 152 × 36 | Library · 24px / 400 |
| nav-icon-2 | icon | 404, 1133 | 32 × 32 | catalog · BookOrbit catalog |
| nav-label-2 | text | 344, 1171 | 152 × 36 | BookOrbit · 24px / 400 |
| nav-icon-3 | icon | 560, 1133 | 32 × 32 | settings · Settings |
| nav-label-3 | text | 501, 1171 | 151 × 36 | Settings · 24px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-action | 560, 59, 94, 95 | Trigger existing BookOrbit synchronization; display actual outcome |
| 2 | resume | 30, 176, 624, 273 | Open active book at persisted position; pill is decorative within this hit rectangle |
| 3 | week | 30, 463, 305, 149 | Open reading statistics week view |
| 4 | streak | 349, 463, 305, 149 | Open reading statistics streak detail if supported, otherwise statistics |
| 5 | annual-goal | 30, 627, 624, 134 | Open existing goal detail/settings if supported; otherwise read-only |
| 6 | also-book0 | 30, 846, 624, 95 | Open selected book at saved position |
| 7 | also-book1 | 30, 950, 624, 95 | Open selected book at saved position |
| 8 | nav-home | 30, 1117, 156, 99 | Navigate to home; retain previous destination state |
| 9 | nav-library | 186, 1117, 156, 99 | Navigate to library; retain previous destination state |
| 10 | nav-catalog | 342, 1117, 156, 99 | Navigate to catalog; retain previous destination state |
| 11 | nav-settings | 498, 1117, 156, 99 | Navigate to settings; retain previous destination state |

### METALIO / FR

[Visual](../visual-mockups/metalio/fr/01-home.svg) · [Exact JSON geometry](../technical-layouts/metalio/fr/01-home.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Batterie |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| screen-title | text | 30, 64 | 515 × 69 | Mes lectures · 50px / 700 |
| screen-subtitle | text | 30, 131 | 624 × 31 | Bon après-midi · 24px / 400 |
| header-action-icon | icon | 591, 92 | 32 × 32 | sync · Synchroniser |
| resume-card | block | 30, 176 | 624 × 273 | #202020 |
| active-cover | block | 47, 192 | 164 × 240 | #242424 |
| active-cover-illustration | cover artwork | 55, 200 | 148 × 225 |  |
| active-cover-cover-title | text | 53, 202 | 151 × 50 | KERNING / & LIGATURE · 17px / 700 |
| active-cover-cover-author | text | 52, 403 | 154 × 23 | A. WATT · 14px / 400 |
| resume-kicker | text | 228, 191 | 409 × 31 | EN COURS · 22px / 600 |
| book-title | text | 228, 224 | 409 × 83 | Kerning & Ligature / Edge Cases · 37px / 700 |
| book-author | text | 228, 309 | 409 × 35 | Avery Watt · 27px / 400 |
| book-progress-track | block | 228, 353 | 330 × 9 | #626262 |
| book-progress-fill | block | 228, 353 | 211 × 9 | #FFFFFF |
| book-percent | text | 563, 338 | 74 × 40 | 64% · 27px / 700 |
| resume-pill | block | 228, 384 | 206 × 45 | #FFFFFF |
| resume-play | icon | 242, 394 | 24 × 25 | play · Lecture |
| resume-caption | text | 274, 384 | 150 × 45 | Reprendre · 24px / 700 |
| time-remaining | text | 444, 380 | 193 × 52 | Reste 3 h 12 · 24px / 400 |
| week-card | block | 30, 463 | 305 × 149 | #FAFAF7 |
| week-icon | icon | 45, 478 | 32 × 33 | calendar · Calendrier |
| week-label | text | 86, 473 | 236 × 42 | Cette semaine · 25px / 600 |
| week-value | text | 45, 517 | 275 × 57 | 5 h 28 · 46px / 700 |
| week-bar0 | block | 232, 585 | 7 × 12 | #202020 |
| week-bar1 | block | 244, 575 | 8 × 22 | #202020 |
| week-bar2 | block | 257, 581 | 7 × 16 | #202020 |
| week-bar3 | block | 269, 568 | 7 × 29 | #202020 |
| week-bar4 | block | 281, 554 | 8 × 43 | #202020 |
| week-bar5 | block | 294, 580 | 7 × 17 | #202020 |
| week-bar6 | block | 306, 587 | 8 × 10 | #202020 |
| streak-card | block | 349, 463 | 305 × 149 | #FAFAF7 |
| streak-icon | icon | 364, 478 | 33 × 33 | streak · Série |
| streak-label | text | 405, 473 | 237 × 42 | Série · 25px / 600 |
| streak-value | text | 364, 517 | 275 × 57 | 7 jours · 46px / 700 |
| streak-dot0 | indicator | 366, 581 | 13 × 14 |  |
| streak-dot1 | indicator | 390, 581 | 14 × 14 |  |
| streak-dot2 | indicator | 415, 581 | 14 × 14 |  |
| streak-dot3 | indicator | 440, 581 | 14 × 14 |  |
| streak-dot4 | indicator | 465, 581 | 13 × 14 |  |
| streak-dot5 | indicator | 489, 581 | 14 × 14 |  |
| streak-dot6 | indicator | 514, 581 | 14 × 14 |  |
| goal-card | block | 30, 627 | 624 × 134 | #FAFAF7 |
| goal-icon | icon | 45, 642 | 32 × 32 | goal · Objectif |
| goal-label | text | 87, 636 | 545 × 41 | Objectif annuel · 27px / 600 |
| goal-value | text | 45, 679 | 495 × 38 | 34 / 52 livres · 33px / 700 |
| goal-percent | text | 546, 679 | 91 × 38 | 65% · 30px / 700 |
| goal-progress-track | block | 45, 734 | 592 × 8 | #D6D6D2 |
| goal-progress-fill | block | 45, 734 | 387 × 8 | #202020 |
| also-reading-label | text | 30, 784 | 624 × 50 | Autres lectures · 33px / 700 |
| also-cover0 | block | 30, 850 | 59 × 84 | #DFDFDA |
| also-cover0-illustration | cover artwork | 37, 857 | 45 × 70 |  |
| also-cover0-cover-title | text | 36, 860 | 47 × 24 | LA SAGA / TOME 1 · 6px / 700 |
| also-cover0-cover-author | text | 35, 905 | 49 × 23 | AUTEUR TEST · 5px / 400 |
| also-title0 | text | 105, 851 | 484 × 37 | La Saga, tome 1 · 31px / 600 |
| also-author0 | text | 105, 893 | 484 × 34 | Auteur Test · 100% · 25px / 400 |
| also-chevron0 | icon | 615, 876 | 32 × 32 | chevron_right · Élément suivant |
| also-rule0 | block | 30, 941 | 624 × 2 | #B8B8B8 |
| also-cover1 | block | 30, 954 | 59 × 84 | #242424 |
| also-cover1-illustration | cover artwork | 37, 962 | 45 × 69 |  |
| also-cover1-cover-title | text | 36, 964 | 47 × 24 | LA SAGA / TOME 2 · 6px / 700 |
| also-cover1-cover-author | text | 35, 1009 | 49 × 23 | AUTEUR TEST · 5px / 400 |
| also-title1 | text | 105, 955 | 484 × 38 | La Saga, tome 2 · 31px / 600 |
| also-author1 | text | 105, 998 | 484 × 33 | Auteur Test · 12% · 25px / 400 |
| also-chevron1 | icon | 615, 980 | 32 × 32 | chevron_right · Élément suivant |
| also-rule1 | block | 30, 1045 | 624 × 2 | #B8B8B8 |
| sync-status-icon | icon | 30, 1061 | 32 × 32 | success · Réussite |
| sync-status | text | 74, 1055 | 580 × 48 | Dernière synchro · 13:58 · 26px / 400 |
| nav-rule | block | 30, 1117 | 624 × 2 | #B8B8B8 |
| nav-active-0 | block | 83, 1118 | 50 × 4 | #202020 |
| nav-icon-0 | icon | 92, 1133 | 32 × 32 | home · Accueil |
| nav-label-0 | text | 32, 1171 | 151 × 36 | Accueil · 24px / 700 |
| nav-icon-1 | icon | 248, 1133 | 32 × 32 | library · Bibliothèque |
| nav-label-1 | text | 188, 1171 | 152 × 36 | Livres · 24px / 400 |
| nav-icon-2 | icon | 404, 1133 | 32 × 32 | catalog · Catalogue BookOrbit |
| nav-label-2 | text | 344, 1171 | 152 × 36 | BookOrbit · 24px / 400 |
| nav-icon-3 | icon | 560, 1133 | 32 × 32 | settings · Réglages |
| nav-label-3 | text | 501, 1171 | 151 × 36 | Réglages · 24px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-action | 560, 59, 94, 95 | Trigger existing BookOrbit synchronization; display actual outcome |
| 2 | resume | 30, 176, 624, 273 | Open active book at persisted position; pill is decorative within this hit rectangle |
| 3 | week | 30, 463, 305, 149 | Open reading statistics week view |
| 4 | streak | 349, 463, 305, 149 | Open reading statistics streak detail if supported, otherwise statistics |
| 5 | annual-goal | 30, 627, 624, 134 | Open existing goal detail/settings if supported; otherwise read-only |
| 6 | also-book0 | 30, 846, 624, 95 | Open selected book at saved position |
| 7 | also-book1 | 30, 950, 624, 95 | Open selected book at saved position |
| 8 | nav-home | 30, 1117, 156, 99 | Navigate to home; retain previous destination state |
| 9 | nav-library | 186, 1117, 156, 99 | Navigate to library; retain previous destination state |
| 10 | nav-catalog | 342, 1117, 156, 99 | Navigate to catalog; retain previous destination state |
| 11 | nav-settings | 498, 1117, 156, 99 | Navigate to settings; retain previous destination state |


## Acceptance

Compare exact device and language fixtures against R3, then check large UI scale, long text, normal/empty/error states, touch and physical controls. Use current data and existing capabilities; no runtime SVG renderer or new framebuffer. Report cumulative flash, RAM/PSRAM, render and refresh deltas, preserve OTA margin. Simulator is not hardware proof. Any significant deviation requires explicit justification and approval. See [acceptance](../visual-acceptance.md).
