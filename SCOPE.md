# Project vision and scope

CrossPoint BookOrbit is a downstream firmware in the CrossPoint Reader ecosystem, maintained by Springwip. The EEGO Reader A4 is the primary development target; BookOrbit integration and a responsive offline reading experience define the project direction.

## Priorities

- **Responsiveness:** minimize perceived delays when opening a book, turning pages, opening menus and navigating the library.
- **Hardware-aware performance:** exploit available PSRAM and independent hardware resources without assuming that every target has the same capabilities.
- **Reading integrity:** preserve reading positions, annotations, bookmarks and statistics across normal exits, sleep, restarts and synchronization.
- **BookOrbit integration:** maintain library access, synchronization and dashboard features inherited from the immediate upstream.
- **Offline usability:** keep core reading independent of a network or server connection.
- **Maintainability:** integrate upstream improvements selectively, retain attribution, and document hardware-specific decisions and trade-offs.

## Boundaries

The project remains a reading-first firmware, not a general-purpose operating system. Features that materially compromise reading responsiveness, stability, data integrity or battery life are outside the primary direction. Do not introduce unnecessary dependencies or background activity.

Other inherited device targets may benefit from shared improvements, but build support must not be confused with physical validation. Memory-intensive changes should have appropriate fallbacks on constrained hardware.

## Evaluating changes

Prefer reproducible measurements on the EEGO A4, native regression tests where available, and explicit documentation of the device targets affected. Performance claims should be supported by measurements; changes that impact persistent reading data require particular care.

See the [performance notes](docs/eego-a4-performance.md), [changelog](CHANGELOG.md) and [README](README.md) for the current implementation and project heritage. The [upstream CrossInk scope](https://github.com/uxjulia/CrossInk/blob/main/SCOPE.md) remains a reference for inherited design decisions.
