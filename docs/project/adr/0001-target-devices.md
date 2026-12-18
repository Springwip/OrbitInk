# ADR-0001 — Target devices and build isolation

Status: Accepted (recorded 18 December 2026 from established scope). Requirements: P-01, P-08, P-09.

## Context

OrbitInk is for personal use on the EEGO Reader A4 and Metalio E-Ink 4 Plus. The boards use different SoCs, display drivers and hardware capabilities; only A4 is yet available for physical qualification.

## Alternatives

Maintain separate codebases or long-lived branches per device; support all upstream targets; or maintain one codebase with explicit target adapters and builds.

## Decision

One source tree, two device-specific firmware builds. The A4 remains the primary reference; Metalio is qualified independently. Isolate device implementations, assets and dependencies using build capabilities, not only runtime menu hiding. Unknown capabilities remain disabled. A4 must not compile or link Metalio-only display or audio implementations or carry audio controls/resources/tasks; preserve unrelated supported functionality.

## Consequences

Shared reader and Sync contracts cannot depend on a target-specific implementation. Test both target builds and negative capability assertions. Simulated Metalio success cannot establish physical compatibility, power or recovery. One device may be released independently where authorised and isolation is demonstrated. No cross-flashing.

Sources: [scope](../../../SCOPE.md), [hardware contract](../../development/hardware-capabilities.md), [development cycle](../../cycle-de-developpement.md), [target architecture](https://github.com/Springwip/OrbitInk/blob/592c741a77fb8aa7218e678c5c8a9267b09cb8d7/docs/vision/architecture.md).
