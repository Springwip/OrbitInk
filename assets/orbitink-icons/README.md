# OrbitInk R3 icons

The 74 symbols of the OrbitInk R3 design (`design/orbitink-interface` at `e08d8d7`,
`assets/icons/26/*.svg` and `manifest.json`), copied unchanged: a 24-unit viewBox, a
1.7-unit stroke (1.5 for the battery outline). They are the same MIT-licensed work as the
rest of this repository.

The firmware carries no SVG renderer: `scripts/generate_icons.py --library orbitink`
rasterizes the icons a manifest lists to one-bit `freeink::Icon` headers at build-asset time.

| Manifest | Sizes (EEGO A4 / Metalio) | Use |
|---|---|---|
| `src/components/icons/orbitInkIcons.manifest` | 26 / 32 | every R3 icon |
| `src/components/icons/orbitInkSmallIcons.manifest` | 20 / 25 | status band, Resume pill, chevrons |
| `src/components/icons/orbitInkLargeIcons.manifest` | 48 / 60 | empty and error states |

The battery level is not rasterized: `OrbitInkUi::drawBattery()` draws the same outline,
terminal and three segment slots to whole pixels, so each segment keeps a white pixel
around it at both sizes (`battery.md` in the design branch).
