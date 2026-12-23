# Project handbook

OrbitInk is a personal reading firmware, not a collection of unrelated experiments. The following documents define how the product is designed, built and qualified.

| Reference | What it governs |
| --- | --- |
| [Product design](DESIGN.md) | What the firmware must do, for whom, and how it should behave |
| [Technical architecture](ARCHITECTURE.md) | How the actual system is organised, its boundaries and invariants |
| [Delivery rules](IMPLEMENTATION.md) | Scope control, evidence and definition of done |
| [RFC register](rfc/index.md) | Proposals and bounded changes that require a design review |
| [Architecture decisions](adr/index.md) | Decisions that remain in force until explicitly superseded |

The [project scope](../../SCOPE.md) and [development cycle](../cycle-de-developpement.md) remain the owner's governing documents. The latter takes precedence for branches, numbering, releases and approval. The [engineering guide](../development/engineering-guide.md), [hardware contract](../development/hardware-capabilities.md), [documentation policy](../development/documentation-policy.md) and detailed subsystem guides remain applicable. This handbook does not replace them.

## How to use it

1. Read the scope, applicable RFC and decisions before starting a change. Confirm the source commit and the actual behaviour in code.
2. Record the reason, affected requirements, dependencies, device applicability, alternatives and verification plan. Correct defects without a new RFC when none of the accepted contracts changes.
3. Work in small, reversible commits on `develop`. Do not create branches or change release gates without the owner's approval.
4. Report evidence against the same requirements and acceptance criteria. Distinguish code inspection, test results, simulation and real-device observations.
5. Update the relevant references when a decision is accepted or a change is qualified. An accepted design is not proof that a feature is implemented.

Keep the documents short enough to use. Do not duplicate subsystem instructions, measurements or historical reports; link the source of truth instead. If a decision conflicts with a requirement, pause the affected change, record the alternative and seek a resolution rather than silently choosing one.

## Ownership

The owner sets product priorities, accepts changes to product contracts and approves physical tests and releases. Technical implementation is autonomous within that boundary. A design reviewer checks product and interaction coherence; an independent reviewer checks the implementation against the requirements and examines risks rather than merely repeating the implementation report.

## Baseline

This handbook was introduced on 18 December 2026 against `develop` commit [fa719ec8a132](https://github.com/Springwip/OrbitInk/tree/fa719ec8a132184548f5fadd819b06b560422607). The 18 December reading-first revision of RFC-0001 is the current approved target; the beta.4 interface work also has local patches and a first A4 test; those changes are not assumed to be present in this commit. Their accepted requirements and remaining qualification are tracked in [RFC-0001](rfc/0001-beta4-interface.md). No firmware is changed by this documentation.

## Design and engineering references

- [Interface reference](../interface-concept/README.md): R3 for unaffected screens, with the accepted beta.4 delta in RFC-0001; [simulator captures](https://github.com/Springwip/OrbitInk/tree/f59a5b48183172b20b9975cb2652769aa5a53cb4/docs/interface-concept/evidence/r3) are the R3 baseline, not the new beta.4 interface.
- [Beta.5 measurement protocol](rfc/0002-beta5-quality.md#measurement-protocol).
- [Upstream watch register](https://github.com/Springwip/OrbitInk/wiki/Upstream-watch) (Wiki, French): upstream candidates and decisions. Attributions and licences stay in [NOTICE.md](../../NOTICE.md).
- [Metalio hardware dossier](../metalio-4plus/README.md) and [development guides](../development/README.md).

## Previous references and evidence

Older material has been removed from the working tree and remains accessible at the pinned pre-consolidation revision [592c741a77fb](https://github.com/Springwip/OrbitInk/tree/592c741a77fb8aa7218e678c5c8a9267b09cb8d7). This is not a declaration that all older findings are closed. Review outstanding items against the implementation plan and actual code before freezing beta.4; carry unfinished quality items to beta.5 and defer new features to the next cycle.

| Archive | Contents |
| --- | --- |
| [R3 simulator captures](https://github.com/Springwip/OrbitInk/tree/f59a5b48183172b20b9975cb2652769aa5a53cb4/docs/interface-concept/evidence/r3) | Reference images for visual comparisons |
| [Metalio software test report](https://github.com/Springwip/OrbitInk/blob/f59a5b48183172b20b9975cb2652769aa5a53cb4/docs/metalio-4plus/rapport-de-tests.md) | Software results before hardware validation |
| [CrossPoint BookOrbit history](https://github.com/Springwip/OrbitInk/blob/f59a5b48183172b20b9975cb2652769aa5a53cb4/docs/history/crosspoint-bookorbit-changelog.md) | Changes before OrbitInk |
| [Pre-cleanup interface archive](https://github.com/Springwip/OrbitInk/tree/62d0a3a4116b28b6a520b0bcb22b1330da834f11/docs/interface-concept) | Superseded R3 Home, Library, Catalog, Statistics, Reader and Settings drawings/layouts; deferred audio study; earlier icon-size exports and screen index. Retained technical screens remain in the current design reference. |
| [OrbitInk Next reports and evidence](https://github.com/Springwip/OrbitInk/tree/592c741a77fb8aa7218e678c5c8a9267b09cb8d7/docs/orbitink-next) | Original roadmap, lot 1–5 reports, native tests, flash studies, R2/R3 conformance and differences, earlier simulator captures |
| [Previous technical roadmap](https://github.com/Springwip/OrbitInk/blob/592c741a77fb8aa7218e678c5c8a9267b09cb8d7/docs/orbitink-next/feuille-de-route.md) | Earlier pending work, TLS/storage/series requirements and inherited features to review; not the active release plan |
| [Initial vision proposals](https://github.com/Springwip/OrbitInk/tree/592c741a77fb8aa7218e678c5c8a9267b09cb8d7/docs/vision) | 11 December roadmap, target architecture and possible repository organization; historical, not implementation instructions |
| [Previous architecture overview](https://github.com/Springwip/OrbitInk/blob/592c741a77fb8aa7218e678c5c8a9267b09cb8d7/docs/development/architecture.md) | Boot, activity, EPUB, networking and build diagrams. Current technical reference: [ARCHITECTURE.md](ARCHITECTURE.md) |
| [R1 interface concept](https://github.com/Springwip/OrbitInk/tree/592c741a77fb8aa7218e678c5c8a9267b09cb8d7/docs/interface-concept/history/r1) and [first design system](https://github.com/Springwip/OrbitInk/blob/592c741a77fb8aa7218e678c5c8a9267b09cb8d7/docs/design-system.md) | Superseded mockups and visual design |

Historical reports must retain their source revision and validation status. Do not create a second live roadmap, duplicate the reference hierarchy, or add screenshots of superseded designs to the working tree; link pinned history instead.
