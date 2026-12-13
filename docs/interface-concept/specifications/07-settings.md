# Settings / Réglages — R3

**Status:** approved visual direction, vector reference, implementation and physical validation pending. Mockups contain fictional test data. English and French only. Actual feature availability gates actions.

## Design and behavior

Category rows preserve every existing setting in subsections. Tap or physical confirm opens category; back preserves position. Hide unsupported hardware controls, no removed options.

## States and constraints

Unsupported options hidden/disabled; long translations wrap; reset confirmation; large scale paginate.

No additional state artwork in this revision; state behavior above remains mandatory.

## Exact placement and hit map

Every native rectangle below is derived from the corresponding visual source and recorded in JSON; coordinates are top-left, pixels, right/bottom exclusive. Text sizes are target em sizes, not measured glyph heights. Baselines, alignment, fill, corner radii and icon IDs are in JSON. The renderer must use actual font metrics, wrap or paginate instead of clipping; no unapproved aesthetic simplification. Focus order is the listed logical order, and physical mappings must follow existing device capabilities. All normal targets ≥76 reference units except the explicit compact keyboard. Parent blocks and text/icon rectangles are not additional touch actions.

### A4 / EN

[Visual](../visual-mockups/a4/en/07-settings.svg) · [Exact JSON geometry](../technical-layouts/a4/en/07-settings.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Battery |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| screen-title | text | 24, 52 | 504 × 55 | Settings · 40px / 700 |
| screen-subtitle | text | 24, 106 | 504 × 25 | Personalization · 19px / 400 |
| setting0-icon | icon | 28, 169 | 26 × 26 | display · Display |
| setting0-title | text | 70, 149 | 410 × 33 | Display · 26px / 700 |
| setting0-sub | text | 70, 184 | 410 × 31 | Theme, screen, frontlight · 19px / 400 |
| setting0-chevron | icon | 496, 169 | 26 × 26 | chevron_right · Next item |
| setting0-rule | block | 24, 218 | 504 × 2 | #B8B8B8 |
| setting1-icon | icon | 28, 245 | 26 × 26 | book · Book |
| setting1-title | text | 70, 225 | 410 × 33 | Reading · 26px / 700 |
| setting1-sub | text | 70, 260 | 410 × 31 | Font, layout, dictionary · 19px / 400 |
| setting1-chevron | icon | 496, 245 | 26 × 26 | chevron_right · Next item |
| setting1-rule | block | 24, 294 | 504 × 2 | #B8B8B8 |
| setting2-icon | icon | 28, 321 | 26 × 26 | controls · Controls |
| setting2-title | text | 70, 301 | 410 × 33 | Controls · 26px / 700 |
| setting2-sub | text | 70, 336 | 410 × 31 | Buttons, touch, gestures · 19px / 400 |
| setting2-chevron | icon | 496, 321 | 26 × 26 | chevron_right · Next item |
| setting2-rule | block | 24, 370 | 504 × 2 | #B8B8B8 |
| setting3-icon | icon | 28, 397 | 26 × 26 | sync · Synchronize |
| setting3-title | text | 70, 377 | 410 × 33 | BookOrbit · 26px / 700 |
| setting3-sub | text | 70, 412 | 410 × 31 | Account, library, sync · 19px / 400 |
| setting3-chevron | icon | 496, 397 | 26 × 26 | chevron_right · Next item |
| setting3-rule | block | 24, 446 | 504 × 2 | #B8B8B8 |
| setting4-icon | icon | 28, 473 | 26 × 26 | settings · Settings |
| setting4-title | text | 70, 453 | 410 × 33 | System · 26px / 700 |
| setting4-sub | text | 70, 488 | 410 × 31 | Language, time, storage · 19px / 400 |
| setting4-chevron | icon | 496, 473 | 26 × 26 | chevron_right · Next item |
| setting4-rule | block | 24, 522 | 504 × 2 | #B8B8B8 |
| setting5-icon | icon | 28, 549 | 26 × 26 | diagnostics · Diagnostics |
| setting5-title | text | 70, 529 | 410 × 33 | Diagnostics · 26px / 700 |
| setting5-sub | text | 70, 564 | 410 × 31 | Memory, logs, tests · 19px / 400 |
| setting5-chevron | icon | 496, 549 | 26 × 26 | chevron_right · Next item |
| setting5-rule | block | 24, 598 | 504 × 2 | #B8B8B8 |
| setting6-icon | icon | 28, 625 | 26 × 26 | info · About |
| setting6-title | text | 70, 605 | 410 × 33 | About · 26px / 700 |
| setting6-sub | text | 70, 640 | 410 × 31 | Firmware and updates · 19px / 400 |
| setting6-chevron | icon | 496, 625 | 26 × 26 | chevron_right · Next item |
| setting6-rule | block | 24, 674 | 504 × 2 | #B8B8B8 |
| nav-rule | block | 24, 688 | 504 × 2 | #B8B8B8 |
| nav-icon-0 | icon | 74, 701 | 26 × 26 | home · Home |
| nav-label-0 | text | 26, 732 | 122 × 29 | Home · 19px / 400 |
| nav-icon-1 | icon | 200, 701 | 26 × 26 | library · Library |
| nav-label-1 | text | 152, 732 | 122 × 29 | Library · 19px / 400 |
| nav-icon-2 | icon | 326, 701 | 26 × 26 | catalog · BookOrbit catalog |
| nav-label-2 | text | 278, 732 | 122 × 29 | BookOrbit · 19px / 400 |
| nav-active-3 | block | 445, 689 | 40 × 3 | #202020 |
| nav-icon-3 | icon | 452, 701 | 26 × 26 | settings · Settings |
| nav-label-3 | text | 404, 732 | 122 × 29 | Settings · 19px / 700 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | setting0 | 24, 144, 504, 76 | Open existing display settings subsection |
| 2 | setting1 | 24, 220, 504, 76 | Open existing book settings subsection |
| 3 | setting2 | 24, 296, 504, 76 | Open existing controls settings subsection |
| 4 | setting3 | 24, 372, 504, 76 | Open existing sync settings subsection |
| 5 | setting4 | 24, 448, 504, 76 | Open existing settings settings subsection |
| 6 | setting5 | 24, 524, 504, 76 | Open existing diagnostics settings subsection |
| 7 | setting6 | 24, 600, 504, 76 | Open existing info settings subsection |
| 8 | nav-home | 24, 688, 126, 80 | Navigate to home; retain previous destination state |
| 9 | nav-library | 150, 688, 126, 80 | Navigate to library; retain previous destination state |
| 10 | nav-catalog | 276, 688, 126, 80 | Navigate to catalog; retain previous destination state |
| 11 | nav-settings | 402, 688, 126, 80 | Navigate to settings; retain previous destination state |

### A4 / FR

[Visual](../visual-mockups/a4/fr/07-settings.svg) · [Exact JSON geometry](../technical-layouts/a4/fr/07-settings.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Batterie |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| screen-title | text | 24, 52 | 504 × 55 | Réglages · 40px / 700 |
| screen-subtitle | text | 24, 106 | 504 × 25 | Personnalisation · 19px / 400 |
| setting0-icon | icon | 28, 169 | 26 × 26 | display · Affichage |
| setting0-title | text | 70, 149 | 410 × 33 | Affichage · 26px / 700 |
| setting0-sub | text | 70, 184 | 410 × 31 | Thème, écran, éclairage · 19px / 400 |
| setting0-chevron | icon | 496, 169 | 26 × 26 | chevron_right · Élément suivant |
| setting0-rule | block | 24, 218 | 504 × 2 | #B8B8B8 |
| setting1-icon | icon | 28, 245 | 26 × 26 | book · Livre |
| setting1-title | text | 70, 225 | 410 × 33 | Lecture · 26px / 700 |
| setting1-sub | text | 70, 260 | 410 × 31 | Police, mise en page, dico · 19px / 400 |
| setting1-chevron | icon | 496, 245 | 26 × 26 | chevron_right · Élément suivant |
| setting1-rule | block | 24, 294 | 504 × 2 | #B8B8B8 |
| setting2-icon | icon | 28, 321 | 26 × 26 | controls · Commandes |
| setting2-title | text | 70, 301 | 410 × 33 | Commandes · 26px / 700 |
| setting2-sub | text | 70, 336 | 410 × 31 | Boutons, tactile, gestes · 19px / 400 |
| setting2-chevron | icon | 496, 321 | 26 × 26 | chevron_right · Élément suivant |
| setting2-rule | block | 24, 370 | 504 × 2 | #B8B8B8 |
| setting3-icon | icon | 28, 397 | 26 × 26 | sync · Synchroniser |
| setting3-title | text | 70, 377 | 410 × 33 | BookOrbit · 26px / 700 |
| setting3-sub | text | 70, 412 | 410 × 31 | Compte, bibliothèque, synchro · 19px / 400 |
| setting3-chevron | icon | 496, 397 | 26 × 26 | chevron_right · Élément suivant |
| setting3-rule | block | 24, 446 | 504 × 2 | #B8B8B8 |
| setting4-icon | icon | 28, 473 | 26 × 26 | settings · Réglages |
| setting4-title | text | 70, 453 | 410 × 33 | Système · 26px / 700 |
| setting4-sub | text | 70, 488 | 410 × 31 | Langue, heure, stockage · 19px / 400 |
| setting4-chevron | icon | 496, 473 | 26 × 26 | chevron_right · Élément suivant |
| setting4-rule | block | 24, 522 | 504 × 2 | #B8B8B8 |
| setting5-icon | icon | 28, 549 | 26 × 26 | diagnostics · Diagnostics |
| setting5-title | text | 70, 529 | 410 × 33 | Diagnostics · 26px / 700 |
| setting5-sub | text | 70, 564 | 410 × 31 | Mémoire, journaux, tests · 19px / 400 |
| setting5-chevron | icon | 496, 549 | 26 × 26 | chevron_right · Élément suivant |
| setting5-rule | block | 24, 598 | 504 × 2 | #B8B8B8 |
| setting6-icon | icon | 28, 625 | 26 × 26 | info · À propos |
| setting6-title | text | 70, 605 | 410 × 33 | À propos · 26px / 700 |
| setting6-sub | text | 70, 640 | 410 × 31 | Firmware et mises à jour · 19px / 400 |
| setting6-chevron | icon | 496, 625 | 26 × 26 | chevron_right · Élément suivant |
| setting6-rule | block | 24, 674 | 504 × 2 | #B8B8B8 |
| nav-rule | block | 24, 688 | 504 × 2 | #B8B8B8 |
| nav-icon-0 | icon | 74, 701 | 26 × 26 | home · Accueil |
| nav-label-0 | text | 26, 732 | 122 × 29 | Accueil · 19px / 400 |
| nav-icon-1 | icon | 200, 701 | 26 × 26 | library · Bibliothèque |
| nav-label-1 | text | 152, 732 | 122 × 29 | Livres · 19px / 400 |
| nav-icon-2 | icon | 326, 701 | 26 × 26 | catalog · Catalogue BookOrbit |
| nav-label-2 | text | 278, 732 | 122 × 29 | BookOrbit · 19px / 400 |
| nav-active-3 | block | 445, 689 | 40 × 3 | #202020 |
| nav-icon-3 | icon | 452, 701 | 26 × 26 | settings · Réglages |
| nav-label-3 | text | 404, 732 | 122 × 29 | Réglages · 19px / 700 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | setting0 | 24, 144, 504, 76 | Open existing display settings subsection |
| 2 | setting1 | 24, 220, 504, 76 | Open existing book settings subsection |
| 3 | setting2 | 24, 296, 504, 76 | Open existing controls settings subsection |
| 4 | setting3 | 24, 372, 504, 76 | Open existing sync settings subsection |
| 5 | setting4 | 24, 448, 504, 76 | Open existing settings settings subsection |
| 6 | setting5 | 24, 524, 504, 76 | Open existing diagnostics settings subsection |
| 7 | setting6 | 24, 600, 504, 76 | Open existing info settings subsection |
| 8 | nav-home | 24, 688, 126, 80 | Navigate to home; retain previous destination state |
| 9 | nav-library | 150, 688, 126, 80 | Navigate to library; retain previous destination state |
| 10 | nav-catalog | 276, 688, 126, 80 | Navigate to catalog; retain previous destination state |
| 11 | nav-settings | 402, 688, 126, 80 | Navigate to settings; retain previous destination state |

### METALIO / EN

[Visual](../visual-mockups/metalio/en/07-settings.svg) · [Exact JSON geometry](../technical-layouts/metalio/en/07-settings.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Battery |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| screen-title | text | 30, 64 | 624 × 69 | Settings · 50px / 700 |
| screen-subtitle | text | 30, 131 | 624 × 31 | Personalization · 24px / 400 |
| setting0-icon | icon | 35, 209 | 32 × 33 | display · Display |
| setting0-title | text | 87, 185 | 508 × 41 | Display · 32px / 700 |
| setting0-sub | text | 87, 228 | 508 × 38 | Theme, screen, frontlight · 24px / 400 |
| setting0-chevron | icon | 615, 209 | 32 × 33 | chevron_right · Next item |
| setting0-rule | block | 30, 270 | 624 × 3 | #B8B8B8 |
| setting1-icon | icon | 35, 304 | 32 × 32 | book · Book |
| setting1-title | text | 87, 279 | 508 × 41 | Reading · 32px / 700 |
| setting1-sub | text | 87, 322 | 508 × 39 | Font, layout, dictionary · 24px / 400 |
| setting1-chevron | icon | 615, 304 | 32 × 32 | chevron_right · Next item |
| setting1-rule | block | 30, 364 | 624 × 3 | #B8B8B8 |
| setting2-icon | icon | 35, 398 | 32 × 32 | controls · Controls |
| setting2-title | text | 87, 373 | 508 × 41 | Controls · 32px / 700 |
| setting2-sub | text | 87, 416 | 508 × 39 | Buttons, touch, gestures · 24px / 400 |
| setting2-chevron | icon | 615, 398 | 32 × 32 | chevron_right · Next item |
| setting2-rule | block | 30, 458 | 624 × 3 | #B8B8B8 |
| setting3-icon | icon | 35, 492 | 32 × 32 | sync · Synchronize |
| setting3-title | text | 87, 467 | 508 × 41 | BookOrbit · 32px / 700 |
| setting3-sub | text | 87, 511 | 508 × 38 | Account, library, sync · 24px / 400 |
| setting3-chevron | icon | 615, 492 | 32 × 32 | chevron_right · Next item |
| setting3-rule | block | 30, 553 | 624 × 2 | #B8B8B8 |
| setting4-icon | icon | 35, 586 | 32 × 32 | settings · Settings |
| setting4-title | text | 87, 561 | 508 × 41 | System · 32px / 700 |
| setting4-sub | text | 87, 605 | 508 × 38 | Language, time, storage · 24px / 400 |
| setting4-chevron | icon | 615, 586 | 32 × 32 | chevron_right · Next item |
| setting4-rule | block | 30, 647 | 624 × 2 | #B8B8B8 |
| setting5-icon | icon | 35, 680 | 32 × 33 | diagnostics · Diagnostics |
| setting5-title | text | 87, 656 | 508 × 40 | Diagnostics · 32px / 700 |
| setting5-sub | text | 87, 699 | 508 × 38 | Memory, logs, tests · 24px / 400 |
| setting5-chevron | icon | 615, 680 | 32 × 33 | chevron_right · Next item |
| setting5-rule | block | 30, 741 | 624 × 2 | #B8B8B8 |
| setting6-icon | icon | 35, 774 | 32 × 33 | info · About |
| setting6-title | text | 87, 750 | 508 × 41 | About · 32px / 700 |
| setting6-sub | text | 87, 793 | 508 × 38 | Firmware and updates · 24px / 400 |
| setting6-chevron | icon | 615, 774 | 32 × 33 | chevron_right · Next item |
| setting6-rule | block | 30, 835 | 624 × 3 | #B8B8B8 |
| nav-rule | block | 30, 1117 | 624 × 2 | #B8B8B8 |
| nav-icon-0 | icon | 92, 1133 | 32 × 32 | home · Home |
| nav-label-0 | text | 32, 1171 | 151 × 36 | Home · 24px / 400 |
| nav-icon-1 | icon | 248, 1133 | 32 × 32 | library · Library |
| nav-label-1 | text | 188, 1171 | 152 × 36 | Library · 24px / 400 |
| nav-icon-2 | icon | 404, 1133 | 32 × 32 | catalog · BookOrbit catalog |
| nav-label-2 | text | 344, 1171 | 152 × 36 | BookOrbit · 24px / 400 |
| nav-active-3 | block | 551, 1118 | 50 × 4 | #202020 |
| nav-icon-3 | icon | 560, 1133 | 32 × 32 | settings · Settings |
| nav-label-3 | text | 501, 1171 | 151 × 36 | Settings · 24px / 700 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | setting0 | 30, 178, 624, 95 | Open existing display settings subsection |
| 2 | setting1 | 30, 273, 624, 94 | Open existing book settings subsection |
| 3 | setting2 | 30, 367, 624, 94 | Open existing controls settings subsection |
| 4 | setting3 | 30, 461, 624, 94 | Open existing sync settings subsection |
| 5 | setting4 | 30, 555, 624, 94 | Open existing settings settings subsection |
| 6 | setting5 | 30, 649, 624, 94 | Open existing diagnostics settings subsection |
| 7 | setting6 | 30, 743, 624, 95 | Open existing info settings subsection |
| 8 | nav-home | 30, 1117, 156, 99 | Navigate to home; retain previous destination state |
| 9 | nav-library | 186, 1117, 156, 99 | Navigate to library; retain previous destination state |
| 10 | nav-catalog | 342, 1117, 156, 99 | Navigate to catalog; retain previous destination state |
| 11 | nav-settings | 498, 1117, 156, 99 | Navigate to settings; retain previous destination state |

### METALIO / FR

[Visual](../visual-mockups/metalio/fr/07-settings.svg) · [Exact JSON geometry](../technical-layouts/metalio/fr/07-settings.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Batterie |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| screen-title | text | 30, 64 | 624 × 69 | Réglages · 50px / 700 |
| screen-subtitle | text | 30, 131 | 624 × 31 | Personnalisation · 24px / 400 |
| setting0-icon | icon | 35, 209 | 32 × 33 | display · Affichage |
| setting0-title | text | 87, 185 | 508 × 41 | Affichage · 32px / 700 |
| setting0-sub | text | 87, 228 | 508 × 38 | Thème, écran, éclairage · 24px / 400 |
| setting0-chevron | icon | 615, 209 | 32 × 33 | chevron_right · Élément suivant |
| setting0-rule | block | 30, 270 | 624 × 3 | #B8B8B8 |
| setting1-icon | icon | 35, 304 | 32 × 32 | book · Livre |
| setting1-title | text | 87, 279 | 508 × 41 | Lecture · 32px / 700 |
| setting1-sub | text | 87, 322 | 508 × 39 | Police, mise en page, dico · 24px / 400 |
| setting1-chevron | icon | 615, 304 | 32 × 32 | chevron_right · Élément suivant |
| setting1-rule | block | 30, 364 | 624 × 3 | #B8B8B8 |
| setting2-icon | icon | 35, 398 | 32 × 32 | controls · Commandes |
| setting2-title | text | 87, 373 | 508 × 41 | Commandes · 32px / 700 |
| setting2-sub | text | 87, 416 | 508 × 39 | Boutons, tactile, gestes · 24px / 400 |
| setting2-chevron | icon | 615, 398 | 32 × 32 | chevron_right · Élément suivant |
| setting2-rule | block | 30, 458 | 624 × 3 | #B8B8B8 |
| setting3-icon | icon | 35, 492 | 32 × 32 | sync · Synchroniser |
| setting3-title | text | 87, 467 | 508 × 41 | BookOrbit · 32px / 700 |
| setting3-sub | text | 87, 511 | 508 × 38 | Compte, bibliothèque, synchro · 24px / 400 |
| setting3-chevron | icon | 615, 492 | 32 × 32 | chevron_right · Élément suivant |
| setting3-rule | block | 30, 553 | 624 × 2 | #B8B8B8 |
| setting4-icon | icon | 35, 586 | 32 × 32 | settings · Réglages |
| setting4-title | text | 87, 561 | 508 × 41 | Système · 32px / 700 |
| setting4-sub | text | 87, 605 | 508 × 38 | Langue, heure, stockage · 24px / 400 |
| setting4-chevron | icon | 615, 586 | 32 × 32 | chevron_right · Élément suivant |
| setting4-rule | block | 30, 647 | 624 × 2 | #B8B8B8 |
| setting5-icon | icon | 35, 680 | 32 × 33 | diagnostics · Diagnostics |
| setting5-title | text | 87, 656 | 508 × 40 | Diagnostics · 32px / 700 |
| setting5-sub | text | 87, 699 | 508 × 38 | Mémoire, journaux, tests · 24px / 400 |
| setting5-chevron | icon | 615, 680 | 32 × 33 | chevron_right · Élément suivant |
| setting5-rule | block | 30, 741 | 624 × 2 | #B8B8B8 |
| setting6-icon | icon | 35, 774 | 32 × 33 | info · À propos |
| setting6-title | text | 87, 750 | 508 × 41 | À propos · 32px / 700 |
| setting6-sub | text | 87, 793 | 508 × 38 | Firmware et mises à jour · 24px / 400 |
| setting6-chevron | icon | 615, 774 | 32 × 33 | chevron_right · Élément suivant |
| setting6-rule | block | 30, 835 | 624 × 3 | #B8B8B8 |
| nav-rule | block | 30, 1117 | 624 × 2 | #B8B8B8 |
| nav-icon-0 | icon | 92, 1133 | 32 × 32 | home · Accueil |
| nav-label-0 | text | 32, 1171 | 151 × 36 | Accueil · 24px / 400 |
| nav-icon-1 | icon | 248, 1133 | 32 × 32 | library · Bibliothèque |
| nav-label-1 | text | 188, 1171 | 152 × 36 | Livres · 24px / 400 |
| nav-icon-2 | icon | 404, 1133 | 32 × 32 | catalog · Catalogue BookOrbit |
| nav-label-2 | text | 344, 1171 | 152 × 36 | BookOrbit · 24px / 400 |
| nav-active-3 | block | 551, 1118 | 50 × 4 | #202020 |
| nav-icon-3 | icon | 560, 1133 | 32 × 32 | settings · Réglages |
| nav-label-3 | text | 501, 1171 | 151 × 36 | Réglages · 24px / 700 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | setting0 | 30, 178, 624, 95 | Open existing display settings subsection |
| 2 | setting1 | 30, 273, 624, 94 | Open existing book settings subsection |
| 3 | setting2 | 30, 367, 624, 94 | Open existing controls settings subsection |
| 4 | setting3 | 30, 461, 624, 94 | Open existing sync settings subsection |
| 5 | setting4 | 30, 555, 624, 94 | Open existing settings settings subsection |
| 6 | setting5 | 30, 649, 624, 94 | Open existing diagnostics settings subsection |
| 7 | setting6 | 30, 743, 624, 95 | Open existing info settings subsection |
| 8 | nav-home | 30, 1117, 156, 99 | Navigate to home; retain previous destination state |
| 9 | nav-library | 186, 1117, 156, 99 | Navigate to library; retain previous destination state |
| 10 | nav-catalog | 342, 1117, 156, 99 | Navigate to catalog; retain previous destination state |
| 11 | nav-settings | 498, 1117, 156, 99 | Navigate to settings; retain previous destination state |


## Acceptance

Compare exact device and language fixtures against R3, then check large UI scale, long text, normal/empty/error states, touch and physical controls. Use current data and existing capabilities; no runtime SVG renderer or new framebuffer. Report cumulative flash, RAM/PSRAM, render and refresh deltas, preserve OTA margin. Simulator is not hardware proof. Any significant deviation requires explicit justification and approval. See [acceptance](../visual-acceptance.md).
