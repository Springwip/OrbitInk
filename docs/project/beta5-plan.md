# Beta.5: audit, optimisation and hardening

Planning document, written on 16 December 2026. The audit and measurement campaign remain to be qualified against the beta.4 baseline; the documentation consolidation was brought forward on 18 December 2026. The detailed
working notes (in French) are kept outside the repository; this page is the short version.

## Where beta.5 sits

| Step | What it is for |
| --- | --- |
| `2.1.0-beta.3` (beta.3) | Features, fixes and improvements already on the list |
| `2.1.0-beta.4` (beta.4) | The last functional additions before 2.1.0. Also the measurement baseline |
| `2.1.0-beta.5` (beta.5) | Full audit, optimisation, hardening and repository clean-up. **Features are frozen** |
| `2.1.0-rc.N` | Final validation and an independent audit. `develop` is frozen; fixes only |
| `2.1.0` | Stable release from `develop` on the validated RC's code, only after the maintainer's explicit approval |

Numbering set by the maintainer on 17 December 2026: OrbitInk takes the numbers of CrossPoint,
which it is based on, and this cycle is aligned on CrossPoint 2.1.0 (it replaces the 0.Y.Z /
1.0.0 numbering of 16 December). Tags published earlier
(`v0.1.0-alpha.1`, `v0.1.0-beta.1`, `v0.1.0-beta.2`) keep their names.

Everything is built from `develop`, as described in the
[development cycle](../cycle-de-developpement.md). No new branch.

## Rules

- No new features. Feature ideas found along the way are written down for the next cycle.
- No feature is removed without the maintainer's agreement.
- No functional or visual regression, and no optimisation that costs reliability.
- No purely cosmetic refactoring: every change answers a recorded audit finding.
- Every optimisation is measured before and after, on the same device and in the same
  conditions. Unmeasured gains are not claimed.
- Problems are fixed at their source, with a test that stops them coming back whenever
  that is possible.
- Every result says how it was checked: automated tests, simulator, EEGO A4, Metalio, or
  *not measured*. A simulator run never counts as a hardware validation.

## Work order

1. **Preparation**, during beta.4: missing measurement tools (debug build only), a fixed
   book corpus, large synthetic libraries, measurement hardware, and a review of inherited
   features so the maintainer can decide what stays.
2. **Baseline** on the published beta.4.
3. **Audit** of the whole code base, inherited code included, with a numbered findings
   register. Depth follows risk: line by line for anything that writes reading data or
   drives sync; in depth for the EPUB engine, rendering, power and the activity stack;
   targeted for peripheral inherited features.
4. **Fixes and optimisations** in short, reversible batches, in the project's priority
   order: data, stability, sync, statistics, reading, speed, battery life, size.
5. **Robustness campaign**: power loss, low battery, missing, full, slow or corrupt SD
   cards, broken or huge EPUB files, libraries of thousands of books, network loss,
   BookOrbit down, interrupted sync, low memory, corrupt caches, interrupted or bad
   updates, long sessions and repeated sleep and wake cycles.
6. **Repository clean-up**: validate the consolidated documentation; audit scripts, workflows, simulators, dependencies, obsolete
   files, licences and notices, English and French strings, OrbitInk identity.
7. **Final measurements** with the same protocol, then the beta.5 report.

## Measuring

Already available: build size and the OTA slot check, the size history script, the
`eego_a4-debug` `PERF` and page render traces ([EEGO A4 performance notes](../eego-a4-performance.md)),
the Diagnostics benchmark, the power log, the detailed trace, the BookOrbit sync log and
the reader's auto page turn for repeatable runs.

Missing, to add before the baseline: full boot time, SD access counts and volume, refresh
counts, Wi-Fi on-time, lowest free memory and task stack margins, automated sleep and wake
cycles, screenshot and pagination comparison between two commits, sanitizer and fuzzing
runs, and forced allocation failures in native tests.

On the device itself, the plan relies on slow-motion video for end-to-end latency and on
reference microSD cards. There is no external power measurement: the A4 will not be opened
and no power meter will be used, so current in mA or µA stays *not measured*. Power is
followed with the battery gauge over several days and with firmware activity counters
(Wi-Fi time, refreshes, CPU time per frequency, wake-ups, SD accesses). A battery-life gain
is only claimed when the gauge shows it in identical conditions.

Baseline measurements, each with at least twelve runs and reported as median, minimum and
maximum:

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
| M11 | Power: battery gauge over days, current while reading and syncing, deep sleep |
| M12 | Eight hours without restart, 200 sleep and wake cycles |

A difference counts as a gain or a loss only when it is larger than the spread of the two
series.

## Devices

The EEGO Reader A4 is the only device that can be measured during beta.5. The Metalio
E-Ink 4 Plus is built and tested in its simulator; any hardware statement about it stays
unvalidated until the device has arrived and passed its
[on-arrival checks](../metalio-4plus/controles-a-reception.md).

## Done when

The findings register is closed, the beta.4 and beta.5 measurements are compared side by
side, screenshots and pagination match (or every difference is explained and accepted), CI
is green on both devices with no weakened test, the robustness campaign is reported case by
case, the docs are up to date, and the maintainer has validated beta.5 on the A4.
