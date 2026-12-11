---
title: Documentation Policy
parent: Development
---

# Documentation policy

Documentation is part of OrbitInk's development, not a task that follows it. A
change is not finished, and a development batch is not complete, until the
documentation that describes it is up to date. This policy applies to every
branch and every development session.

## One README per branch

Each branch has a README written for its own purpose, scope and stage. It is
not a copy of the `main` README.

| Branch | What its README covers |
| --- | --- |
| `main` | The official presentation of OrbitInk and the features that are integrated and validated. |
| `beta` | Experimental integrations, the hardware port, known limitations and the validations still to do. |
| `develop/orbitink-next` | The development programme: progress of its six batches, results, performance and next steps. |
| `tools/metalio-probe` | The temporary tool: what it does, how to use it, precautions, and when it will be removed. |
| Temporary branches | Goal, scope, progress and validation criteria. |

## When to update

Update the documentation with every significant change:

- a feature is added or removed;
- a development batch is finished;
- an important defect is fixed;
- a technical or hardware validation is completed;
- the architecture changes;
- the roadmap changes;
- branches are merged or synchronized;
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

- Keep the documentation that belongs to the destination branch. Update shared
  information without overwriting branch-specific sections.
- When a feature reaches `main`, add its description to the official README and
  update the README of the development branch it came from.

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
