# Updates / Mises à jour — R3

**Status:** approved visual direction, vector reference, implementation and physical validation pending. Mockups contain fictional test data. English and French only. Actual feature availability gates actions.

## Design and behavior

Use existing board/channel/hash/preflight checks. Previous-version action conditional on valid slot. Rollback does not restore persistent data. Confirm destructive or rebooting operations. Safe cancellation only if supported.

## States and constraints

No update, offline, wrong board, incompatible slot, low battery, verification failure, transfer progress; safe retry and confirmation.

Additional rendered state studies: error (both applicable devices and languages). All other applicable states must be captured in simulator acceptance.

## Exact placement and hit map

Every native rectangle below is derived from the corresponding visual source and recorded in JSON; coordinates are top-left, pixels, right/bottom exclusive. Text sizes are target em sizes, not measured glyph heights. Baselines, alignment, fill, corner radii and icon IDs are in JSON. The renderer must use actual font metrics, wrap or paginate instead of clipping; no unapproved aesthetic simplification. Focus order is the listed logical order, and physical mappings must follow existing device capabilities. All normal targets ≥76 reference units except the explicit compact keyboard. Parent blocks and text/icon rectangles are not additional touch actions.

### A4 / EN

[Visual](../visual-mockups/a4/en/11-firmware.svg) · [Exact JSON geometry](../technical-layouts/a4/en/11-firmware.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Battery |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| header-back-icon | icon | 43, 72 | 26 × 26 | back · Back |
| screen-title | text | 104, 52 | 424 × 55 | Updates · 40px / 700 |
| installed-icon | icon | 28, 164 | 26 × 26 | info · About |
| installed-title | text | 70, 137 | 330 × 33 | Installed version · 26px / 700 |
| installed-sub | text | 70, 172 | 330 × 45 | OrbitInk · example · 19px / 400 |
| installed-value | text | 400, 137 | 128 × 80 | 0.1.0 · 22px / 600 |
| installed-rule | block | 24, 220 | 504 × 2 | #B8B8B8 |
| channel-icon | icon | 28, 262 | 26 × 26 | update · Firmware update |
| channel-title | text | 70, 235 | 330 × 33 | Channel · 26px / 700 |
| channel-sub | text | 70, 270 | 330 × 45 | Current selection · 19px / 400 |
| channel-value | text | 400, 235 | 128 × 80 | Beta · 22px / 600 |
| channel-rule | block | 24, 318 | 504 × 2 | #B8B8B8 |
| previous-version-icon | icon | 28, 360 | 26 × 26 | rollback · Previous firmware |
| previous-version-title | text | 70, 333 | 330 × 33 | Previous version · 26px / 700 |
| previous-version-sub | text | 70, 368 | 330 × 45 | Check valid slot · 19px / 400 |
| previous-version-value | text | 400, 333 | 128 × 80 | — · 22px / 600 |
| previous-version-rule | block | 24, 416 | 504 × 2 | #B8B8B8 |
| check-update-bg | block | 24, 432 | 504 × 76 | #202020 |
| check-update-icon | icon | 38, 457 | 26 × 26 | update · Firmware update |
| check-update-label | text | 72, 436 | 446 × 68 | Check for update · 23px / 600 |
| rollback-bg | block | 24, 520 | 504 × 76 | #FAFAF7 |
| rollback-icon | icon | 38, 545 | 26 × 26 | rollback · Previous firmware |
| rollback-label | text | 72, 524 | 446 × 68 | Previous version · 23px / 600 |
| rollback-warning | text | 24, 618 | 504 × 84 | Rolling back does not restore / user data. · 22px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 24, 48, 76, 76 | Return to previous screen and focus |
| 2 | check-update | 24, 432, 504, 76 | Check actual channel and verified compatible release |
| 3 | rollback | 24, 520, 504, 76 | Open safe rollback preflight; disable if no valid slot |

### A4 / FR

[Visual](../visual-mockups/a4/fr/11-firmware.svg) · [Exact JSON geometry](../technical-layouts/a4/fr/11-firmware.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 552 × 768 | #FAFAF7 |
| status-time | text | 24, 6 | 130 × 32 | 14:27 · 20px / 600 |
| status-wifi | icon | 402, 12 | 20 × 20 | wifi · Wi-Fi |
| status-percent | text | 430, 6 | 58 × 32 | 84% · 20px / 600 |
| status-battery | icon | 496, 12 | 26 × 26 | battery · Batterie |
| status-rule | block | 24, 44 | 504 × 2 | #B8B8B8 |
| header-back-icon | icon | 43, 72 | 26 × 26 | back · Retour |
| screen-title | text | 104, 52 | 424 × 55 | Mises à jour · 40px / 700 |
| installed-icon | icon | 28, 164 | 26 × 26 | info · À propos |
| installed-title | text | 70, 137 | 330 × 33 | Version installée · 26px / 700 |
| installed-sub | text | 70, 172 | 330 × 45 | OrbitInk · example · 19px / 400 |
| installed-value | text | 400, 137 | 128 × 80 | 0.1.0 · 22px / 600 |
| installed-rule | block | 24, 220 | 504 × 2 | #B8B8B8 |
| channel-icon | icon | 28, 262 | 26 × 26 | update · Mise à jour |
| channel-title | text | 70, 235 | 330 × 33 | Canal · 26px / 700 |
| channel-sub | text | 70, 270 | 330 × 45 | Sélection actuelle · 19px / 400 |
| channel-value | text | 400, 235 | 128 × 80 | Beta · 22px / 600 |
| channel-rule | block | 24, 318 | 504 × 2 | #B8B8B8 |
| previous-version-icon | icon | 28, 360 | 26 × 26 | rollback · Version précédente |
| previous-version-title | text | 70, 333 | 330 × 33 | Version précédente · 26px / 700 |
| previous-version-sub | text | 70, 368 | 330 × 45 | Vérifier le slot · 19px / 400 |
| previous-version-value | text | 400, 333 | 128 × 80 | — · 22px / 600 |
| previous-version-rule | block | 24, 416 | 504 × 2 | #B8B8B8 |
| check-update-bg | block | 24, 432 | 504 × 76 | #202020 |
| check-update-icon | icon | 38, 457 | 26 × 26 | update · Mise à jour |
| check-update-label | text | 72, 436 | 446 × 68 | Rechercher une mise à jour · 23px / 600 |
| rollback-bg | block | 24, 520 | 504 × 76 | #FAFAF7 |
| rollback-icon | icon | 38, 545 | 26 × 26 | rollback · Version précédente |
| rollback-label | text | 72, 524 | 446 × 68 | Version précédente · 23px / 600 |
| rollback-warning | text | 24, 618 | 504 × 84 | Le retour de version ne restaure / pas les données utilisateur. · 22px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 24, 48, 76, 76 | Return to previous screen and focus |
| 2 | check-update | 24, 432, 504, 76 | Check actual channel and verified compatible release |
| 3 | rollback | 24, 520, 504, 76 | Open safe rollback preflight; disable if no valid slot |

### METALIO / EN

[Visual](../visual-mockups/metalio/en/11-firmware.svg) · [Exact JSON geometry](../technical-layouts/metalio/en/11-firmware.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Battery |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| header-back-icon | icon | 53, 89 | 33 × 32 | back · Back |
| screen-title | text | 129, 64 | 525 × 69 | Updates · 50px / 700 |
| installed-icon | icon | 35, 203 | 32 × 32 | info · About |
| installed-title | text | 87, 170 | 409 × 41 | Installed version · 32px / 700 |
| installed-sub | text | 87, 213 | 409 × 56 | OrbitInk · example · 24px / 400 |
| installed-value | text | 496, 170 | 158 × 99 | 0.1.0 · 27px / 600 |
| installed-rule | block | 30, 273 | 624 × 2 | #B8B8B8 |
| channel-icon | icon | 35, 325 | 32 × 32 | update · Firmware update |
| channel-title | text | 87, 291 | 409 × 41 | Channel · 32px / 700 |
| channel-sub | text | 87, 335 | 409 × 55 | Current selection · 24px / 400 |
| channel-value | text | 496, 291 | 158 × 99 | Beta · 27px / 600 |
| channel-rule | block | 30, 394 | 624 × 3 | #B8B8B8 |
| previous-version-icon | icon | 35, 446 | 32 × 32 | rollback · Previous firmware |
| previous-version-title | text | 87, 413 | 409 × 41 | Previous version · 32px / 700 |
| previous-version-sub | text | 87, 456 | 409 × 56 | Check valid slot · 24px / 400 |
| previous-version-value | text | 496, 413 | 158 × 99 | — · 27px / 600 |
| previous-version-rule | block | 30, 515 | 624 × 3 | #B8B8B8 |
| check-update-bg | block | 30, 535 | 624 × 94 | #202020 |
| check-update-icon | icon | 47, 566 | 32 × 33 | update · Firmware update |
| check-update-label | text | 89, 540 | 553 × 85 | Check for update · 29px / 600 |
| rollback-bg | block | 30, 644 | 624 × 95 | #FAFAF7 |
| rollback-icon | icon | 47, 675 | 32 × 33 | rollback · Previous firmware |
| rollback-label | text | 89, 649 | 553 × 85 | Previous version · 29px / 600 |
| rollback-warning | text | 30, 766 | 624 × 104 | Rolling back does not restore / user data. · 27px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 30, 59, 94, 95 | Return to previous screen and focus |
| 2 | check-update | 30, 535, 624, 94 | Check actual channel and verified compatible release |
| 3 | rollback | 30, 644, 624, 95 | Open safe rollback preflight; disable if no valid slot |

### METALIO / FR

[Visual](../visual-mockups/metalio/fr/11-firmware.svg) · [Exact JSON geometry](../technical-layouts/metalio/fr/11-firmware.json)

| Element | Type | Native x, y | Native w × h | Style / role |
|---|---|---|---|---|
| canvas | block | 0, 0 | 684 × 1216 | #FAFAF7 |
| status-time | text | 30, 7 | 161 × 40 | 14:27 · 25px / 600 |
| status-wifi | icon | 498, 15 | 25 × 25 | wifi · Wi-Fi |
| status-percent | text | 533, 7 | 72 × 40 | 84% · 25px / 600 |
| status-battery | icon | 615, 15 | 32 × 32 | battery · Batterie |
| status-rule | block | 30, 55 | 624 × 2 | #B8B8B8 |
| header-back-icon | icon | 53, 89 | 33 × 32 | back · Retour |
| screen-title | text | 129, 64 | 525 × 69 | Mises à jour · 50px / 700 |
| installed-icon | icon | 35, 203 | 32 × 32 | info · À propos |
| installed-title | text | 87, 170 | 409 × 41 | Version installée · 32px / 700 |
| installed-sub | text | 87, 213 | 409 × 56 | OrbitInk · example · 24px / 400 |
| installed-value | text | 496, 170 | 158 × 99 | 0.1.0 · 27px / 600 |
| installed-rule | block | 30, 273 | 624 × 2 | #B8B8B8 |
| channel-icon | icon | 35, 325 | 32 × 32 | update · Mise à jour |
| channel-title | text | 87, 291 | 409 × 41 | Canal · 32px / 700 |
| channel-sub | text | 87, 335 | 409 × 55 | Sélection actuelle · 24px / 400 |
| channel-value | text | 496, 291 | 158 × 99 | Beta · 27px / 600 |
| channel-rule | block | 30, 394 | 624 × 3 | #B8B8B8 |
| previous-version-icon | icon | 35, 446 | 32 × 32 | rollback · Version précédente |
| previous-version-title | text | 87, 413 | 409 × 41 | Version précédente · 32px / 700 |
| previous-version-sub | text | 87, 456 | 409 × 56 | Vérifier le slot · 24px / 400 |
| previous-version-value | text | 496, 413 | 158 × 99 | — · 27px / 600 |
| previous-version-rule | block | 30, 515 | 624 × 3 | #B8B8B8 |
| check-update-bg | block | 30, 535 | 624 × 94 | #202020 |
| check-update-icon | icon | 47, 566 | 32 × 33 | update · Mise à jour |
| check-update-label | text | 89, 540 | 553 × 85 | Rechercher une mise à jour · 29px / 600 |
| rollback-bg | block | 30, 644 | 624 × 95 | #FAFAF7 |
| rollback-icon | icon | 47, 675 | 32 × 33 | rollback · Version précédente |
| rollback-label | text | 89, 649 | 553 × 85 | Version précédente · 29px / 600 |
| rollback-warning | text | 30, 766 | 624 × 104 | Le retour de version ne restaure / pas les données utilisateur. · 27px / 400 |

| Focus order | Hit ID | Native x, y, w, h | Action |
|---|---|---|---|
| 1 | header-back | 30, 59, 94, 95 | Return to previous screen and focus |
| 2 | check-update | 30, 535, 624, 94 | Check actual channel and verified compatible release |
| 3 | rollback | 30, 644, 624, 95 | Open safe rollback preflight; disable if no valid slot |


## Acceptance

Compare exact device and language fixtures against R3, then check large UI scale, long text, normal/empty/error states, touch and physical controls. Use current data and existing capabilities; no runtime SVG renderer or new framebuffer. Report cumulative flash, RAM/PSRAM, render and refresh deltas, preserve OTA margin. Simulator is not hardware proof. Any significant deviation requires explicit justification and approval. See [acceptance](../visual-acceptance.md).
