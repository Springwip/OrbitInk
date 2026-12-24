# OrbitInk interface

This folder describes the beta.4 design and its [revision for beta.8](design-system.md#revision-of-24-december-2026-210-beta8), which takes precedence. See the [reader gallery](../../README.md#from-your-library-to-the-page) for screenshots from the A4 simulator. For affected screens it supersedes R3. Use the [project RFC](../project/rfc/0001-beta4-interface.md) for behaviour, this directory for appearance. Do not invent alternative visual rules.

- [Design system](design-system.md) — all font roles, exact black/white, native stroke widths, spacing and states.
- [Native geometry (A4 and Metalio, EN/FR)](technical-layouts/beta4.json) — 14 templates per target with integer rectangles, baselines, icon keys, hit actions and scroll rules.
- Visual sheets: [A4 FR](visual-mockups/a4/beta4-fr.svg) · [A4 EN](visual-mockups/a4/beta4-en.svg) · [Metalio FR](visual-mockups/metalio/beta4-fr.svg) · [Metalio EN](visual-mockups/metalio/beta4-en.svg). Illustrations with fixture data and preview serif substitute, not simulator/hardware evidence.
- [Components](components.md) · [Responsive/layout](responsive-layouts.md) · [Interactions](interactions.md) · [Icons](icons/README.md) · [Visual acceptance](visual-acceptance.md).

## Screen map

| Screen | Contract |
| --- | --- |
| Home, In progress | [01](specifications/01-home.md); JSON home/in-progress |
| Library, Series, local/remote detail, full synopsis | [02](specifications/02-library.md); JSON library/series/book-local/book-remote/synopsis-full |
| BookOrbit, remote results | [03](specifications/03-catalog.md); JSON bookorbit/catalog-results |
| Reading stats | [04](specifications/04-statistics.md); JSON statistics |
| Reader menu | [05](specifications/05-reader.md); JSON reader-menu |
| Settings and subpages | [07](specifications/07-settings.md); JSON settings/settings-subpage |
| Empty / offline / error | JSON empty template and each screen's state rules |
| Dictionary, Diagnostics, Annotations, Keyboard, Firmware, System, Web portal | Existing [specifications](specifications/) and per-device/language [R3 JSON](technical-layouts/), with central visual tokens and state rules applied; no speculative functionality |
| Audio | [Historical R3 study](https://github.com/Springwip/OrbitInk/blob/62d0a3a4116b28b6a520b0bcb22b1330da834f11/docs/interface-concept/specifications/12-audio.md) only, not beta.4 functionality |

Superseded R3 [visuals and geometry](https://github.com/Springwip/OrbitInk/tree/62d0a3a4116b28b6a520b0bcb22b1330da834f11/docs/interface-concept) and [screen index](https://github.com/Springwip/OrbitInk/blob/62d0a3a4116b28b6a520b0bcb22b1330da834f11/docs/interface-concept/screen-index.json) are retained in Git history, not as competing working-tree specifications. [Simulator captures](https://github.com/Springwip/OrbitInk/tree/f59a5b48183172b20b9975cb2652769aa5a53cb4/docs/interface-concept/evidence/r3) remain baseline evidence.
The icon library uses one canonical SVG per symbol in `assets/orbitink-icons/`; separate sized vector copies are retired. R3 JSON remains geometry reference for unaffected tools only, not authority over current tokens and RFC. Prior interface reference is pinned at [b0c97c1889ff](https://github.com/Springwip/OrbitInk/tree/b0c97c1889ff243c59a87cab52d0afec53bdc5c4/docs/interface-concept); no old mockup is proof of delivered new UI. Update affected native captures only after implementation, with real commit/device provenance. The web portal is unchanged by this firmware visual revision.
