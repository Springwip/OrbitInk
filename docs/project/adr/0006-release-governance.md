# ADR-0006 — Release workflow and quality gates

Status: Accepted (recorded 18 December 2026 from the current development cycle); branch model superseded by [ADR-0007](0007-single-branch.md) on 20 December 2026, release gates unchanged. Requirements: P-01…P-09.

## Context

Multiple long-lived feature or design branches made it harder to understand the product state. Firmware builds need explicit source provenance and per-device validation. The current release cycle is aligned on CrossPoint 2.1.0.

## Alternatives

Permanent feature/device branches and ad hoc builds; merge as soon as simulator tests pass; or maintain two permanent product branches and mark maturity with tags and releases.

## Decision

Use `develop` for all development and alpha/beta/RC builds, `main` for stable only. No new branch, release, or merge to stable without owner authorisation. Preserve already published tags; use the numbering and workflows in the authoritative [development cycle](../../cycle-de-developpement.md), which takes precedence over this summary. Maintain commit/artifact identity and checksums; treat test, simulator and physical evidence as distinct.

Beta.4 completes the current functional scope and becomes the baseline. Beta.5 is a measured audit, optimisation and hardening cycle with a feature freeze. RC admits fixes only and is subject to independent review. The stable merge is authorised only after the final owner validation; releases contain only binaries qualified at the applicable level.

## Consequences

Use tracked requirements, findings and gates rather than creating a branch for each task. Changes to validated behaviour require retesting; no weakening of tests or unmeasured claims. Documentation evolves alongside the code. A4 and Metalio have separate qualification status; do not treat a passing simulation or one device's approval as proof for the other.

Sources: [development cycle](../../cycle-de-developpement.md), [beta.5 quality cycle](../rfc/0002-beta5-quality.md), [delivery rules](../IMPLEMENTATION.md).
