# RFC-0002 — Beta.5 quality cycle

Date: 18 December 2026. Status: scope accepted; execution and results open. This RFC fixes the scope, the measurement protocol and the review contract. Work order, robustness cases and results are tracked in GitHub Projects.

## Objective

Use the physically accepted beta.4 as the reference for the final audit, optimisation and hardening cycle before release candidates. Improve reliability, data integrity, sync, statistics, reading responsiveness, power and code quality without changing the product contract.

## Decision

Feature freeze at beta.5. No new feature, new UI concept, audio experiment, grayscale UI experiment, unrelated dependency or directory rewrite. Do not remove features without the owner's agreement. Audit all code, including inherited code; depth follows risk, not authorship.

Work in small reversible batches, each derived from a finding with expected impact, regression checks and measured results where applicable. Prepare measurement tooling during beta.4 without modifying user-facing behaviour. Use native and integration tests for faults and simulator checks for logic and visual regressions. Physical A4 baseline and evaluation must use matched conditions. Metalio build/simulator results remain distinct from real hardware performance.

## Measurement protocol

Measure before and after on the same device, with the same firmware options, card and books. Each measurement has at least twelve runs and is reported as median, minimum and maximum:

| | Measurement |
| --- | --- |
| M1 | Firmware size and free OTA space (rule: at least 300,000 bytes) |
| M2 | Internal RAM and PSRAM, largest free block, memory after long use |
| M3, M4 | Boot and wake-up time |
| M5, M6 | Book opening and indexing, page turns (text, images, full refresh) |
| M7 | Large libraries (2,000 and 5,000 books), covers, series |
| M8 | Dictionary indexing and lookups |
| M9 | BookOrbit sync duration, requests and bytes |
| M10 | SD time, accesses and cache sizes |
| M11 | Power: battery gauge over days, activity counters |
| M12 | Eight hours without restart, 200 sleep and wake cycles |

A difference counts as a gain or a loss only when it is larger than the spread of the two series.

The EEGO Reader A4 is the only device measured in this cycle. It will not be opened and no power meter is used: current in mA or µA stays *not measured*. Power is followed with the battery gauge over several days and with activity counters (Wi-Fi time, refreshes, CPU time per frequency, wake-ups, SD accesses). Any hardware statement about the Metalio stays unvalidated until the device has passed its on-arrival checks.

## Alternatives

An open-ended feature release would make comparison impossible; rejected. A code-style-only refactor would not address stability and may introduce regressions; rejected. The existing measured, finding-driven plan is the basis for acceptance.

## Gates

See the [delivery rules](../IMPLEMENTATION.md). Close or explicitly disposition findings, compare beta.4 and beta.5 evidence, run robustness cases, verify documentation and target exclusions, and obtain owner validation before progressing to RC. Unmeasured power, physical Metalio behaviour or unqualified optimisations must remain labelled as such. RC is under fixes-only freeze and receives independent qualification before a stable release.
