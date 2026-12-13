# BookOrbit / BookOrbit — R3

**Status:** approved visual direction, vector reference, implementation and physical validation pending. Mockups contain fictional test data. English and French only. Actual feature availability gates actions.

## Design and behavior

Search first, 2×2 category cards and recent books with separate download target. All other categories remain behind All categories; fetch only on demand or cached existing results. Never invent counts. Download and open use distinct targets.

## States and constraints

Offline cached content labelled; no account routes to setup; unknown counts dash; recent empty hides shelf; download progress/status replaces action without shifting adjacent row; retry failure.

Additional rendered state studies: offline (both applicable devices and languages). All other applicable states must be captured in simulator acceptance.

## Exact placement and hit map

Every native rectangle below is derived from the corresponding visual source and recorded in JSON; coordinates are top-left, pixels, right/bottom exclusive. Text sizes are target em sizes, not measured glyph heights. Baselines, alignment, fill, corner radii and icon IDs are in JSON. The renderer must use actual font metrics, wrap or paginate instead of clipping; no unapproved aesthetic simplification. Focus order is the listed logical order, and physical mappings must follow existing device capabilities. All normal targets ≥76 reference units except the explicit compact keyboard. Parent blocks and text/icon rectangles are not additional touch actions.

### A4 / EN

