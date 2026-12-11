# OrbitInk · Vision and roadmap

*Your reading. In sync.*

This is the documentation-only proposal for the future organization of [OrbitInk](https://github.com/Springwip/OrbitInk), a strictly personal E-Ink firmware shared as-is for the EEGO Reader A4 and Metalio E-Ink 4 Plus. No source, firmware binary, SDK, UI asset copy, build configuration or CI workflow is included in this branch's current tree.

**Two devices, one reading ecosystem, distinct capabilities.** BookOrbit remains the central connected service. The A4 is a text-reading target: native audio, TTS, EPUB narration playback and associated dependencies are excluded from its firmware. Metalio audio remains subject to physical hardware and API validation.

## Reference documents

| Document | Purpose |
| --- | --- |
| [Scope](SCOPE.md) | Product vision, boundaries and exclusions |
| [Architecture](ARCHITECTURE.md) | Five logical domains and dependency contracts |
| [Repository organization](REPOSITORY-ORGANIZATION.md) | Target directory tree, existing module mapping, branch policy and migration |
| [Roadmap](ROADMAP.md) | Sequencing, validation and integration gates |
| [Hardware capabilities](docs/development/hardware-capabilities.md) | Shared, device-only, conditional and forbidden capabilities |
| [Upstream register](docs/upstream/README.md) | Selective EchoPoint, Matcha Reader and upstream candidates |
| [Index](docs/index.md) | Documentation navigation |

## How to use this branch

This branch is not a firmware branch and cannot be compiled. Use the existing firmware and design branches for implementation and validation. The source baseline for this proposal is [main at 28defb8](https://github.com/Springwip/OrbitInk/tree/28defb8f8e6dc8c9efcc177306eae5bc03dddcd2).

After owner review, transfer selected documentation files individually to the relevant firmware branches and reconcile existing README, scope and index. **Do not merge this branch wholesale or cherry-pick the tree-cleanup commit**: it intentionally removes firmware files from this branch alone. Keep branch-specific documentation, ongoing work and all existing release protections intact. No implementation, publication or release is authorized by this proposal alone.

OrbitInk credits CrossPoint Reader, FreeInk SDK, CrossInk, CrossInk BookOrbit and BookOrbit. EchoPoint and Matcha Reader are additional research references, not claims of imported code. See the [project notices](https://github.com/Springwip/OrbitInk/blob/main/NOTICE.md) and [license](LICENSE). No community support or release commitments.
