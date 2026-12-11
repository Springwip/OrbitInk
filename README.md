<div align="center">

<img src="assets/branding/orbitink-banner.svg" alt="OrbitInk — Your reading. In sync." width="100%">

# OrbitInk — Interface design reference

**Editorial · Minimal · Connected**

</div>

> [!IMPORTANT]
> This permanent, documentation-only branch is the reference for OrbitInk interface design. It contains specifications, editable vector mockups, branding resources and licensing notices. It contains no firmware, build system, SDK or executable implementation. Mockups are not simulator screenshots or evidence of validated performance.

## Purpose

Explore the visual identity and lightweight adaptive interface of OrbitInk for the EEGO Reader A4 and Metalio E-Ink 4 Plus. Preserve the reading experience, BookOrbit integration, personalization and existing recovery behavior. The compact A4 home is the recommended first prototype; the larger Metalio display may use additional content after physical validation.

## R2: normative screen specifications

The design reference now includes device-specific native-resolution layouts and explicit screen contracts, physical-size targets, interaction rules and visual acceptance. [Read the R2 specification index](docs/interface-concept/README.md). R1 mockups remain as historical references; R2 supersedes incompatible geometry. No firmware changes.

## Design references

| Original A4 concept | Compact A4 proposal |
| --- | --- |
| ![Original home](docs/interface-concept/mockups/01-home.svg) | ![Compact home](docs/interface-concept/mockups/01b-home-compact.svg) |

- [R2 specification index: 25 native-resolution mockups, 15 specifications, and original R1 concepts](docs/interface-concept/README.md)
- [Design system and lightweight engineering constraints](docs/design-system.md)
- [Validation, budgets and rollout](docs/interface-concept/validation.md)

## Branch role

This permanent branch is the authoritative design reference, independent of the firmware working tree. Its original history starts from `main` at `894f679`; the current tree has been deliberately reduced to documentation and design assets in a normal commit, without rewriting history.

- Maintain specifications and mockups here as the design evolves. No synchronization with the firmware branches is required.
- Implement approved designs in [develop/orbitink-next](https://github.com/Springwip/OrbitInk/tree/develop/orbitink-next) or the relevant active development branch, using the current firmware code there.
- Transfer approved design files selectively or reference their exact commit. Do not merge or cherry-pick the cleanup commit into a firmware branch: it removes firmware files from this branch by design. Preserve each destination branch's README.
- Keep this branch after OrbitInk Next is complete. No firmware builds, releases, CI workflows or submodules belong here.
- Actual simulator screenshots, measured performance and physical validation belong to implementation evidence; link to their exact revisions when reviewing design conformity.

## Personal project

OrbitInk is a strictly personal project, shared as-is, with no user support, feature requests, external issue follow-up, release schedule or maintenance commitment. Only EEGO Reader A4 and Metalio E-Ink 4 Plus are intended hardware targets. Interface languages: English, French and European Portuguese (PT2). Reading language support remains independent.

## Acknowledgements and licensing

OrbitInk builds on the remarkable work of [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader), [CrossInk](https://github.com/uxjulia/CrossInk), [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit) and [BookOrbit](https://github.com/bookorbit/bookorbit). It is independent and not endorsed by these projects. Original copyright notices and license obligations remain preserved in [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md).

For the main firmware overview see [main](https://github.com/Springwip/OrbitInk/tree/main).