[Visual](../visual-mockups/a4/en/03-catalog.svg) · [Exact JSON geometry](../technical-layouts/a4/en/03-catalog.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Battery |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| screen-title | text | 24, 52 | 504 × 55 | BookOrbit · 40px / 700 |
| screen-subtitle | text | 24, 106 | 504 × 25 | Browse, discover, sync · 19px / 400 |
| catalog-search-bg | block | 24, 142 | 504 × 76 | #FAFAF7 |
| catalog-search-icon | icon | 38, 167 | 26 × 26 | search · Search |
| catalog-search-label | text | 72, 146 | 446 × 68 | Search the catalog · 23px / 600 |
| category-card0 | block | 24, 230 | 246 × 76 | #FAFAF7 |
| category-icon0 | icon | 36, 254 | 26 × 26 | authors · Authors |
| category-title0 | text | 72, 234 | 188 × 35 | Authors · 23px / 700 |
| category-count0 | text | 72, 270 | 145 × 29 | 248 · 19px / 400 |
| category-arrow0 | icon | 236, 273 | 20 × 20 | chevron_right · Next item |
| category-card1 | block | 282, 230 | 246 × 76 | #FAFAF7 |
| category-icon1 | icon | 294, 254 | 26 × 26 | series · Series |
| category-title1 | text | 330, 234 | 188 × 35 | Series · 23px / 700 |
| category-count1 | text | 330, 270 | 145 × 29 | 74 · 19px / 400 |
| category-arrow1 | icon | 494, 273 | 20 × 20 | chevron_right · Next item |
| category-card2 | block | 24, 318 | 246 × 76 | #FAFAF7 |
| category-icon2 | icon | 36, 342 | 26 × 26 | collections · Collections |
| category-title2 | text | 72, 322 | 188 × 35 | Collections · 23px / 700 |
| category-count2 | text | 72, 358 | 145 × 29 | 12 · 19px / 400 |
| category-arrow2 | icon | 236, 361 | 20 × 20 | chevron_right · Next item |
| category-card3 | block | 282, 318 | 246 × 76 | #FAFAF7 |
| category-icon3 | icon | 294, 342 | 26 × 26 | smartscopes · SmartScopes |
| category-title3 | text | 330, 322 | 188 × 35 | SmartScopes · 23px / 700 |
| category-count3 | text | 330, 358 | 145 × 29 | 6 · 19px / 400 |
| category-arrow3 | icon | 494, 361 | 20 × 20 | chevron_right · Next item |
| recent-heading | text | 24, 408 | 504 × 40 | Recently added · 28px / 700 |
| recent-cover0 | block | 24, 452 | 54 × 76 | #DFDFDA |
| recent-cover0-illustration | cover artwork | 30, 458 | 42 × 64 |  |
| recent-cover0-cover-title | text | 29, 460 | 44 × 22 | THE ELEMENTS / OF STYLE · 6px / 700 |
| recent-cover0-cover-author | text | 28, 504 | 46 × 19 | STRUNK · 5px / 400 |
| recent-title0 | text | 91, 456 | 343 × 32 | The Elements of Style · 24px / 700 |
| recent-author0 | text | 91, 490 | 343 × 28 | Strunk & White · 20px / 400 |
| download-bg0 | block | 452, 452 | 76 × 76 | #FAFAF7 |
| download-icon0 | icon | 477, 477 | 26 × 26 | download · Download |
| all-categories-bg | block | 24, 594 | 504 × 76 | #FAFAF7 |
| all-categories-icon | icon | 38, 619 | 26 × 26 | list · List view |
| all-categories-label | text | 72, 598 | 446 × 68 | All categories · 23px / 600 |
| nav-rule | block | 24, 688 | 504 × 2 | #B8B8B8 |
| nav-icon-0 | icon | 74, 701 | 26 × 26 | home · Home |
| nav-label-0 | text | 26, 732 | 122 × 29 | Home · 19px / 400 |
| nav-icon-1 | icon | 200, 701 | 26 × 26 | library · Library |
| nav-label-1 | text | 152, 732 | 122 × 29 | Library · 19px / 400 |
| nav-active-2 | block | 319, 689 | 40 × 3 | #202020 |
| nav-icon-2 | icon | 326, 701 | 26 × 26 | catalog · BookOrbit catalog |
| nav-label-2 | text | 278, 732 | 122 × 29 | BookOrbit · 19px / 700 |
| nav-icon-3 | icon | 452, 701 | 26 × 26 | settings · Settings |
| nav-label-3 | text | 404, 732 | 122 × 29 | Settings · 19px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | catalog-search | 24, 142, 504, 76 | Open existing remote search |
| 2 | category0 | 24, 230, 246, 76 | Open existing facet list; counts from response |
| 3 | category1 | 282, 230, 246, 76 | Open existing facet list; counts from response |
| 4 | category2 | 24, 318, 246, 76 | Open existing facet list; counts from response |
| 5 | category3 | 282, 318, 246, 76 | Open existing facet list; counts from response |
| 6 | recent-book0 | 24, 452, 416, 76 | Open existing book details |
| 7 | download0 | 452, 452, 76, 76 | Start verified existing transfer; replace with status during transfer |
| 8 | all-categories | 24, 594, 504, 76 | Open complete existing catalog root list |
| 9 | nav-home | 24, 688, 126, 80 | Navigate to home; retain previous destination state |
| 10 | nav-library | 150, 688, 126, 80 | Navigate to library; retain previous destination state |
| 11 | nav-catalog | 276, 688, 126, 80 | Navigate to catalog; retain previous destination state |
| 12 | nav-settings | 402, 688, 126, 80 | Navigate to settings; retain previous destination state |

### A4 / FR

[Visual](../visual-mockups/a4/fr/03-catalog.svg) · [Exact JSON geometry](../technical-layouts/a4/fr/03-catalog.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Batterie |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| screen-title | text | 24, 52 | 504 × 55 | BookOrbit · 40px / 700 |
| screen-subtitle | text | 24, 106 | 504 × 25 | Parcourir et synchroniser · 19px / 400 |
| catalog-search-bg | block | 24, 142 | 504 × 76 | #FAFAF7 |
| catalog-search-icon | icon | 38, 167 | 26 × 26 | search · Rechercher |
| catalog-search-label | text | 72, 146 | 446 × 68 | Rechercher un livre · 23px / 600 |
| category-card0 | block | 24, 230 | 246 × 76 | #FAFAF7 |
| category-icon0 | icon | 36, 254 | 26 × 26 | authors · Auteurs |
| category-title0 | text | 72, 234 | 188 × 35 | Auteurs · 23px / 700 |
| category-count0 | text | 72, 270 | 145 × 29 | 248 · 19px / 400 |
| category-arrow0 | icon | 236, 273 | 20 × 20 | chevron_right · Élément suivant |
| category-card1 | block | 282, 230 | 246 × 76 | #FAFAF7 |
| category-icon1 | icon | 294, 254 | 26 × 26 | series · Séries |
| category-title1 | text | 330, 234 | 188 × 35 | Séries · 23px / 700 |
| category-count1 | text | 330, 270 | 145 × 29 | 74 · 19px / 400 |
| category-arrow1 | icon | 494, 273 | 20 × 20 | chevron_right · Élément suivant |
| category-card2 | block | 24, 318 | 246 × 76 | #FAFAF7 |
| category-icon2 | icon | 36, 342 | 26 × 26 | collections · Collections |
| category-title2 | text | 72, 322 | 188 × 35 | Collections · 23px / 700 |
| category-count2 | text | 72, 358 | 145 × 29 | 12 · 19px / 400 |
| category-arrow2 | icon | 236, 361 | 20 × 20 | chevron_right · Élément suivant |
| category-card3 | block | 282, 318 | 246 × 76 | #FAFAF7 |
| category-icon3 | icon | 294, 342 | 26 × 26 | smartscopes · SmartScopes |
| category-title3 | text | 330, 322 | 188 × 35 | SmartScopes · 23px / 700 |
| category-count3 | text | 330, 358 | 145 × 29 | 6 · 19px / 400 |
| category-arrow3 | icon | 494, 361 | 20 × 20 | chevron_right · Élément suivant |
| recent-heading | text | 24, 408 | 504 × 40 | Ajouts récents · 28px / 700 |
| recent-cover0 | block | 24, 452 | 54 × 76 | #DFDFDA |
| recent-cover0-illustration | cover artwork | 30, 458 | 42 × 64 |  |
| recent-cover0-cover-title | text | 29, 460 | 44 × 22 | THE ELEMENTS / OF STYLE · 6px / 700 |
| recent-cover0-cover-author | text | 28, 504 | 46 × 19 | STRUNK · 5px / 400 |
| recent-title0 | text | 91, 456 | 343 × 32 | The Elements of Style · 24px / 700 |
| recent-author0 | text | 91, 490 | 343 × 28 | Strunk & White · 20px / 400 |
| download-bg0 | block | 452, 452 | 76 × 76 | #FAFAF7 |
| download-icon0 | icon | 477, 477 | 26 × 26 | download · Télécharger |
| all-categories-bg | block | 24, 594 | 504 × 76 | #FAFAF7 |
| all-categories-icon | icon | 38, 619 | 26 × 26 | list · Liste |
| all-categories-label | text | 72, 598 | 446 × 68 | Toutes les catégories · 23px / 600 |
| nav-rule | block | 24, 688 | 504 × 2 | #B8B8B8 |
| nav-icon-0 | icon | 74, 701 | 26 × 26 | home · Accueil |
| nav-label-0 | text | 26, 732 | 122 × 29 | Accueil · 19px / 400 |
| nav-icon-1 | icon | 200, 701 | 26 × 26 | library · Bibliothèque |
| nav-label-1 | text | 152, 732 | 122 × 29 | Livres · 19px / 400 |
| nav-active-2 | block | 319, 689 | 40 × 3 | #202020 |
| nav-icon-2 | icon | 326, 701 | 26 × 26 | catalog · Catalogue BookOrbit |
| nav-label-2 | text | 278, 732 | 122 × 29 | BookOrbit · 19px / 700 |
| nav-icon-3 | icon | 452, 701 | 26 × 26 | settings · Réglages |
| nav-label-3 | text | 404, 732 | 122 × 29 | Réglages · 19px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | catalog-search | 24, 142, 504, 76 | Open existing remote search |
| 2 | category0 | 24, 230, 246, 76 | Open existing facet list; counts from response |
| 3 | category1 | 282, 230, 246, 76 | Open existing facet list; counts from response |
| 4 | category2 | 24, 318, 246, 76 | Open existing facet list; counts from response |
| 5 | category3 | 282, 318, 246, 76 | Open existing facet list; counts from response |
| 6 | recent-book0 | 24, 452, 416, 76 | Open existing book details |
| 7 | download0 | 452, 452, 76, 76 | Start verified existing transfer; replace with status during transfer |
| 8 | all-categories | 24, 594, 504, 76 | Open complete existing catalog root list |
| 9 | nav-home | 24, 688, 126, 80 | Navigate to home; retain previous destination state |
| 10 | nav-library | 150, 688, 126, 80 | Navigate to library; retain previous destination state |
| 11 | nav-catalog | 276, 688, 126, 80 | Navigate to catalog; retain previous destination state |
| 12 | nav-settings | 402, 688, 126, 80 | Navigate to settings; retain previous destination state |

### METALIO / EN

[Visual](../visual-mockups/metalio/en/03-catalog.svg) · [Exact JSON geometry](../technical-layouts/metalio/en/03-catalog.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Battery |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| screen-title | text | 30, 64 | 624 × 69 | BookOrbit · 50px / 700 |
| screen-subtitle | text | 30, 131 | 624 × 31 | Browse, discover, sync · 24px / 400 |
| catalog-search-bg | block | 30, 176 | 624 × 94 | #FAFAF7 |
| catalog-search-icon | icon | 47, 207 | 32 × 32 | search · Search |
| catalog-search-label | text | 89, 181 | 553 × 84 | Search the catalog · 29px / 600 |
| category-card0 | block | 30, 285 | 305 × 94 | #FAFAF7 |
| category-icon0 | icon | 45, 315 | 32 × 32 | authors · Authors |
| category-title0 | text | 89, 290 | 233 × 43 | Authors · 29px / 700 |
| category-count0 | text | 89, 335 | 180 × 36 | 248 · 24px / 400 |
| category-arrow0 | icon | 292, 338 | 25 × 25 | chevron_right · Next item |
| category-card1 | block | 349, 285 | 305 × 94 | #FAFAF7 |
| category-icon1 | icon | 364, 315 | 33 × 32 | series · Series |
| category-title1 | text | 409, 290 | 233 × 43 | Series · 29px / 700 |
| category-count1 | text | 409, 335 | 180 × 36 | 74 · 24px / 400 |
| category-arrow1 | icon | 612, 338 | 25 × 25 | chevron_right · Next item |
| category-card2 | block | 30, 394 | 305 × 94 | #FAFAF7 |
| category-icon2 | icon | 45, 424 | 32 × 32 | collections · Collections |
| category-title2 | text | 89, 399 | 233 × 43 | Collections · 29px / 700 |
| category-count2 | text | 89, 444 | 180 × 36 | 12 · 24px / 400 |
| category-arrow2 | icon | 292, 447 | 25 × 25 | chevron_right · Next item |
| category-card3 | block | 349, 394 | 305 × 94 | #FAFAF7 |
| category-icon3 | icon | 364, 424 | 33 × 32 | smartscopes · SmartScopes |
| category-title3 | text | 409, 399 | 233 × 43 | SmartScopes · 29px / 700 |
| category-count3 | text | 409, 444 | 180 × 36 | 6 · 24px / 400 |
| category-arrow3 | icon | 612, 447 | 25 × 25 | chevron_right · Next item |
| recent-heading | text | 30, 506 | 624 × 49 | Recently added · 35px / 700 |
| recent-cover0 | block | 30, 560 | 67 × 94 | #DFDFDA |
| recent-cover0-illustration | cover artwork | 37, 568 | 52 × 79 |  |
| recent-cover0-cover-title | text | 36, 570 | 54 × 27 | THE ELEMENTS / OF STYLE · 7px / 700 |
| recent-cover0-cover-author | text | 35, 625 | 57 × 23 | STRUNK · 6px / 400 |
| recent-title0 | text | 113, 565 | 425 × 40 | The Elements of Style · 30px / 700 |
| recent-author0 | text | 113, 607 | 425 × 35 | Strunk & White · 25px / 400 |
| download-bg0 | block | 560, 560 | 94 × 94 | #FAFAF7 |
| download-icon0 | icon | 591, 591 | 32 × 32 | download · Download |
| recent-cover1 | block | 30, 672 | 67 × 94 | #242424 |
| recent-cover1-illustration | cover artwork | 37, 679 | 52 × 79 |  |
| recent-cover1-cover-title | text | 36, 682 | 54 × 27 | THINKING / WITH TYPE · 7px / 700 |
| recent-cover1-cover-author | text | 35, 736 | 57 × 24 | E. LUPTON · 6px / 400 |
| recent-title1 | text | 113, 677 | 425 × 39 | Thinking with Type · 30px / 700 |
| recent-author1 | text | 113, 719 | 425 × 34 | Ellen Lupton · 25px / 400 |
| download-bg1 | block | 560, 672 | 94 × 94 | #FAFAF7 |
| download-icon1 | icon | 591, 703 | 32 × 32 | download · Download |
| recent-cover2 | block | 30, 783 | 67 × 94 | #DFDFDA |
| recent-cover2-illustration | cover artwork | 37, 791 | 52 × 79 |  |
| recent-cover2-cover-title | text | 36, 793 | 54 × 27 | THE SILO · 7px / 700 |
| recent-cover2-cover-author | text | 35, 848 | 57 × 23 | H. HOWEY · 6px / 400 |
| recent-title2 | text | 113, 788 | 425 × 40 | Le Silo · 30px / 700 |
| recent-author2 | text | 113, 830 | 425 × 35 | Hugh Howey · 25px / 400 |
| download-bg2 | block | 560, 783 | 94 × 94 | #FAFAF7 |
| download-icon2 | icon | 591, 814 | 32 × 32 | download · Download |
| all-categories-bg | block | 30, 1010 | 624 × 94 | #FAFAF7 |
| all-categories-icon | icon | 47, 1041 | 32 × 33 | list · List view |
| all-categories-label | text | 89, 1015 | 553 × 85 | All categories · 29px / 600 |
| nav-rule | block | 30, 1117 | 624 × 2 | #B8B8B8 |
| nav-icon-0 | icon | 92, 1133 | 32 × 32 | home · Home |
| nav-label-0 | text | 32, 1171 | 151 × 36 | Home · 24px / 400 |
| nav-icon-1 | icon | 248, 1133 | 32 × 32 | library · Library |
| nav-label-1 | text | 188, 1171 | 152 × 36 | Library · 24px / 400 |
| nav-active-2 | block | 395, 1118 | 50 × 4 | #202020 |
| nav-icon-2 | icon | 404, 1133 | 32 × 32 | catalog · BookOrbit catalog |
| nav-label-2 | text | 344, 1171 | 152 × 36 | BookOrbit · 24px / 700 |
| nav-icon-3 | icon | 560, 1133 | 32 × 32 | settings · Settings |
| nav-label-3 | text | 501, 1171 | 151 × 36 | Settings · 24px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | catalog-search | 30, 176, 624, 94 | Open existing remote search |
| 2 | category0 | 30, 285, 305, 94 | Open existing facet list; counts from response |
| 3 | category1 | 349, 285, 305, 94 | Open existing facet list; counts from response |
| 4 | category2 | 30, 394, 305, 94 | Open existing facet list; counts from response |
| 5 | category3 | 349, 394, 305, 94 | Open existing facet list; counts from response |
| 6 | recent-book0 | 30, 560, 515, 94 | Open existing book details |
| 7 | download0 | 560, 560, 94, 94 | Start verified existing transfer; replace with status during transfer |
| 8 | recent-book1 | 30, 672, 515, 94 | Open existing book details |
| 9 | download1 | 560, 672, 94, 94 | Start verified existing transfer; replace with status during transfer |
| 10 | recent-book2 | 30, 783, 515, 94 | Open existing book details |
| 11 | download2 | 560, 783, 94, 94 | Start verified existing transfer; replace with status during transfer |
| 12 | all-categories | 30, 1010, 624, 94 | Open complete existing catalog root list |
| 13 | nav-home | 30, 1117, 156, 99 | Navigate to home; retain previous destination state |
| 14 | nav-library | 186, 1117, 156, 99 | Navigate to library; retain previous destination state |
| 15 | nav-catalog | 342, 1117, 156, 99 | Navigate to catalog; retain previous destination state |
| 16 | nav-settings | 498, 1117, 156, 99 | Navigate to settings; retain previous destination state |

### METALIO / FR

[Visual](../visual-mockups/metalio/fr/03-catalog.svg) · [Exact JSON geometry](../technical-layouts/metalio/fr/03-catalog.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Batterie |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| screen-title | text | 30, 64 | 624 × 69 | BookOrbit · 50px / 700 |
| screen-subtitle | text | 30, 131 | 624 × 31 | Parcourir et synchroniser · 24px / 400 |
| catalog-search-bg | block | 30, 176 | 624 × 94 | #FAFAF7 |
| catalog-search-icon | icon | 47, 207 | 32 × 32 | search · Rechercher |
| catalog-search-label | text | 89, 181 | 553 × 84 | Rechercher un livre · 29px / 600 |
| category-card0 | block | 30, 285 | 305 × 94 | #FAFAF7 |
| category-icon0 | icon | 45, 315 | 32 × 32 | authors · Auteurs |
| category-title0 | text | 89, 290 | 233 × 43 | Auteurs · 29px / 700 |
| category-count0 | text | 89, 335 | 180 × 36 | 248 · 24px / 400 |
| category-arrow0 | icon | 292, 338 | 25 × 25 | chevron_right · Élément suivant |
| category-card1 | block | 349, 285 | 305 × 94 | #FAFAF7 |
| category-icon1 | icon | 364, 315 | 33 × 32 | series · Séries |
| category-title1 | text | 409, 290 | 233 × 43 | Séries · 29px / 700 |
| category-count1 | text | 409, 335 | 180 × 36 | 74 · 24px / 400 |
| category-arrow1 | icon | 612, 338 | 25 × 25 | chevron_right · Élément suivant |
| category-card2 | block | 30, 394 | 305 × 94 | #FAFAF7 |
| category-icon2 | icon | 45, 424 | 32 × 32 | collections · Collections |
| category-title2 | text | 89, 399 | 233 × 43 | Collections · 29px / 700 |
| category-count2 | text | 89, 444 | 180 × 36 | 12 · 24px / 400 |
| category-arrow2 | icon | 292, 447 | 25 × 25 | chevron_right · Élément suivant |
| category-card3 | block | 349, 394 | 305 × 94 | #FAFAF7 |
| category-icon3 | icon | 364, 424 | 33 × 32 | smartscopes · SmartScopes |
| category-title3 | text | 409, 399 | 233 × 43 | SmartScopes · 29px / 700 |
| category-count3 | text | 409, 444 | 180 × 36 | 6 · 24px / 400 |
| category-arrow3 | icon | 612, 447 | 25 × 25 | chevron_right · Élément suivant |
| recent-heading | text | 30, 506 | 624 × 49 | Ajouts récents · 35px / 700 |
| recent-cover0 | block | 30, 560 | 67 × 94 | #DFDFDA |
| recent-cover0-illustration | cover artwork | 37, 568 | 52 × 79 |  |
| recent-cover0-cover-title | text | 36, 570 | 54 × 27 | THE ELEMENTS / OF STYLE · 7px / 700 |
| recent-cover0-cover-author | text | 35, 625 | 57 × 23 | STRUNK · 6px / 400 |
| recent-title0 | text | 113, 565 | 425 × 40 | The Elements of Style · 30px / 700 |
| recent-author0 | text | 113, 607 | 425 × 35 | Strunk & White · 25px / 400 |
| download-bg0 | block | 560, 560 | 94 × 94 | #FAFAF7 |
| download-icon0 | icon | 591, 591 | 32 × 32 | download · Télécharger |
| recent-cover1 | block | 30, 672 | 67 × 94 | #242424 |
| recent-cover1-illustration | cover artwork | 37, 679 | 52 × 79 |  |
| recent-cover1-cover-title | text | 36, 682 | 54 × 27 | THINKING / WITH TYPE · 7px / 700 |
| recent-cover1-cover-author | text | 35, 736 | 57 × 24 | E. LUPTON · 6px / 400 |
| recent-title1 | text | 113, 677 | 425 × 39 | Thinking with Type · 30px / 700 |
| recent-author1 | text | 113, 719 | 425 × 34 | Ellen Lupton · 25px / 400 |
| download-bg1 | block | 560, 672 | 94 × 94 | #FAFAF7 |
| download-icon1 | icon | 591, 703 | 32 × 32 | download · Télécharger |
| recent-cover2 | block | 30, 783 | 67 × 94 | #DFDFDA |
| recent-cover2-illustration | cover artwork | 37, 791 | 52 × 79 |  |
| recent-cover2-cover-title | text | 36, 793 | 54 × 27 | THE SILO · 7px / 700 |
| recent-cover2-cover-author | text | 35, 848 | 57 × 23 | H. HOWEY · 6px / 400 |
| recent-title2 | text | 113, 788 | 425 × 40 | Le Silo · 30px / 700 |
| recent-author2 | text | 113, 830 | 425 × 35 | Hugh Howey · 25px / 400 |
| download-bg2 | block | 560, 783 | 94 × 94 | #FAFAF7 |
| download-icon2 | icon | 591, 814 | 32 × 32 | download · Télécharger |
| all-categories-bg | block | 30, 1010 | 624 × 94 | #FAFAF7 |
| all-categories-icon | icon | 47, 1041 | 32 × 33 | list · Liste |
| all-categories-label | text | 89, 1015 | 553 × 85 | Toutes les catégories · 29px / 600 |
| nav-rule | block | 30, 1117 | 624 × 2 | #B8B8B8 |
| nav-icon-0 | icon | 92, 1133 | 32 × 32 | home · Accueil |
| nav-label-0 | text | 32, 1171 | 151 × 36 | Accueil · 24px / 400 |
| nav-icon-1 | icon | 248, 1133 | 32 × 32 | library · Bibliothèque |
| nav-label-1 | text | 188, 1171 | 152 × 36 | Livres · 24px / 400 |
| nav-active-2 | block | 395, 1118 | 50 × 4 | #202020 |
| nav-icon-2 | icon | 404, 1133 | 32 × 32 | catalog · Catalogue BookOrbit |
| nav-label-2 | text | 344, 1171 | 152 × 36 | BookOrbit · 24px / 700 |
| nav-icon-3 | icon | 560, 1133 | 32 × 32 | settings · Réglages |
| nav-label-3 | text | 501, 1171 | 151 × 36 | Réglages · 24px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | catalog-search | 30, 176, 624, 94 | Open existing remote search |
| 2 | category0 | 30, 285, 305, 94 | Open existing facet list; counts from response |
| 3 | category1 | 349, 285, 305, 94 | Open existing facet list; counts from response |
| 4 | category2 | 30, 394, 305, 94 | Open existing facet list; counts from response |
| 5 | category3 | 349, 394, 305, 94 | Open existing facet list; counts from response |
| 6 | recent-book0 | 30, 560, 515, 94 | Open existing book details |
| 7 | download0 | 560, 560, 94, 94 | Start verified existing transfer; replace with status during transfer |
| 8 | recent-book1 | 30, 672, 515, 94 | Open existing book details |
| 9 | download1 | 560, 672, 94, 94 | Start verified existing transfer; replace with status during transfer |
| 10 | recent-book2 | 30, 783, 515, 94 | Open existing book details |
| 11 | download2 | 560, 783, 94, 94 | Start verified existing transfer; replace with status during transfer |
| 12 | all-categories | 30, 1010, 624, 94 | Open complete existing catalog root list |
| 13 | nav-home | 30, 1117, 156, 99 | Navigate to home; retain previous destination state |
| 14 | nav-library | 186, 1117, 156, 99 | Navigate to library; retain previous destination state |
| 15 | nav-catalog | 342, 1117, 156, 99 | Navigate to catalog; retain previous destination state |
| 16 | nav-settings | 498, 1117, 156, 99 | Navigate to settings; retain previous destination state |


## Acceptance

Compare exact device and language fixtures against R3, then check large UI scale, long text, normal/empty/error states, touch and physical controls. Use current data and existing capabilities; no runtime SVG renderer or new framebuffer. Report cumulative flash, RAM/PSRAM, render and refresh deltas, preserve OTA margin. Simulator is not hardware proof. Any significant deviation requires explicit justification and approval. See [acceptance](../visual-acceptance.md).
