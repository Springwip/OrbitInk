# OrbitInk R3 · visual and technical reference

[Overview with previews](overview.md) · [Design system R3](design-system.md) · [Icon family](icons/README.md) · [R1 concept (historical)](history/r1/README.md)

R3 supersedes the inaccurate R2 visuals. Current design references are individual SVGs plus paired machine-readable JSON; 90 native firmware screen/state studies, six responsive web layouts, 96 geometry JSON files. All examples fictional. EN and FR only. See [global rules](specifications/00-global-rules.md), [physical geometry](responsive-layouts.md), [components](components.md), [interactions](interactions.md), [validation](validation.md), [visual acceptance](visual-acceptance.md). Old visuals remain accessible in Git history, not active design folders.

| Screen | Contract | A4 | Metalio |
|---|---|---|---|
| Home | [Specification](specifications/01-home.md) | [EN](visual-mockups/a4/en/01-home.svg) · [FR](visual-mockups/a4/fr/01-home.svg) | [EN](visual-mockups/metalio/en/01-home.svg) · [FR](visual-mockups/metalio/fr/01-home.svg) |
| Library | [Specification](specifications/02-library.md) | [EN](visual-mockups/a4/en/02-library.svg) · [FR](visual-mockups/a4/fr/02-library.svg) | [EN](visual-mockups/metalio/en/02-library.svg) · [FR](visual-mockups/metalio/fr/02-library.svg) |
| BookOrbit catalog | [Specification](specifications/03-catalog.md) | [EN](visual-mockups/a4/en/03-catalog.svg) · [FR](visual-mockups/a4/fr/03-catalog.svg) | [EN](visual-mockups/metalio/en/03-catalog.svg) · [FR](visual-mockups/metalio/fr/03-catalog.svg) |
| Statistics | [Specification](specifications/04-statistics.md) | [EN](visual-mockups/a4/en/04-statistics.svg) · [FR](visual-mockups/a4/fr/04-statistics.svg) | [EN](visual-mockups/metalio/en/04-statistics.svg) · [FR](visual-mockups/metalio/fr/04-statistics.svg) |
| Reader menu | [Specification](specifications/05-reader.md) | [EN](visual-mockups/a4/en/05-reader.svg) · [FR](visual-mockups/a4/fr/05-reader.svg) | [EN](visual-mockups/metalio/en/05-reader.svg) · [FR](visual-mockups/metalio/fr/05-reader.svg) |
| Dictionary | [Specification](specifications/06-dictionary.md) | [EN](visual-mockups/a4/en/06-dictionary.svg) · [FR](visual-mockups/a4/fr/06-dictionary.svg) | [EN](visual-mockups/metalio/en/06-dictionary.svg) · [FR](visual-mockups/metalio/fr/06-dictionary.svg) |
| Settings | [Specification](specifications/07-settings.md) | [EN](visual-mockups/a4/en/07-settings.svg) · [FR](visual-mockups/a4/fr/07-settings.svg) | [EN](visual-mockups/metalio/en/07-settings.svg) · [FR](visual-mockups/metalio/fr/07-settings.svg) |
| Diagnostics | [Specification](specifications/08-diagnostics.md) | [EN](visual-mockups/a4/en/08-diagnostics.svg) · [FR](visual-mockups/a4/fr/08-diagnostics.svg) | [EN](visual-mockups/metalio/en/08-diagnostics.svg) · [FR](visual-mockups/metalio/fr/08-diagnostics.svg) |
| Annotations | [Specification](specifications/09-annotations.md) | [EN](visual-mockups/a4/en/09-annotations.svg) · [FR](visual-mockups/a4/fr/09-annotations.svg) | [EN](visual-mockups/metalio/en/09-annotations.svg) · [FR](visual-mockups/metalio/fr/09-annotations.svg) |
| Keyboard | [Specification](specifications/10-keyboard.md) | [EN](visual-mockups/a4/en/10-keyboard.svg) · [FR](visual-mockups/a4/fr/10-keyboard.svg) | [EN](visual-mockups/metalio/en/10-keyboard.svg) · [FR](visual-mockups/metalio/fr/10-keyboard.svg) |
| Firmware | [Specification](specifications/11-firmware.md) | [EN](visual-mockups/a4/en/11-firmware.svg) · [FR](visual-mockups/a4/fr/11-firmware.svg) | [EN](visual-mockups/metalio/en/11-firmware.svg) · [FR](visual-mockups/metalio/fr/11-firmware.svg) |
| Audio (Metalio only) | [Specification](specifications/12-audio.md) | — | [EN](visual-mockups/metalio/en/12-audio.svg) · [FR](visual-mockups/metalio/fr/12-audio.svg) |
| Startup / sleep | [Specification](specifications/13-system.md) | [EN](visual-mockups/a4/en/13-system.svg) · [FR](visual-mockups/a4/fr/13-system.svg) | [EN](visual-mockups/metalio/en/13-system.svg) · [FR](visual-mockups/metalio/fr/13-system.svg) |
| Web portal | [Specification](specifications/14-web-portal.md) | [Desktop](visual-mockups/web/desktop/en/14-web-portal.svg) | [Mobile](visual-mockups/web/mobile/en/14-web-portal.svg) |

## Additional state studies

- 01-home: [empty (A4 EN)](visual-mockups/a4/en/01-home-empty.svg), [offline (A4 EN)](visual-mockups/a4/en/01-home-offline.svg); same filenames under A4 FR and Metalio EN/FR.
- 02-library: [empty (A4 EN)](visual-mockups/a4/en/02-library-empty.svg); same filenames under A4 FR and Metalio EN/FR.
- 03-catalog: [offline (A4 EN)](visual-mockups/a4/en/03-catalog-offline.svg); same filenames under A4 FR and Metalio EN/FR.
- 04-statistics: [empty (A4 EN)](visual-mockups/a4/en/04-statistics-empty.svg); same filenames under A4 FR and Metalio EN/FR.
- 06-dictionary: [indexing (A4 EN)](visual-mockups/a4/en/06-dictionary-indexing.svg); same filenames under A4 FR and Metalio EN/FR.
- 08-diagnostics: [error (A4 EN)](visual-mockups/a4/en/08-diagnostics-error.svg); same filenames under A4 FR and Metalio EN/FR.
- 09-annotations: [empty (A4 EN)](visual-mockups/a4/en/09-annotations-empty.svg); same filenames under A4 FR and Metalio EN/FR.
- 11-firmware: [error (A4 EN)](visual-mockups/a4/en/11-firmware-error.svg); same filenames under A4 FR and Metalio EN/FR.
- 13-system: [error (A4 EN)](visual-mockups/a4/en/13-system-error.svg); same filenames under A4 FR and Metalio EN/FR.

## Geometry

Every SVG has a corresponding path under [technical-layouts](technical-layouts/) with .json extension. Native coordinates, reference coordinates, typography, icon IDs, visual roles, touch rectangles and focus order. All icon geometry comes from [the icon family](icons/README.md); use native-size export or render exact target from vector. Generic battery references in layout tables are dynamic as per [battery state contract](icons/battery.md). Normal/state SVGs are design previews, not simulator captures. Other states, large UI scale, landscape and physical tests require actual implementation validation. [Screen index JSON](screen-index.json).
