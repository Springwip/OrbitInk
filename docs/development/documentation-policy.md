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

The [development cycle](../cycle-de-developpement.md) defines `develop` as the only
permanent development branch. Keep the two reader-facing pages in sync and link them
to each other. Keep schedules in the [implementation plan](../project/IMPLEMENTATION.md)
and version-specific changes in the [changelog](../../CHANGELOG.md).

| README | What it covers |
| --- | --- |
| `README.md` and `README.fr.md` | Personal project, BookOrbit sync, supported and experimental devices, illustrated features, installation precautions, downloads, developer links and credits. |
| `tools/metalio-probe/README.md` | The temporary tool: what it does, how to use it, precautions, and when it will be removed. |
| `docs/interface-concept/` | The current interface contract and retained technical screen references: design only, no implementation claim. |
| A temporary branch (only with the owner's approval) | Goal, scope, progress and validation criteria. |

## Reader guides and tracking

Maintain the [reader guides](https://github.com/Springwip/OrbitInk/wiki/Home) in the GitHub Wiki. Keep the bilingual README, installation, release inputs, engineering references, decisions and acceptance criteria in Git. Track work and verification evidence in the private OrbitInk development project. Never expose private project links as required reading in public guides.

## When to update

Update the documentation with every significant change:

- a feature is added or removed;
- a development batch is finished;
- an important defect is fixed;
- a technical or hardware validation is completed;
- the architecture changes;
- the roadmap changes;
- a release is built;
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
- in a validated release candidate;
- published in a release.

Never present an experimental feature as available in the reference version.

## Merges and synchronizations

- Before a stable version is built from a release candidate, verify the features shown in both
  READMEs against the release and check the full release notes in the changelog.
- Historical documents keep the branch names and commits they were written with.

## Consistency

Keep both READMEs consistent with `CHANGELOG.md`, the
technical documentation, roadmaps, test reports, screenshots and release notes.
Keep technical detail in dedicated guides linked from both pages.

## Presentation

- Use English for the main README and French for its translation. Keep the same layout and screenshots.
- Always keep: the strictly personal nature of the project, the absence of
  support and community commitments, the acknowledgements to the projects
  OrbitInk comes from, and the license and attribution obligations.
- Use only authentic screenshots of the interface of the branch concerned, and
  label screenshots taken on the simulator.
- Do not add a brand-guidelines section or a "Maintained by" signature.

## Consolidation

Keep project-level contracts, work plans and decision registers under `docs/project/`. Keep subsystem, hardware and active interface specifications in their existing sections. Retire superseded documents and obsolete captures from the working tree only after checking references and preserving a pinned link to their source revision in the project handbook. Do not discard unresolved findings, active design assets or user instructions during cleanup. Do not create another roadmap when the implementation plan can be updated. Keep one canonical vector per icon under `assets/orbitink-icons/`; generate target-size firmware masks with the existing generator. Do not commit per-size copies of the same vector or reintroduce archived superseded mockups.
