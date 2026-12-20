# Project vision and scope

OrbitInk is a personal E-Ink firmware maintained by Springwip. Its single goal is the
best possible reading experience on two devices, connected to a self-hosted BookOrbit
server. It has no commercial or community purpose.

*Your reading. In sync.*

## Devices

| Device | Status |
| --- | --- |
| EEGO Reader A4 | Primary device. Every change must keep its existing optimizations and behavior. |
| Metalio E-Ink 4 Plus | Second device, in development (its own `metalio_eink4plus` build). No physical validation before the device arrives (early 2027). |

Support for other readers is being removed. A shared code base serves both devices;
device-specific behavior lives in isolated hardware modules, and each device gets its
own firmware binary.

## Ecosystem

- **BookOrbit** is the only server OrbitInk needs for connected features: progress,
  reading sessions, statistics, highlights, bookmarks, catalog and Home dashboard.
- **KOReader** interoperability through BookOrbit's KOReader-compatible API must be
  preserved (a Boox Go Color 7 runs KOReader in the same library).
- **BookOrbit for iOS** is used for audiobooks. Native audiobook playback on the Metalio
  may be studied later, depending on its hardware and on BookOrbit's API.
- No text-to-speech server is available: never make one a dependency.
- Offline reading is a fundamental requirement; synchronization is deferred and resumed.

## Priorities

1. Stability.
2. Reliable and exact BookOrbit synchronization.
3. Accurate reading statistics.
4. Reading experience.
5. Performance and responsiveness.
6. Battery life.
7. Ergonomics and customization.
8. Device-specific capabilities.
9. Ease of maintenance.

## Boundaries

OrbitInk is a reading-first firmware, not a general-purpose operating system. Features
that compromise reading responsiveness, stability, data integrity or battery life are out
of scope, as are unnecessary dependencies and background activity.

Changes from other open-source e-reader projects are integrated selectively, only when
they serve the two devices, the reading engine, BookOrbit, security or stability. Their
licenses and attributions are kept ([NOTICE.md](NOTICE.md)).

## Evaluating changes

Prefer reproducible measurements on the EEGO A4 and native regression tests. A build or a
simulator run is not a hardware validation, and must never be presented as one. Changes
that touch persistent reading data (progress, sessions, statistics, annotations) need a
migration and a restore path.

## Branches and releases

- `develop`: the only permanent branch: all development, and every build, from betas and
  release candidates to the stable version (built on the code of the validated candidate).

Phases are tags and GitHub releases (`vX.Y.Z-alpha.N`, `-beta.N`, `-rc.N`, `vX.Y.Z`). No
branch is created and no stable release is published without Springwip's explicit
approval. Process: [docs/cycle-de-developpement.md](docs/cycle-de-developpement.md).

The [project handbook](docs/project/README.md) gathers the current product design, architecture, implementation plan, decisions and previous evidence; this scope and the development cycle remain authoritative.
