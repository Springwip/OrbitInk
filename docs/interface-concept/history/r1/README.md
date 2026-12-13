# OrbitInk interface concept 01

> [!NOTE]
> Historical: the R1 concept gallery (December 2026), superseded by R3 ([screen index](../../README.md)).
> Kept because lot documents cite these mockups.


**Design proposal only. No firmware changes.** These original vector mockups illustrate the editorial monochrome direction discussed for OrbitInk Next. All book covers, reading data, status values and device information are illustrative; they are not simulator screenshots or measured results. SVGs are editable design references, not assets to embed into the firmware. The French labels are examples; English, French and European Portuguese (PT2) must be validated independently.

## Gallery

| A4 home (original concept) | A4 home (compact proposal) |
| --- | --- |
| ![Home](mockups/01-home.svg) | ![Compact home](mockups/01b-home-compact.svg) |

| Local library | Remote catalog |
| --- | --- |
| ![Library](mockups/02-library.svg) | ![Catalog](mockups/03-catalog.svg) |

| Statistics | Reader menu |
| --- | --- |
| ![Statistics](mockups/04-statistics.svg) | ![Reader menu](mockups/05-reader-menu.svg) |

| Dictionary | Settings |
| --- | --- |
| ![Dictionary](mockups/06-dictionary.svg) | ![Settings](mockups/07-settings.svg) |

| Diagnostics | Metalio adaptive home |
| --- | --- |
| ![Diagnostics](mockups/08-diagnostics.svg) | ![Metalio](mockups/10-metalio-home.svg) |

### Web portal

![Web portal](mockups/09-web-portal.svg)

### Shared components

![Component specimens](mockups/11-components.svg)

## Implementation guidance

See [Design system and engineering constraints](../../../design-system.md) and [Validation and rollout](validation.md). The mockups use native portrait pixel dimensions (A4: 552 × 768; Metalio: 684 × 1216). They do not establish physical readability, supported touch targets or runtime performance. Prefer the compact A4 alternative as the initial implementation target, subject to testing on the device. All concepts are subject to existing feature and hardware constraints.
