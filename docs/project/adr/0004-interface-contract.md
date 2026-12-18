# ADR-0004 — Interface design and navigation

Status: Accepted direction; revised screen qualification open (18 December 2026). Requirements: P-04, P-05, P-06, P-07, P-09.

## Context

The R3 design and subsequent book-first visual proposal established an editorial look, but independent screen mockups can omit routes and device constraints. Beta.4 local patches and initial A4 feedback require a coherent product contract.

## Alternatives

Copy a reference firmware interface; implement isolated visual mockups verbatim; or build an original, consistent OrbitInk interface around its actual functions and target capabilities.

## Decision

Keep a reading-first original design, official branding, strong editorial title hierarchy, restrained layout and shared components. Four primary destinations: Home, Books, BookOrbit, Settings. The accepted 18 December reading-first refinement retains this decision: one shared book detail, direct resume and switching, catalogue-first BookOrbit, one stable settings hierarchy. Specific controls, routes, data semantics, settings groups and exceptions are defined in [RFC-0001](../rfc/0001-beta4-interface.md), which takes precedence for its approved changes. No functional removal to fit a picture. EN/FR UI with preserved book metadata coverage. The [design system](../../interface-concept/design-system.md) and [native geometry](../../interface-concept/technical-layouts/beta4.json) define roles, coordinates, strokes, assets and states. Technical feasibility may be challenged with evidence; visual changes require explicit resolution rather than ad-hoc choices. Designs are target-specific, content-aware and qualify tactile/physical input, focus and return paths.

## Consequences

R3 artifacts remain traceable; revise affected specs when the beta.4 change is qualified. Use existing activity and rendering components, avoid a new navigation stack or competing data store, and retain prior functionality. Screen acceptance requires native geometry, action-state matrix, simulator checks and actual device validation. The first A4 photos establish actionable feedback, not complete acceptance. Any new major interaction or theme requires a new proposal.

Sources: [design document](../DESIGN.md), [R3 reference](../../interface-concept/README.md), [RFC-0001](../rfc/0001-beta4-interface.md).
