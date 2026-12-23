---
title: Documentation Policy
parent: Development
---

# Documentation policy

OrbitInk is a personal project: documentation stays short and useful. Write only when a
change belongs in this table, in the existing document, and in one place.

| What changes | Where it goes |
| --- | --- |
| Something the reader sees | `CHANGELOG.md`, and the matching guide in the [Wiki](https://github.com/Springwip/OrbitInk/wiki/Home) |
| A file or cache format | [File formats](../file-formats.md) |
| API, hardware, build or technical contract | The existing technical guide |
| A structural decision | An [ADR](../project/adr/index.md), or an [RFC](../project/rfc/index.md) when it needs a study |
| Upstream watch | The [Wiki register](https://github.com/Springwip/OrbitInk/wiki/Upstream-watch); attributions and licences stay in `NOTICE.md` |
| Task, defect, optimisation, measurement, device test, version, roadmap | GitHub Projects |
| Audit, report, work plan, experimental gallery, work capture | Outside the repository |
| Anything else | Nowhere |

- No new file in `docs/` without the maintainer's approval.
- No configuration or instructions for AI assistants in the repository.
- Never present an experimental feature as available, or a build or simulator run as a device
  validation.

## READMEs

`README.md` (English) and `README.fr.md` (French) link to each other and keep the same layout
and images. They show only what a published version does, state the personal nature of the
project and the absence of support, and keep the acknowledgements. Their screenshots come from
the simulator, are labelled as such, and are the only images in `docs/images/screenshots/`
([README gallery](../simulator.md#readme-gallery)). `tools/metalio-probe/README.md` covers that
tool alone.

## Removing documents

Check the references first. Link the last revision of a document from the
[project handbook](../project/README.md) when it is still worth consulting; Git history is
enough otherwise. Historical documents keep the branch names and commits they were written
with. Keep one vector per icon under `assets/orbitink-icons/`; the generator makes the sizes.
