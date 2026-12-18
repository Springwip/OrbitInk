---
title: Documentation Policy
parent: Development
---

# Documentation policy

Documentation is part of OrbitInk's development, not a task that follows it. A
change is not finished, and a development batch is not complete, until the
documentation that describes it is up to date. This policy applies to every
branch and every development session.

## Project references

The [project handbook](../project/README.md) points to the product design,
technical architecture dossier, implementation plan, RFC and ADR registers.
The project scope and development cycle remain authoritative. Use the applicable
accepted RFC to resolve a bounded change to an older reference; record a lasting
decision in an ADR rather than silently rewriting it. Update evidence and status
separately from the product contract. Avoid duplicating a subsystem guide or report.

## READMEs

The repository has two permanent branches, `develop` and `main`
([development cycle](../cycle-de-developpement.md)). One README serves both: on `develop`
it describes the work in progress, and `main` receives it when a validated release
candidate is merged, so at that point it must describe exactly what the release contains.

| README | What it covers |
| --- | --- |
| `README.md` | The role of the two branches and the release cycle, the program's progress, results, performance and next steps, with every feature's state (below). |
| `tools/metalio-probe/README.md` | The temporary tool: what it does, how to use it, precautions, and when it will be removed. |
| `docs/interface-concept/` | The current interface contract and retained technical screen references: design only, no implementation claim. |
| A temporary branch (only with the owner's approval) | Goal, scope, progress and validation criteria. |

## When to update

Update the documentation with every significant change:

- a feature is added or removed;
- a development batch is finished;
- an important defect is fixed;
- a technical or hardware validation is completed;
- the architecture changes;
- the roadmap changes;
- a release is built, or `develop` is merged into `main`;
- the version changes;
- a new limitation is found.

## State every feature accurately

Always say which of these states a feature is in:

- planned;
- in development;
- implemented;
- validated by automated tests;
- validated on the simulator;
- validated on a physical device;
- integrated into `main`;
- published in a release.

Never present an experimental feature as available in the reference version.

## Merges and synchronizations

- Before a release candidate is merged into `main`, check that the README and the
  CHANGELOG describe exactly what the release contains, and nothing still in progress.
- Historical documents keep the branch names and commits they were written with.

## Consistency

Keep these consistent with each other: `README.md`, `CHANGELOG.md`, the
technical documentation, roadmaps, test reports, screenshots and release notes.
The README stays short and readable; technical detail goes in dedicated
documents linked from it.

## Presentation

- Every README is written in English and follows the OrbitInk identity.
- Always keep: the strictly personal nature of the project, the absence of
  support and community commitments, the acknowledgements to the projects
  OrbitInk comes from, and the license and attribution obligations.
- Use only authentic screenshots of the interface of the branch concerned, and
  label screenshots taken on the simulator.
- Do not add a brand-guidelines section or a "Maintained by" signature.

## Consolidation

Keep project-level contracts, work plans and decision registers under `docs/project/`. Keep subsystem, hardware and active interface specifications in their existing sections. Retire superseded documents and obsolete captures from the working tree only after checking references and preserving a pinned link to their source revision in the project handbook. Do not discard unresolved findings, active design assets or user instructions during cleanup. Do not create another roadmap when the implementation plan can be updated. Keep one canonical vector per icon under `assets/orbitink-icons/`; generate target-size firmware masks with the existing generator. Do not commit per-size copies of the same vector or reintroduce archived superseded mockups.
