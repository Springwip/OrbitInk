<div align="center">

<img src="assets/branding/orbitink-banner.svg" alt="OrbitInk — Your reading. In sync." width="100%">

# OrbitInk — Interface design workshop

**Editorial · Minimal · Connected**

</div>

> [!IMPORTANT]
> This temporary design branch contains proposals and editable vector mockups only. It does not implement a new interface, provide a new firmware release, or claim validated performance. Do not flash it to test the design. The inherited firmware is unchanged.

## Purpose

Explore the visual identity and lightweight adaptive interface of OrbitInk for the EEGO Reader A4 and Metalio E-Ink 4 Plus. Preserve the reading experience, BookOrbit integration, personalization and existing recovery behavior. The compact A4 home is the recommended first prototype; the larger Metalio display may use additional content after physical validation.

## R2: normative screen specifications

The design reference now includes device-specific native-resolution layouts and explicit screen contracts, physical-size targets, interaction rules and visual acceptance. [Read the R2 specification index](docs/interface-concept/README.md). R1 mockups remain as historical references; R2 supersedes incompatible geometry. No firmware changes.

## Design references

| Original A4 concept | Compact A4 proposal |
| --- | --- |
| ![Original home](docs/interface-concept/mockups/01-home.svg) | ![Compact home](docs/interface-concept/mockups/01b-home-compact.svg) |

- [Full concept gallery: eight main screens, compact home, Metalio adaptation, web portal and components](docs/interface-concept/README.md)
- [Design system and lightweight engineering constraints](docs/design-system.md)
- [Validation, budgets and rollout](docs/interface-concept/validation.md)

## Branch role

This branch was created from main at `894f679` to avoid interfering with active OrbitInk Next development. It contains design documents and mockups only. Transfer approved design files selectively to `develop/orbitink-next`; preserve that branch's own README. No firmware implementation, release or merge into main or beta is authorized by this design proposal. Actual screenshots, measured performance and physical validation will follow implementation.

## Personal project

OrbitInk is a strictly personal project, shared as-is, with no user support, feature requests, external issue follow-up, release schedule or maintenance commitment. Only EEGO Reader A4 and Metalio E-Ink 4 Plus are intended hardware targets. Interface languages: English, French and European Portuguese (PT2). Reading language support remains independent.

## Acknowledgements and licensing

OrbitInk builds on the remarkable work of [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader), [CrossInk](https://github.com/uxjulia/CrossInk), [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit) and [BookOrbit](https://github.com/bookorbit/bookorbit). It is independent and not endorsed by these projects. Original copyright notices and license obligations remain preserved in [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md).

For the main firmware overview see [main](https://github.com/Springwip/OrbitInk/tree/main).
