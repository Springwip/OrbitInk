<div align="center">

<img src="assets/branding/orbitink-banner.svg" alt="OrbitInk — Your reading. In sync." width="100%">

# OrbitInk · Interface Design

**Editorial · Minimal · Connected**

Permanent design and UX reference for EEGO Reader A4 and Metalio E-Ink 4 Plus.

[Screen specifications](#screen-specifications) · [Design rules](#design-and-engineering-rules) · [Validation](#visual-and-technical-acceptance)

</div>

> [!IMPORTANT]
> **Documentation only.** This branch contains no firmware source, build tools, SDK, executable implementation or releases. All mockups are design references with fictional data, not simulator screenshots or hardware validation. For the firmware, see [main](https://github.com/Springwip/OrbitInk/tree/main).

## Design intent

A distinctive editorial monochrome interface, optimized for small E-Ink displays, reading comfort, BookOrbit integration and customization. The R2 specification is the current design contract. R1 concepts remain available for comparison; R2 supersedes incompatible R1 geometry. Preserve existing features and favor shared, lightweight rendering components.

## Interface preview

| EEGO Reader A4 | Metalio E-Ink 4 Plus |
| --- | --- |
| <img src="docs/interface-concept/annotated-mockups/a4/01-home.svg" width="260" alt="A4 home concept"> | <img src="docs/interface-concept/annotated-mockups/metalio/01-home.svg" width="260" alt="Metalio home concept"> |
| 552 × 768 · compact home | 684 × 1216 · additional vertical content |

| Library | BookOrbit catalog | Statistics |
| --- | --- | --- |
| <img src="docs/interface-concept/annotated-mockups/a4/02-library.svg" width="200" alt="Library"> | <img src="docs/interface-concept/annotated-mockups/a4/03-catalog.svg" width="200" alt="Catalog"> | <img src="docs/interface-concept/annotated-mockups/a4/04-statistics.svg" width="200" alt="Statistics"> |
| Reading menu | Dictionary | Settings |
| <img src="docs/interface-concept/annotated-mockups/a4/05-reader.svg" width="200" alt="Reading menu"> | <img src="docs/interface-concept/annotated-mockups/a4/06-dictionary.svg" width="200" alt="Dictionary"> | <img src="docs/interface-concept/annotated-mockups/a4/07-settings.svg" width="200" alt="Settings"> |

### Local web portal

<img src="docs/interface-concept/mockups/09-web-portal.svg" alt="R1 desktop portal concept" width="100%">

*Concepts only. The web preview is the R1 desktop reference; R2 defines responsive desktop, tablet and mobile behavior.*

## Device geometry

| Portrait display | EEGO Reader A4 | Metalio E-Ink 4 Plus |
| --- | ---: | ---: |
| Native resolution | 552 × 768 px | 684 × 1216 px |
| Nominal density | 238 ppi | 297 ppi |
| Derived active area | 58.9 × 82.0 mm | 58.5 × 104.0 mm |
| Outer margin | 24 px | 30 px |
| Normal action height target | 76 px | 95 px |
| Main navigation height | 80 px | 100 px |

The screens have almost identical physical widths. Metalio gains vertical space, not smaller controls. These nominal targets require validation with actual font metrics, drawable bounds and physical touch tests. [Responsive layout rules](docs/interface-concept/responsive-layouts.md).

## Screen specifications

**37 SVG mockups: 12 original concepts and 25 device-specific R2 studies. 15 specification documents.**

| Screen | Specification | A4 | Metalio |
| --- | --- | --- | --- |
| Home | [Contract](docs/interface-concept/specifications/01-home.md) | [SVG](docs/interface-concept/annotated-mockups/a4/01-home.svg) | [SVG](docs/interface-concept/annotated-mockups/metalio/01-home.svg) |
| Library | [Contract](docs/interface-concept/specifications/02-library.md) | [SVG](docs/interface-concept/annotated-mockups/a4/02-library.svg) | [SVG](docs/interface-concept/annotated-mockups/metalio/02-library.svg) |
| BookOrbit catalog | [Contract](docs/interface-concept/specifications/03-catalog.md) | [SVG](docs/interface-concept/annotated-mockups/a4/03-catalog.svg) | [SVG](docs/interface-concept/annotated-mockups/metalio/03-catalog.svg) |
| Reading statistics | [Contract](docs/interface-concept/specifications/04-statistics.md) | [SVG](docs/interface-concept/annotated-mockups/a4/04-statistics.svg) | [SVG](docs/interface-concept/annotated-mockups/metalio/04-statistics.svg) |
| EPUB reading menu | [Contract](docs/interface-concept/specifications/05-reader.md) | [SVG](docs/interface-concept/annotated-mockups/a4/05-reader.svg) | [SVG](docs/interface-concept/annotated-mockups/metalio/05-reader.svg) |
| Dictionary | [Contract](docs/interface-concept/specifications/06-dictionary.md) | [SVG](docs/interface-concept/annotated-mockups/a4/06-dictionary.svg) | [SVG](docs/interface-concept/annotated-mockups/metalio/06-dictionary.svg) |
| Settings | [Contract](docs/interface-concept/specifications/07-settings.md) | [SVG](docs/interface-concept/annotated-mockups/a4/07-settings.svg) | [SVG](docs/interface-concept/annotated-mockups/metalio/07-settings.svg) |
| Diagnostics | [Contract](docs/interface-concept/specifications/08-diagnostics.md) | [SVG](docs/interface-concept/annotated-mockups/a4/08-diagnostics.svg) | [SVG](docs/interface-concept/annotated-mockups/metalio/08-diagnostics.svg) |
| Annotations | [Contract](docs/interface-concept/specifications/09-annotations.md) | [SVG](docs/interface-concept/annotated-mockups/a4/09-annotations.svg) | [SVG](docs/interface-concept/annotated-mockups/metalio/09-annotations.svg) |
| Keyboard | [Contract](docs/interface-concept/specifications/10-keyboard.md) | [SVG](docs/interface-concept/annotated-mockups/a4/10-keyboard.svg) | [SVG](docs/interface-concept/annotated-mockups/metalio/10-keyboard.svg) |
| Firmware management | [Contract](docs/interface-concept/specifications/11-firmware.md) | [SVG](docs/interface-concept/annotated-mockups/a4/11-firmware.svg) | [SVG](docs/interface-concept/annotated-mockups/metalio/11-firmware.svg) |
| Audio (Metalio only) | [Contract](docs/interface-concept/specifications/12-audio.md) | Not applicable | [SVG](docs/interface-concept/annotated-mockups/metalio/12-audio.svg) |
| Startup and sleep | [Contract](docs/interface-concept/specifications/13-system.md) | [SVG](docs/interface-concept/annotated-mockups/a4/13-system.svg) | [SVG](docs/interface-concept/annotated-mockups/metalio/13-system.svg) |
| Web portal | [Contract](docs/interface-concept/specifications/14-web-portal.md) | [Desktop concept](docs/interface-concept/mockups/09-web-portal.svg) | Shared portal |

[Full R2 reference index](docs/interface-concept/README.md) · [Original R1 concepts](docs/interface-concept/mockups/)

## Design and engineering rules

| Document | Scope |
| --- | --- |
| [Global requirements](docs/interface-concept/specifications/00-global-rules.md) | Normative design intent and scope |
| [Design system](docs/design-system.md) | Visual identity and shared rendering |
| [Components](docs/interface-concept/components.md) | Layout tokens, control dimensions and states |
| [Interactions](docs/interface-concept/interactions.md) | Touch, physical buttons, focus and navigation |
| [Responsive layouts](docs/interface-concept/responsive-layouts.md) | Physical sizing and device adaptation |
| [Visual acceptance](docs/interface-concept/visual-acceptance.md) | Screen-by-screen conformity |
| [Validation and rollout](docs/interface-concept/validation.md) | Baselines, measurements, tests and approval |

Use Inter and Inter Bold, existing rendering primitives, shared adaptive metrics and EN/FR/PT2 translations. Preserve reading fonts and reading-language resources, widgets, existing settings and themes. Do not add a GUI framework, runtime SVG renderer or full-screen buffers. The proposed incremental UI flash target is 32 KiB, subject to measured feasibility and approval of justified deviations; no partition changes for visual reasons.

## Visual and technical acceptance

For each screen, record the design revision and implementation commit, compare the previous interface, R2 target and actual simulator capture with identical representative fixtures, and document deviations. Check all supported languages, available physical controls and touch, long strings, normal and large UI scale, relevant empty/loading/error states and native display geometry. Measure flash, RAM/PSRAM, render times, refresh behavior and hardware battery impact. Simulator validation is not physical validation. A4 physical acceptance remains mandatory; Metalio physical acceptance awaits hardware availability. Do not mark unresolved design deviations as complete.

## Branch governance

- This is the permanent independent design reference, maintained without syncing firmware branches.
- Implement in [develop/orbitink-next](https://github.com/Springwip/OrbitInk/tree/develop/orbitink-next) or the relevant active development branch, using current firmware code.
- Reference exact design commits or selectively transfer approved design documents and assets. **Never merge this entire branch or cherry-pick its cleanup commit into a firmware branch.** The cleanup intentionally removes firmware files from this tree.
- Preserve each destination branch's README. Keep this README and the design index aligned with the current design revision.
- No firmware builds, CI workflows, submodules or releases belong here. Retain the branch beyond OrbitInk Next.

## Personal project and licensing

OrbitInk is a strictly personal project, shared as-is. No external support, feature requests, individual issue follow-up, release schedule or maintenance commitment. Hardware targets: EEGO Reader A4 and Metalio E-Ink 4 Plus only.

OrbitInk builds on [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader), [CrossInk](https://github.com/uxjulia/CrossInk), [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit) and [BookOrbit](https://github.com/bookorbit/bookorbit), and is independent of those projects. Preserve all applicable credits and licenses: [LICENSE](LICENSE) · [NOTICE.md](NOTICE.md).

[Return to the firmware repository](https://github.com/Springwip/OrbitInk/tree/main)
