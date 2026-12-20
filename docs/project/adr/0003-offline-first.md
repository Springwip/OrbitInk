# ADR-0003 — Offline reading and durable local data

Status: Accepted (recorded 18 December 2026 from established scope). Requirements: P-01, P-02, P-03, P-06.

## Context

Network access and power are intermittent on portable readers. Layout, index and catalog cache are useful but can be rebuilt; progress, sessions, annotations and preferences are user data that must survive interruption.

## Alternatives

Treat the remote server as a required live store; treat all SD data as temporary; or keep local durable state with recoverable synchronization and explicitly derived caches.

## Decision

Keep local reading independent of the network. Preserve the existing `/.orbitink/` state and cache contracts, distinguish durable data from regenerable artifacts and retain existing safe-write and restore paths. Synchronization may be deferred and resumed safely. Changes to persistent formats or identity require migration compatibility, interruption tests and a rollback/restore strategy; no silent reset or deletion.

## Consequences

The UI must honestly distinguish absent, stale, pending and confirmed state. Cache cleaning must not delete durable user data, metadata loss must not invent values, and retries must not double-count. Test missing/full/slow/corrupt storage, interrupted writes, retry and restart. No cache format change merely for code style.

Sources: [data inventory](https://github.com/Springwip/OrbitInk/wiki/Data-cache), [safe writes](../../development/safe-writes.md), [file formats](../../file-formats.md), [scope](../../../SCOPE.md).
