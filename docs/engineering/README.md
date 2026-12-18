# Project handbook

OrbitInk is a personal reading firmware, not a collection of unrelated experiments. The following documents define how the product is designed, built and qualified.

| Reference | What it governs |
| --- | --- |
| [Product design](../design/design-document.md) | What the firmware must do, for whom, and how it should behave |
| [Technical architecture](../architecture/technical-architecture.md) | How the actual system is organised, its boundaries and invariants |
| [Implementation plan](implementation-plan.md) | Work order, scope, evidence and release gates |
| [RFC register](../rfc/index.md) | Proposals and bounded changes that require a design review |
| [Architecture decisions](../adr/index.md) | Decisions that remain in force until explicitly superseded |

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

This handbook was introduced on 18 December 2026 against `develop` commit [fa719ec8a132](https://github.com/Springwip/OrbitInk/tree/fa719ec8a132184548f5fadd819b06b560422607). The beta.4 interface work also has local patches and a first A4 test; those changes are not assumed to be present in this commit. Their accepted requirements and remaining qualification are tracked in [RFC-0001](../rfc/0001-beta4-interface.md). No firmware is changed by this documentation.
