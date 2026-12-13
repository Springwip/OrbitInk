# Audiobook / Livre audio — R3

**Status:** approved visual direction, vector reference, implementation and physical validation pending. Mockups contain fictional test data. English and French only. Actual feature availability gates actions.

## Design and behavior

Metalio-only conditional concept, not implemented or verified. Actual audio and BookOrbit compatibility required before exposing controls. No A4 code or assets. Play/pause, chapter and seek only if supported.

## States and constraints

No audio/source, unsupported codec, buffering, offline, error; actual capabilities gate every action.

No additional state artwork in this revision; state behavior above remains mandatory.

## Exact placement and hit map

Every native rectangle below is derived from the corresponding visual source and recorded in JSON; coordinates are top-left, pixels, right/bottom exclusive. Text sizes are target em sizes, not measured glyph heights. Baselines, alignment, fill, corner radii and icon IDs are in JSON. The renderer must use actual font metrics, wrap or paginate instead of clipping; no unapproved aesthetic simplification. Focus order is the listed logical order, and physical mappings must follow existing device capabilities. All normal targets ≥76 reference units except the explicit compact keyboard. Parent blocks and text/icon rectangles are not additional touch actions.

### METALIO / EN

[Visual](../visual-mockups/metalio/en/12-audio.svg) · [Exact JSON geometry](../technical-layouts/metalio/en/12-audio.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Battery |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| header-back-icon | icon | 53, 89 | 33 × 32 | back · Back |
| screen-title | text | 129, 64 | 525 × 69 | Audiobook · 50px / 700 |
| screen-subtitle | text | 129, 131 | 525 × 31 | Metalio concept only · 24px / 400 |
| audio-cover | block | 201, 198 | 282 × 377 | #242424 |
| audio-cover-illustration | cover artwork | 208, 206 | 268 × 362 |  |
| audio-cover-cover-title | text | 207, 208 | 270 × 50 | KERNING / & LIGATURE · 17px / 700 |
| audio-cover-cover-author | text | 206, 545 | 272 × 24 | A. WATT · 14px / 400 |
| audio-title | text | 30, 595 | 624 × 93 | Kerning & Ligature / Edge Cases · 41px / 700 |
| audio-author | text | 30, 693 | 624 × 39 | Avery Watt · 30px / 400 |
| audio-chapter | text | 30, 756 | 624 × 47 | Chapter 18 · 31px / 600 |
| audio-progress-track | block | 30, 817 | 624 × 8 | #D6D6D2 |
| audio-progress-fill | block | 30, 817 | 399 × 8 | #202020 |
| audio-elapsed | text | 30, 836 | 223 × 41 | 18:42 · 29px / 600 |
| audio-duration | text | 446, 836 | 208 × 41 | 29:13 · 29px / 400 |
| audio-control-bg0 | block | 30, 905 | 198 × 104 | #FAFAF7 |
| audio-control-icon0 | icon | 113, 917 | 32 × 32 | previous · Previous chapter |
| audio-control-label0 | text | 35, 957 | 188 × 42 | Previous · 26px / 600 |
| audio-control-bg1 | block | 243, 905 | 198 × 104 | #202020 |
| audio-control-icon1 | icon | 326, 917 | 32 × 32 | play · Play |
| audio-control-label1 | text | 248, 957 | 188 × 42 | Play · 26px / 600 |
| audio-control-bg2 | block | 456, 905 | 198 × 104 | #FAFAF7 |
| audio-control-icon2 | icon | 539, 917 | 32 × 32 | next · Next chapter |
| audio-control-label2 | text | 461, 957 | 188 × 42 | Next · 26px / 600 |
| audio-chapters-bg | block | 30, 1028 | 624 × 95 | #FAFAF7 |
| audio-chapters-icon | icon | 47, 1059 | 32 × 33 | chapters · Chapters |
| audio-chapters-label | text | 89, 1033 | 553 × 85 | Chapters · 29px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 30, 59, 94, 95 | Return to previous screen and focus |
| 2 | audio-seek | 30, 791, 624, 94 | Seek only if supported |
| 3 | audio-control0 | 30, 905, 198, 104 | Existing supported playback previous |
| 4 | audio-control1 | 243, 905, 198, 104 | Existing supported playback play |
| 5 | audio-control2 | 456, 905, 198, 104 | Existing supported playback next |
| 6 | audio-chapters | 30, 1028, 624, 95 | Open real chapter list |

### METALIO / FR

[Visual](../visual-mockups/metalio/fr/12-audio.svg) · [Exact JSON geometry](../technical-layouts/metalio/fr/12-audio.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Batterie |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| header-back-icon | icon | 53, 89 | 33 × 32 | back · Retour |
| screen-title | text | 129, 64 | 525 × 69 | Livre audio · 50px / 700 |
| screen-subtitle | text | 129, 131 | 525 × 31 | Concept Metalio uniquement · 24px / 400 |
| audio-cover | block | 201, 198 | 282 × 377 | #242424 |
| audio-cover-illustration | cover artwork | 208, 206 | 268 × 362 |  |
| audio-cover-cover-title | text | 207, 208 | 270 × 50 | KERNING / & LIGATURE · 17px / 700 |
| audio-cover-cover-author | text | 206, 545 | 272 × 24 | A. WATT · 14px / 400 |
| audio-title | text | 30, 595 | 624 × 93 | Kerning & Ligature / Edge Cases · 41px / 700 |
| audio-author | text | 30, 693 | 624 × 39 | Avery Watt · 30px / 400 |
| audio-chapter | text | 30, 756 | 624 × 47 | Chapitre 18 · 31px / 600 |
| audio-progress-track | block | 30, 817 | 624 × 8 | #D6D6D2 |
| audio-progress-fill | block | 30, 817 | 399 × 8 | #202020 |
| audio-elapsed | text | 30, 836 | 223 × 41 | 18:42 · 29px / 600 |
| audio-duration | text | 446, 836 | 208 × 41 | 29:13 · 29px / 400 |
| audio-control-bg0 | block | 30, 905 | 198 × 104 | #FAFAF7 |
| audio-control-icon0 | icon | 113, 917 | 32 × 32 | previous · Chapitre précédent |
| audio-control-label0 | text | 35, 957 | 188 × 42 | Précédent · 26px / 600 |
| audio-control-bg1 | block | 243, 905 | 198 × 104 | #202020 |
| audio-control-icon1 | icon | 326, 917 | 32 × 32 | play · Lecture |
| audio-control-label1 | text | 248, 957 | 188 × 42 | Lecture · 26px / 600 |
| audio-control-bg2 | block | 456, 905 | 198 × 104 | #FAFAF7 |
| audio-control-icon2 | icon | 539, 917 | 32 × 32 | next · Chapitre suivant |
| audio-control-label2 | text | 461, 957 | 188 × 42 | Suivant · 26px / 600 |
| audio-chapters-bg | block | 30, 1028 | 624 × 95 | #FAFAF7 |
| audio-chapters-icon | icon | 47, 1059 | 32 × 33 | chapters · Chapitres |
| audio-chapters-label | text | 89, 1033 | 553 × 85 | Chapitres · 29px / 600 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 30, 59, 94, 95 | Return to previous screen and focus |
| 2 | audio-seek | 30, 791, 624, 94 | Seek only if supported |
| 3 | audio-control0 | 30, 905, 198, 104 | Existing supported playback previous |
| 4 | audio-control1 | 243, 905, 198, 104 | Existing supported playback play |
| 5 | audio-control2 | 456, 905, 198, 104 | Existing supported playback next |
| 6 | audio-chapters | 30, 1028, 624, 95 | Open real chapter list |


## Acceptance

Compare exact device and language fixtures against R3, then check large UI scale, long text, normal/empty/error states, touch and physical controls. Use current data and existing capabilities; no runtime SVG renderer or new framebuffer. Report cumulative flash, RAM/PSRAM, render and refresh deltas, preserve OTA margin. Simulator is not hardware proof. Any significant deviation requires explicit justification and approval. See [acceptance](../visual-acceptance.md).
