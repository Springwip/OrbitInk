# Dictionary / Dictionnaire — R3

**Status:** approved visual direction, vector reference, implementation and physical validation pending. Mockups contain fictional test data. English and French only. Actual feature availability gates actions.

## Design and behavior

Full editorial entry; use source-provided structure only. No invented phonetics/examples. Text viewport scrolls/paginates independently; return to selected word. History and source use existing functionality or are disabled with reason. Indexing separately cancellable only when safe.

## States and constraints

No dictionary: install/select; no result: alternate form where available; indexing progress if measurable else static; cancel safely; error + retry; long definition scroll.

Additional rendered state studies: indexing (both applicable devices and languages). All other applicable states must be captured in simulator acceptance.

## Exact placement and hit map

Every native rectangle below is derived from the corresponding visual source and recorded in JSON; coordinates are top-left, pixels, right/bottom exclusive. Text sizes are target em sizes, not measured glyph heights. Baselines, alignment, fill, corner radii and icon IDs are in JSON. The renderer must use actual font metrics, wrap or paginate instead of clipping; no unapproved aesthetic simplification. Focus order is the listed logical order, and physical mappings must follow existing device capabilities. All normal targets ≥76 reference units except the explicit compact keyboard. Parent blocks and text/icon rectangles are not additional touch actions.

### A4 / EN

