# OrbitInk icons

These are the monochrome R3 icons from the [design reference](../../docs/interface-concept/icons/README.md). The firmware uses one-bit bitmaps rather than rendering SVGs on the reader.

Run `scripts/generate_all_icons.sh` to regenerate the icon headers. Each icon is fitted to the pixel grid of every size before it is rasterised (see [UI font and icon rendering](../../docs/development/ui-font-rendering.md)). The manifests in `src/components/icons/` select the sizes used by each device:

- `orbitInkIcons.manifest`: 26 / 32 px (A4 / Metalio).
- `orbitInkSmallIcons.manifest`: 20 / 25 px.
- `orbitInkLargeIcons.manifest`: 48 / 60 px.

The vectors share a 24-unit viewBox and a 1.7-unit stroke (1.5 for the battery). The battery is drawn dynamically by `OrbitInkUi::drawBattery()` with three segments; see [battery states](../../docs/interface-concept/icons/battery.md).

The icons are covered by OrbitInk's [MIT license](../../LICENSE).
