# OrbitInk icons

![Current icon family](gallery.svg)

The [85 canonical SVGs](../../../assets/orbitink-icons/) are the **single source of truth** for icon geometry. The [semantic index](manifest.json) maps each icon key to its English/French label and repository-relative source. The gallery is an illustrative overview, not a second editable icon collection.

All vectors use a 24-unit viewBox. The native rendering contract is in the [design system](../design-system.md). Production masks are generated with `scripts/generate_icons.py` from the canonical sources and the firmware manifests. Sizes are 26/32 px (main), 20/25 px (small), 48/60 px (large) on A4/Metalio respectively, fitted to the pixel grid with a monochrome cutoff. Touch targets are independent of the icon size. See [battery rules](battery.md).

There is no need to commit separate SVG copies at each display size: vector sources are resolution-independent. The [former size-specific exports and gallery](https://github.com/Springwip/OrbitInk/tree/62d0a3a4116b28b6a520b0bcb22b1330da834f11/docs/interface-concept/icons) remain available in Git history. Edit the canonical vector, regenerate the relevant native bitmap and update the preview if the symbol changes.