[Visual](../visual-mockups/a4/en/06-dictionary.svg) · [Exact JSON geometry](../technical-layouts/a4/en/06-dictionary.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Battery |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| header-back-icon | icon | 43, 72 | 26 × 26 | back · Back |
| screen-title | text | 104, 52 | 424 × 55 | Dictionary · 40px / 700 |
| dict-source | text | 24, 132 | 504 × 35 | ENGLISH · LOCAL SOURCE · 19px / 600 |
| headword | text | 24, 180 | 504 × 72 | typography · 52px / 700 |
| part-of-speech | text | 24, 252 | 504 × 38 | noun · 25px / 400 |
| dict-separator | block | 24, 301 | 504 × 2 | #B8B8B8 |
| definition-label | text | 24, 316 | 504 × 39 | DEFINITION · 20px / 700 |
| definition-line0 | text | 24, 365 | 504 × 38 | The art of arranging type to make · 26px / 400 |
| definition-line1 | text | 24, 405 | 504 × 38 | written language legible, readable · 26px / 400 |
| definition-line2 | text | 24, 445 | 504 × 38 | and visually appealing. · 26px / 400 |
| example-label | text | 24, 510 | 504 × 36 | EXAMPLE · 20px / 700 |
| example | text | 24, 550 | 504 × 60 | A matter of typography can / change the tone of a page. · 25px / 400 |
| history-bg | block | 24, 668 | 246 × 76 | #FAFAF7 |
| history-label | text | 32, 672 | 230 × 68 | History · 23px / 600 |
| source-bg | block | 282, 668 | 246 × 76 | #FAFAF7 |
| source-label | text | 290, 672 | 230 × 68 | Change source · 23px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 24, 48, 76, 76 | Return to previous screen and focus |
| 2 | history | 24, 668, 246, 76 | Open existing history if supported |
| 3 | source | 282, 668, 246, 76 | Select installed dictionary |

### A4 / FR

[Visual](../visual-mockups/a4/fr/06-dictionary.svg) · [Exact JSON geometry](../technical-layouts/a4/fr/06-dictionary.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Batterie |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| header-back-icon | icon | 43, 72 | 26 × 26 | back · Retour |
| screen-title | text | 104, 52 | 424 × 55 | Dictionnaire · 40px / 700 |
| dict-source | text | 24, 132 | 504 × 35 | FRANÇAIS · SOURCE LOCALE · 19px / 600 |
| headword | text | 24, 180 | 504 × 72 | sérendipité · 52px / 700 |
| part-of-speech | text | 24, 252 | 504 × 38 | nom féminin · 25px / 400 |
| dict-separator | block | 24, 301 | 504 × 2 | #B8B8B8 |
| definition-label | text | 24, 316 | 504 × 39 | DÉFINITION · 20px / 700 |
| definition-line0 | text | 24, 365 | 504 × 38 | Découverte heureuse et inattendue, · 26px / 400 |
| definition-line1 | text | 24, 405 | 504 × 38 | réalisée alors que l’on cherchait · 26px / 400 |
| definition-line2 | text | 24, 445 | 504 × 38 | initialement autre chose. · 26px / 400 |
| example-label | text | 24, 510 | 504 × 36 | EXEMPLE · 20px / 700 |
| example | text | 24, 550 | 504 × 60 | Une heureuse sérendipité. · 25px / 400 |
| history-bg | block | 24, 668 | 246 × 76 | #FAFAF7 |
| history-label | text | 32, 672 | 230 × 68 | Historique · 23px / 600 |
| source-bg | block | 282, 668 | 246 × 76 | #FAFAF7 |
| source-label | text | 290, 672 | 230 × 68 | Changer source · 23px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 24, 48, 76, 76 | Return to previous screen and focus |
| 2 | history | 24, 668, 246, 76 | Open existing history if supported |
| 3 | source | 282, 668, 246, 76 | Select installed dictionary |

### METALIO / EN

[Visual](../visual-mockups/metalio/en/06-dictionary.svg) · [Exact JSON geometry](../technical-layouts/metalio/en/06-dictionary.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Battery |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| header-back-icon | icon | 53, 89 | 33 × 32 | back · Back |
| screen-title | text | 129, 64 | 525 × 69 | Dictionary · 50px / 700 |
| dict-source | text | 30, 164 | 624 × 43 | ENGLISH · LOCAL SOURCE · 24px / 600 |
| headword | text | 30, 223 | 624 × 89 | typography · 64px / 700 |
| part-of-speech | text | 30, 312 | 624 × 47 | noun · 31px / 400 |
| dict-separator | block | 30, 373 | 624 × 2 | #B8B8B8 |
| definition-label | text | 30, 392 | 624 × 48 | DEFINITION · 25px / 700 |
| definition-line0 | text | 30, 452 | 624 × 47 | The art of arranging type to make · 32px / 400 |
| definition-line1 | text | 30, 502 | 624 × 47 | written language legible, readable · 32px / 400 |
| definition-line2 | text | 30, 551 | 624 × 48 | and visually appealing. · 32px / 400 |
| example-label | text | 30, 632 | 624 × 45 | EXAMPLE · 25px / 700 |
| example | text | 30, 682 | 624 × 74 | A matter of typography can / change the tone of a page. · 31px / 400 |
| history-bg | block | 30, 1092 | 305 × 94 | #FAFAF7 |
| history-label | text | 40, 1097 | 285 × 84 | History · 29px / 600 |
| source-bg | block | 349, 1092 | 305 × 94 | #FAFAF7 |
| source-label | text | 359, 1097 | 285 × 84 | Change source · 29px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 30, 59, 94, 95 | Return to previous screen and focus |
| 2 | history | 30, 1092, 305, 94 | Open existing history if supported |
| 3 | source | 349, 1092, 305, 94 | Select installed dictionary |

### METALIO / FR

[Visual](../visual-mockups/metalio/fr/06-dictionary.svg) · [Exact JSON geometry](../technical-layouts/metalio/fr/06-dictionary.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Batterie |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| header-back-icon | icon | 53, 89 | 33 × 32 | back · Retour |
| screen-title | text | 129, 64 | 525 × 69 | Dictionnaire · 50px / 700 |
| dict-source | text | 30, 164 | 624 × 43 | FRANÇAIS · SOURCE LOCALE · 24px / 600 |
| headword | text | 30, 223 | 624 × 89 | sérendipité · 64px / 700 |
| part-of-speech | text | 30, 312 | 624 × 47 | nom féminin · 31px / 400 |
| dict-separator | block | 30, 373 | 624 × 2 | #B8B8B8 |
| definition-label | text | 30, 392 | 624 × 48 | DÉFINITION · 25px / 700 |
| definition-line0 | text | 30, 452 | 624 × 47 | Découverte heureuse et inattendue, · 32px / 400 |
| definition-line1 | text | 30, 502 | 624 × 47 | réalisée alors que l’on cherchait · 32px / 400 |
| definition-line2 | text | 30, 551 | 624 × 48 | initialement autre chose. · 32px / 400 |
| example-label | text | 30, 632 | 624 × 45 | EXEMPLE · 25px / 700 |
| example | text | 30, 682 | 624 × 74 | Une heureuse sérendipité. · 31px / 400 |
| history-bg | block | 30, 1092 | 305 × 94 | #FAFAF7 |
| history-label | text | 40, 1097 | 285 × 84 | Historique · 29px / 600 |
| source-bg | block | 349, 1092 | 305 × 94 | #FAFAF7 |
| source-label | text | 359, 1097 | 285 × 84 | Changer source · 29px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 30, 59, 94, 95 | Return to previous screen and focus |
| 2 | history | 30, 1092, 305, 94 | Open existing history if supported |
| 3 | source | 349, 1092, 305, 94 | Select installed dictionary |


## Acceptance

Compare exact device and language fixtures against R3, then check large UI scale, long text, normal/empty/error states, touch and physical controls. Use current data and existing capabilities; no runtime SVG renderer or new framebuffer. Report cumulative flash, RAM/PSRAM, render and refresh deltas, preserve OTA margin. Simulator is not hardware proof. Any significant deviation requires explicit justification and approval. See [acceptance](../visual-acceptance.md).
