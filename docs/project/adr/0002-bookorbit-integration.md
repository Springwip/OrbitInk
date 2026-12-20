# ADR-0002 — BookOrbit and reading interoperability

Status: Accepted (recorded 18 December 2026 from established scope). Requirements: P-02, P-03, P-04.

## Context

The owner's reading ecosystem includes a self-hosted BookOrbit server, OrbitInk and another reader using KOReader. Progress, sessions, statistics, supported annotations and library metadata must retain meaningful consistency between them.

## Alternatives

Introduce another primary sync service, copy only percentages, rely on a permanent network connection, or preserve BookOrbit contracts and explicit local/offline behaviour.

## Decision

Treat BookOrbit as the primary connected ecosystem. Preserve verified API semantics, identity and KOReader compatibility. Distinguish positions, completed status, sessions, annotations and statistics; do not infer one from another or add a parallel statistics authority. Use existing adapters and durable queues; label local vs cached/remote data. Only use a server contract that has been verified for the relevant feature. The 18 December reading-first refinement of [RFC-0001](../rfc/0001-beta4-interface.md) applies this decision to a shared detail presentation, synopsis cache, unified in-progress view and explicit download/read actions; it does not introduce a second synchronization authority.

## Consequences

Test retries, interruption, duplicate delivery, conflict resolution, incompatible or unavailable server and legacy data. Do not require external TTS or invent audio position conversion. Keep existing optional connectivity routes where supported; change interoperability only through a justified proposal. TLS and credential safeguards must not be weakened.

Sources: [scope](../../../SCOPE.md), [integration guide](https://github.com/Springwip/OrbitInk/wiki/Bookorbit-integration), [stats sync](https://github.com/Springwip/OrbitInk/wiki/Reading-stats-sync), [target architecture](https://github.com/Springwip/OrbitInk/blob/592c741a77fb8aa7218e678c5c8a9267b09cb8d7/docs/vision/architecture.md).
