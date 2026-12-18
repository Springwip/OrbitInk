# OrbitInk interface

I wanted a calmer, book-first interface with clear typography, simple navigation and icons that read well on E-Ink. This is the R3 design reference for both readers.

[Preview gallery](overview.md) · [Design system](design-system.md) · [Icons](icons/README.md)

> R3 records the existing design baseline. The accepted beta.4 direction and
> first device feedback are tracked in [RFC-0001](../rfc/0001-beta4-interface.md).
> Follow the approved delta for affected screens; retain R3 for unchanged
> elements and history. Updated screen specifications and real captures are
> still to be reconciled and qualified.

## Screen references

The layouts are available in English and French for the [EEGO A4](visual-mockups/a4/) and [Metalio](visual-mockups/metalio/). The [web portal](visual-mockups/web/) has desktop, tablet and mobile versions.

Each SVG has a matching JSON file in [technical-layouts](technical-layouts/) with dimensions, typography and touch targets. The [screen index](screen-index.json) and [specifications](specifications/) cover individual screens, including empty, offline and error states. These are design mockups with example data, not screenshots.

## Implementation

Use the [global rules](specifications/00-global-rules.md), [components](components.md), [interactions](interactions.md) and [responsive layouts](responsive-layouts.md) when adapting a screen. Check the [validation guide](validation.md) and [visual acceptance](visual-acceptance.md) against the actual renderer.

The [original R1 concept](history/r1/README.md) is kept for reference. R3 remains the baseline for unaffected screens; the [original screen-by-screen index](https://github.com/Springwip/OrbitInk/blob/0ff18b60c19b5d8dc694f5247e804cfeb3e85d1d/docs/interface-concept/README.md) is also available in Git history.
