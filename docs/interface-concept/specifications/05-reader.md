# Reading / Lecture — R3

**Status:** approved visual direction, vector reference, implementation and physical validation pending. Mockups contain fictional test data. English and French only. Actual feature availability gates actions.

## Design and behavior

No decorative transparency, no mandatory persistent footer while reading. Panel overlays lower area and restores exact book page on close. Each action opens existing reader control. Existing advanced features remain available. Position label is not a seek action unless underlying navigation supports it.

## States and constraints

No frontlight: hide/disable with reason; no sync: disable; larger fonts paginate panel; all reader settings retained; focus returns correctly.

No additional state artwork in this revision; state behavior above remains mandatory.

## Exact placement and hit map

Every native rectangle below is derived from the corresponding visual source and recorded in JSON; coordinates are top-left, pixels, right/bottom exclusive. Text sizes are target em sizes, not measured glyph heights. Baselines, alignment, fill, corner radii and icon IDs are in JSON. The renderer must use actual font metrics, wrap or paginate instead of clipping; no unapproved aesthetic simplification. Focus order is the listed logical order, and physical mappings must follow existing device capabilities. All normal targets ≥76 reference units except the explicit compact keyboard. Parent blocks and text/icon rectangles are not additional touch actions.

### A4 / EN

[Visual](../visual-mockups/a4/en/05-reader.svg) · [Exact JSON geometry](../technical-layouts/a4/en/05-reader.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| reader-chapter | text | 24, 18 | 504 × 43 | Chapter 18 · 21px / 600 |
| reader-header-rule | block | 24, 68 | 504 × 2 | #B8B8B8 |
| reader-book-heading | text | 32, 90 | 488 × 90 | The Typographer’s / Apprentice · 36px / 700 |
| reader-line0 | text | 32, 192 | 488 × 36 | The light crossed the window · 28px / 400 |
| reader-line1 | text | 32, 230 | 488 × 36 | in a silence almost unreal. · 28px / 400 |
| reader-line2 | text | 32, 268 | 488 × 36 | The stars remained still. · 28px / 400 |
| reader-panel | block | 0, 320 | 552 × 448 | #FAFAF7 |
| reader-menu-title | text | 24, 330 | 380 × 70 | Reading · 39px / 700 |
| reader-close-icon | icon | 477, 346 | 26 × 26 | close · Close |
| reader-action0-bg | block | 24, 406 | 246 × 76 | #FAFAF7 |
| reader-action0-icon | icon | 38, 431 | 26 × 26 | font · Typography |
| reader-action0-label | text | 72, 410 | 188 × 68 | Font · 23px / 600 |
| reader-action1-bg | block | 282, 406 | 246 × 76 | #FAFAF7 |
| reader-action1-icon | icon | 296, 431 | 26 × 26 | layout · Page layout |
| reader-action1-label | text | 330, 410 | 188 × 68 | Layout · 23px / 600 |
| reader-action2-bg | block | 24, 486 | 246 × 76 | #FAFAF7 |
| reader-action2-icon | icon | 38, 511 | 26 × 26 | light · Frontlight |
| reader-action2-label | text | 72, 490 | 188 × 68 | Brightness · 23px / 600 |
| reader-action3-bg | block | 282, 486 | 246 × 76 | #FAFAF7 |
| reader-action3-icon | icon | 296, 511 | 26 × 26 | refresh · Refresh display |
| reader-action3-label | text | 330, 490 | 188 × 68 | Refresh · 23px / 600 |
| reader-action4-bg | block | 24, 566 | 246 × 76 | #FAFAF7 |
| reader-action4-icon | icon | 38, 591 | 26 × 26 | chapters · Chapters |
| reader-action4-label | text | 72, 570 | 188 × 68 | Chapters · 23px / 600 |
| reader-action5-bg | block | 282, 566 | 246 × 76 | #FAFAF7 |
| reader-action5-icon | icon | 296, 591 | 26 × 26 | bookmark · Bookmark |
| reader-action5-label | text | 330, 570 | 188 × 68 | Bookmarks · 23px / 600 |
| reader-action6-bg | block | 24, 646 | 246 × 76 | #FAFAF7 |
| reader-action6-icon | icon | 38, 671 | 26 × 26 | dictionary · Dictionary |
| reader-action6-label | text | 72, 650 | 188 × 68 | Dictionary · 23px / 600 |
| reader-action7-bg | block | 282, 646 | 246 × 76 | #FAFAF7 |
| reader-action7-icon | icon | 296, 671 | 26 × 26 | sync · Synchronize |
| reader-action7-label | text | 330, 650 | 188 × 68 | Sync · 23px / 600 |
| reader-position | text | 24, 733 | 504 × 30 | Position in book · 64% · 20px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | close-panel | 452, 322, 76, 76 | Close and restore exact reader page |
| 2 | reader-action0 | 24, 406, 246, 76 | Open existing font controls; preserve reading position |
| 3 | reader-action1 | 282, 406, 246, 76 | Open existing layout controls; preserve reading position |
| 4 | reader-action2 | 24, 486, 246, 76 | Open existing light controls; preserve reading position |
| 5 | reader-action3 | 282, 486, 246, 76 | Open existing refresh controls; preserve reading position |
| 6 | reader-action4 | 24, 566, 246, 76 | Open existing chapters controls; preserve reading position |
| 7 | reader-action5 | 282, 566, 246, 76 | Open existing bookmark controls; preserve reading position |
| 8 | reader-action6 | 24, 646, 246, 76 | Open existing dictionary controls; preserve reading position |
| 9 | reader-action7 | 282, 646, 246, 76 | Open existing sync controls; preserve reading position |

### A4 / FR

[Visual](../visual-mockups/a4/fr/05-reader.svg) · [Exact JSON geometry](../technical-layouts/a4/fr/05-reader.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| reader-chapter | text | 24, 18 | 504 × 43 | Chapitre 18 · 21px / 600 |
| reader-header-rule | block | 24, 68 | 504 × 2 | #B8B8B8 |
| reader-book-heading | text | 32, 90 | 488 × 90 | The Typographer’s / Apprentice · 36px / 700 |
| reader-line0 | text | 32, 192 | 488 × 36 | La lumière traversait la vitre · 28px / 400 |
| reader-line1 | text | 32, 230 | 488 × 36 | dans un silence presque irréel. · 28px / 400 |
| reader-line2 | text | 32, 268 | 488 × 36 | Les étoiles restaient immobiles. · 28px / 400 |
| reader-panel | block | 0, 320 | 552 × 448 | #FAFAF7 |
| reader-menu-title | text | 24, 330 | 380 × 70 | Lecture · 39px / 700 |
| reader-close-icon | icon | 477, 346 | 26 × 26 | close · Fermer |
| reader-action0-bg | block | 24, 406 | 246 × 76 | #FAFAF7 |
| reader-action0-icon | icon | 38, 431 | 26 × 26 | font · Police |
| reader-action0-label | text | 72, 410 | 188 × 68 | Police · 23px / 600 |
| reader-action1-bg | block | 282, 406 | 246 × 76 | #FAFAF7 |
| reader-action1-icon | icon | 296, 431 | 26 × 26 | layout · Disposition |
| reader-action1-label | text | 330, 410 | 188 × 68 | Disposition · 23px / 600 |
| reader-action2-bg | block | 24, 486 | 246 × 76 | #FAFAF7 |
| reader-action2-icon | icon | 38, 511 | 26 × 26 | light · Éclairage |
| reader-action2-label | text | 72, 490 | 188 × 68 | Éclairage · 23px / 600 |
| reader-action3-bg | block | 282, 486 | 246 × 76 | #FAFAF7 |
| reader-action3-icon | icon | 296, 511 | 26 × 26 | refresh · Rafraîchir l’écran |
| reader-action3-label | text | 330, 490 | 188 × 68 | Rafraîchir · 23px / 600 |
| reader-action4-bg | block | 24, 566 | 246 × 76 | #FAFAF7 |
| reader-action4-icon | icon | 38, 591 | 26 × 26 | chapters · Chapitres |
| reader-action4-label | text | 72, 570 | 188 × 68 | Chapitres · 23px / 600 |
| reader-action5-bg | block | 282, 566 | 246 × 76 | #FAFAF7 |
| reader-action5-icon | icon | 296, 591 | 26 × 26 | bookmark · Signet |
| reader-action5-label | text | 330, 570 | 188 × 68 | Signets · 23px / 600 |
| reader-action6-bg | block | 24, 646 | 246 × 76 | #FAFAF7 |
| reader-action6-icon | icon | 38, 671 | 26 × 26 | dictionary · Dictionnaire |
| reader-action6-label | text | 72, 650 | 188 × 68 | Dictionnaire · 23px / 600 |
| reader-action7-bg | block | 282, 646 | 246 × 76 | #FAFAF7 |
| reader-action7-icon | icon | 296, 671 | 26 × 26 | sync · Synchroniser |
| reader-action7-label | text | 330, 650 | 188 × 68 | Synchro · 23px / 600 |
| reader-position | text | 24, 733 | 504 × 30 | Position dans le livre · 64% · 20px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | close-panel | 452, 322, 76, 76 | Close and restore exact reader page |
| 2 | reader-action0 | 24, 406, 246, 76 | Open existing font controls; preserve reading position |
| 3 | reader-action1 | 282, 406, 246, 76 | Open existing layout controls; preserve reading position |
| 4 | reader-action2 | 24, 486, 246, 76 | Open existing light controls; preserve reading position |
| 5 | reader-action3 | 282, 486, 246, 76 | Open existing refresh controls; preserve reading position |
| 6 | reader-action4 | 24, 566, 246, 76 | Open existing chapters controls; preserve reading position |
| 7 | reader-action5 | 282, 566, 246, 76 | Open existing bookmark controls; preserve reading position |
| 8 | reader-action6 | 24, 646, 246, 76 | Open existing dictionary controls; preserve reading position |
| 9 | reader-action7 | 282, 646, 246, 76 | Open existing sync controls; preserve reading position |

### METALIO / EN

[Visual](../visual-mockups/metalio/en/05-reader.svg) · [Exact JSON geometry](../technical-layouts/metalio/en/05-reader.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| reader-chapter | text | 30, 22 | 624 × 54 | Chapter 18 · 26px / 600 |
| reader-header-rule | block | 30, 84 | 624 × 3 | #B8B8B8 |
| reader-book-heading | text | 40, 112 | 604 × 111 | The Typographer’s / Apprentice · 45px / 700 |
| reader-line0 | text | 40, 238 | 604 × 45 | The light crossed the window · 35px / 400 |
| reader-line1 | text | 40, 285 | 604 × 45 | in a silence almost unreal. · 35px / 400 |
| reader-line2 | text | 40, 332 | 604 × 45 | The stars remained still. · 35px / 400 |
| reader-panel | block | 0, 661 | 684 × 555 | #FAFAF7 |
| reader-menu-title | text | 30, 673 | 471 × 87 | Reading · 48px / 700 |
| reader-close-icon | icon | 591, 693 | 32 × 32 | close · Close |
| reader-action0-bg | block | 30, 767 | 305 × 95 | #FAFAF7 |
| reader-action0-icon | icon | 47, 798 | 32 × 33 | font · Typography |
| reader-action0-label | text | 89, 772 | 233 × 85 | Font · 29px / 600 |
| reader-action1-bg | block | 349, 767 | 305 × 95 | #FAFAF7 |
| reader-action1-icon | icon | 367, 798 | 32 × 33 | layout · Page layout |
| reader-action1-label | text | 409, 772 | 233 × 85 | Layout · 29px / 600 |
| reader-action2-bg | block | 30, 867 | 305 × 94 | #FAFAF7 |
| reader-action2-icon | icon | 47, 898 | 32 × 32 | light · Frontlight |
| reader-action2-label | text | 89, 872 | 233 × 84 | Brightness · 29px / 600 |
| reader-action3-bg | block | 349, 867 | 305 × 94 | #FAFAF7 |
| reader-action3-icon | icon | 367, 898 | 32 × 32 | refresh · Refresh display |
| reader-action3-label | text | 409, 872 | 233 × 84 | Refresh · 29px / 600 |
| reader-action4-bg | block | 30, 966 | 305 × 94 | #FAFAF7 |
| reader-action4-icon | icon | 47, 997 | 32 × 32 | chapters · Chapters |
| reader-action4-label | text | 89, 971 | 233 × 84 | Chapters · 29px / 600 |
| reader-action5-bg | block | 349, 966 | 305 × 94 | #FAFAF7 |
| reader-action5-icon | icon | 367, 997 | 32 × 32 | bookmark · Bookmark |
| reader-action5-label | text | 409, 971 | 233 × 84 | Bookmarks · 29px / 600 |
| reader-action6-bg | block | 30, 1065 | 305 × 94 | #FAFAF7 |
| reader-action6-icon | icon | 47, 1096 | 32 × 32 | dictionary · Dictionary |
| reader-action6-label | text | 89, 1070 | 233 × 84 | Dictionary · 29px / 600 |
| reader-action7-bg | block | 349, 1065 | 305 × 94 | #FAFAF7 |
| reader-action7-icon | icon | 367, 1096 | 32 × 32 | sync · Synchronize |
| reader-action7-label | text | 409, 1070 | 233 × 84 | Sync · 29px / 600 |
| reader-position | text | 30, 1173 | 624 × 37 | Position in book · 64% · 25px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | close-panel | 560, 663, 94, 95 | Close and restore exact reader page |
| 2 | reader-action0 | 30, 767, 305, 95 | Open existing font controls; preserve reading position |
| 3 | reader-action1 | 349, 767, 305, 95 | Open existing layout controls; preserve reading position |
| 4 | reader-action2 | 30, 867, 305, 94 | Open existing light controls; preserve reading position |
| 5 | reader-action3 | 349, 867, 305, 94 | Open existing refresh controls; preserve reading position |
| 6 | reader-action4 | 30, 966, 305, 94 | Open existing chapters controls; preserve reading position |
| 7 | reader-action5 | 349, 966, 305, 94 | Open existing bookmark controls; preserve reading position |
| 8 | reader-action6 | 30, 1065, 305, 94 | Open existing dictionary controls; preserve reading position |
| 9 | reader-action7 | 349, 1065, 305, 94 | Open existing sync controls; preserve reading position |

### METALIO / FR

[Visual](../visual-mockups/metalio/fr/05-reader.svg) · [Exact JSON geometry](../technical-layouts/metalio/fr/05-reader.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| reader-chapter | text | 30, 22 | 624 × 54 | Chapitre 18 · 26px / 600 |
| reader-header-rule | block | 30, 84 | 624 × 3 | #B8B8B8 |
| reader-book-heading | text | 40, 112 | 604 × 111 | The Typographer’s / Apprentice · 45px / 700 |
| reader-line0 | text | 40, 238 | 604 × 45 | La lumière traversait la vitre · 35px / 400 |
| reader-line1 | text | 40, 285 | 604 × 45 | dans un silence presque irréel. · 35px / 400 |
| reader-line2 | text | 40, 332 | 604 × 45 | Les étoiles restaient immobiles. · 35px / 400 |
| reader-panel | block | 0, 661 | 684 × 555 | #FAFAF7 |
| reader-menu-title | text | 30, 673 | 471 × 87 | Lecture · 48px / 700 |
| reader-close-icon | icon | 591, 693 | 32 × 32 | close · Fermer |
| reader-action0-bg | block | 30, 767 | 305 × 95 | #FAFAF7 |
| reader-action0-icon | icon | 47, 798 | 32 × 33 | font · Police |
| reader-action0-label | text | 89, 772 | 233 × 85 | Police · 29px / 600 |
| reader-action1-bg | block | 349, 767 | 305 × 95 | #FAFAF7 |
| reader-action1-icon | icon | 367, 798 | 32 × 33 | layout · Disposition |
| reader-action1-label | text | 409, 772 | 233 × 85 | Disposition · 29px / 600 |
| reader-action2-bg | block | 30, 867 | 305 × 94 | #FAFAF7 |
| reader-action2-icon | icon | 47, 898 | 32 × 32 | light · Éclairage |
| reader-action2-label | text | 89, 872 | 233 × 84 | Éclairage · 29px / 600 |
| reader-action3-bg | block | 349, 867 | 305 × 94 | #FAFAF7 |
| reader-action3-icon | icon | 367, 898 | 32 × 32 | refresh · Rafraîchir l’écran |
| reader-action3-label | text | 409, 872 | 233 × 84 | Rafraîchir · 29px / 600 |
| reader-action4-bg | block | 30, 966 | 305 × 94 | #FAFAF7 |
| reader-action4-icon | icon | 47, 997 | 32 × 32 | chapters · Chapitres |
| reader-action4-label | text | 89, 971 | 233 × 84 | Chapitres · 29px / 600 |
| reader-action5-bg | block | 349, 966 | 305 × 94 | #FAFAF7 |
| reader-action5-icon | icon | 367, 997 | 32 × 32 | bookmark · Signet |
| reader-action5-label | text | 409, 971 | 233 × 84 | Signets · 29px / 600 |
| reader-action6-bg | block | 30, 1065 | 305 × 94 | #FAFAF7 |
| reader-action6-icon | icon | 47, 1096 | 32 × 32 | dictionary · Dictionnaire |
| reader-action6-label | text | 89, 1070 | 233 × 84 | Dictionnaire · 29px / 600 |
| reader-action7-bg | block | 349, 1065 | 305 × 94 | #FAFAF7 |
| reader-action7-icon | icon | 367, 1096 | 32 × 32 | sync · Synchroniser |
| reader-action7-label | text | 409, 1070 | 233 × 84 | Synchro · 29px / 600 |
| reader-position | text | 30, 1173 | 624 × 37 | Position dans le livre · 64% · 25px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | close-panel | 560, 663, 94, 95 | Close and restore exact reader page |
| 2 | reader-action0 | 30, 767, 305, 95 | Open existing font controls; preserve reading position |
| 3 | reader-action1 | 349, 767, 305, 95 | Open existing layout controls; preserve reading position |
| 4 | reader-action2 | 30, 867, 305, 94 | Open existing light controls; preserve reading position |
| 5 | reader-action3 | 349, 867, 305, 94 | Open existing refresh controls; preserve reading position |
| 6 | reader-action4 | 30, 966, 305, 94 | Open existing chapters controls; preserve reading position |
| 7 | reader-action5 | 349, 966, 305, 94 | Open existing bookmark controls; preserve reading position |
| 8 | reader-action6 | 30, 1065, 305, 94 | Open existing dictionary controls; preserve reading position |
| 9 | reader-action7 | 349, 1065, 305, 94 | Open existing sync controls; preserve reading position |


## Acceptance

Compare exact device and language fixtures against R3, then check large UI scale, long text, normal/empty/error states, touch and physical controls. Use current data and existing capabilities; no runtime SVG renderer or new framebuffer. Report cumulative flash, RAM/PSRAM, render and refresh deltas, preserve OTA margin. Simulator is not hardware proof. Any significant deviation requires explicit justification and approval. See [acceptance](../visual-acceptance.md).
