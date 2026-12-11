<div align="center">

<img src="assets/branding/orbitink-banner.svg" alt="OrbitInk — Your reading. In sync." width="100%">

# OrbitInk · Interface Design R3

**Editorial · Minimal · Connected · Book-first**

Permanent design-only reference for EEGO Reader A4 and Metalio E-Ink 4 Plus.

[Screen index](docs/interface-concept/README.md) · [Design system](docs/design-system.md) · [Icon library](assets/icons/README.md)

</div>

> [!IMPORTANT]
> No firmware source or executable implementation. R3 replaces R2 as the active design reference. These are editable vector concepts with fictional data, not simulator screenshots or evidence of physical validation. The official logo is unchanged.

## Device previews

| EEGO A4 · 552×768 | Metalio · 684×1216 |
|---|---|
| <img src="docs/interface-concept/visual-mockups/a4/en/01-home.svg" width="260" alt="A4 home R3"> | <img src="docs/interface-concept/visual-mockups/metalio/en/01-home.svg" width="260" alt="Metalio home R3"> |
| [FR](docs/interface-concept/visual-mockups/a4/fr/01-home.svg) | [FR](docs/interface-concept/visual-mockups/metalio/fr/01-home.svg) |

| Library | Catalog | Statistics |
|---|---|---|
| <img src="docs/interface-concept/visual-mockups/a4/en/02-library.svg" width="200" alt="02-library"> | <img src="docs/interface-concept/visual-mockups/a4/en/03-catalog.svg" width="200" alt="03-catalog"> | <img src="docs/interface-concept/visual-mockups/a4/en/04-statistics.svg" width="200" alt="04-statistics"> |
| Reader menu | Dictionary | Settings |
| <img src="docs/interface-concept/visual-mockups/a4/en/05-reader.svg" width="200" alt="05-reader"> | <img src="docs/interface-concept/visual-mockups/a4/en/06-dictionary.svg" width="200" alt="06-dictionary"> | <img src="docs/interface-concept/visual-mockups/a4/en/07-settings.svg" width="200" alt="07-settings"> |

### Web portal

<img src="docs/interface-concept/visual-mockups/web/desktop/en/14-web-portal.svg" width="100%" alt="Desktop portal R3">

[Tablet](docs/interface-concept/visual-mockups/web/tablet/en/14-web-portal.svg) · [Mobile](docs/interface-concept/visual-mockups/web/mobile/en/14-web-portal.svg)

## Icons

<img src="assets/icons/battery-states.svg" width="100%" alt="Three-segment battery levels and charging indicator">

[Complete icon gallery](assets/icons/gallery.svg) · [Individual SVGs and manifest](assets/icons/README.md) · [Battery state rules](assets/icons/battery.md)

74 named icons/states, five SVG sizes each: 16, 20, 26, 32 and 48 px (370 individual files). The same three-segment battery shell is used for 0, 1, 2 and 3 filled segments; charging separate.

## Reference contents

- 90 individual native device visuals (50 normal device/language combinations and 40 state variants), plus six web layouts.
- 96 matching JSON geometry files: native coordinates, blocks, text, icon roles, hit targets and focus order.
- 15 screen/global specifications and shared component, navigation, physical sizing and acceptance documents.
- EN and FR only; actual reading languages remain independent.

## Geometry and engineering

| Device | Native pixels | Nominal density | Derived active area |
|---|---|---|---|
| A4 | 552×768 | 238 ppi | 58.9×82.0 mm |
| Metalio | 684×1216 | 297 ppi | 58.5×104.0 mm |

Near-identical physical width; Metalio uses extra vertical space. Normal touch targets ~8 mm, 76 reference px. Real font metrics, one-bit output and physical hardware validation required. Use existing rendering primitives and Inter/Inter Bold, shared tokens, no additional framework or runtime SVG renderer. No extra full-screen framebuffer. Preserve OTA margin, user customization and current functions. R3 main nav: Home / Library / BookOrbit / Settings; Stats via Home metrics and existing routes.

[Physical geometry](docs/interface-concept/responsive-layouts.md) · [Components](docs/interface-concept/components.md) · [Interactions](docs/interface-concept/interactions.md) · [Visual acceptance](docs/interface-concept/visual-acceptance.md) · [Validation](docs/interface-concept/validation.md)

## Governance

Permanent documentation-only branch. Implement in [develop/orbitink-next](https://github.com/Springwip/OrbitInk/tree/develop/orbitink-next) or active firmware branch. Reference exact revision or transfer approved design files selectively. Never merge this branch or cherry-pick cleanup commits into firmware. Old R1/R2 graphics removed from current tree, retained in Git history. No code, SDK, workflows or releases here. Maintain actual implementation evidence separately. Personal project shared as-is, no external support or maintenance commitment.

OrbitInk builds on CrossPoint Reader, CrossInk, CrossInk BookOrbit and BookOrbit. Original [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md) retained. [Firmware main](https://github.com/Springwip/OrbitInk/tree/main).
