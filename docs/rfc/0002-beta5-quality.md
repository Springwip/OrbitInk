# RFC-0002 — Beta.5 quality cycle

Date: 18 December 2026. Status: scope accepted; execution and results open. The governing [beta.5 plan](../orbitink-next/beta5-plan.md) already defines the detailed work order, M1–M12 measurements, corpus, resource floor and robustness scenarios. This RFC fixes the scope and review contract rather than replacing that plan.

## Objective

Use the physically accepted beta.4 as the reference for the final audit, optimisation and hardening cycle before release candidates. Improve reliability, data integrity, sync, statistics, reading responsiveness, power and code quality without changing the product contract.

## Decision

Feature freeze at beta.5. No new feature, new UI concept, audio experiment, grayscale UI experiment, unrelated dependency or directory rewrite. Do not remove features without the owner's agreement. Audit all code, including inherited code; depth follows risk, not authorship.

Work in small reversible batches, each derived from a finding with expected impact, regression checks and measured results where applicable. Prepare measurement tooling during beta.4 without modifying user-facing behaviour. Use native and integration tests for faults and simulator checks for logic and visual regressions. Physical A4 baseline and evaluation must use matched conditions. Metalio build/simulator results remain distinct from real hardware performance.

## Alternatives

An open-ended feature release would make comparison impossible; rejected. A code-style-only refactor would not address stability and may introduce regressions; rejected. The existing measured, finding-driven plan is the basis for acceptance.

## Gates

See packages B5-01…B5-04 in the [implementation plan](../engineering/implementation-plan.md). Close or explicitly disposition findings, compare beta.4 and beta.5 evidence, run robustness cases, verify documentation and target exclusions, and obtain owner validation before progressing to RC. Unmeasured power, physical Metalio behaviour or unqualified optimisations must remain labelled as such. RC is under fixes-only freeze and receives independent qualification before a stable release.
