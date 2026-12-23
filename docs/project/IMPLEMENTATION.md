# Delivery rules — 2.1.0

The [development cycle](../cycle-de-developpement.md) governs branches, versions and release authorisation. The [product design](DESIGN.md) defines requirements P-01…P-09 and the [technical dossier](ARCHITECTURE.md) the boundaries. Tasks, findings, measurements, device tests and versions are tracked in GitHub Projects, not in this file.

## Scope control

The feature set of 2.1.0 is frozen. Do not add full-text book search, grayscale UI, native audio, unrelated inherited features or an architectural rewrite. An architectural improvement is allowed only when it answers an evidenced finding within the existing product contract and can be reverted. A release candidate admits fixes only.

If a change would contradict the scope, remove functionality, alter stored data, change a hardware capability or consume meaningful resources, stop that change, record the alternatives and request only the decision needed. Continue independent work. Proposals go through the [RFC register](rfc/index.md); durable decisions go in the [ADR register](adr/index.md).

## Evidence

- Exact source revision and target(s).
- Test results, not a list of planned tests. Build, automated tests, simulator and physical device are reported separately.
- Before/after measurements when behaviour, runtime or assets change: release image, OTA margin, memory, stack and the latency concerned, on matching configurations.
- Known limitations and the way back. Never infer an absent measurement.

No test is removed, disabled or weakened to pass. Fewer files or source lines are not a performance gain. No screen is accepted solely because its screenshot resembles a mockup.

## Definition of done

A change is done when its tests pass for the relevant builds, its evidence establishes the acceptance criteria, unrelated behaviour is preserved and any exception is explicitly accounted for. A change to behaviour already tested on the device needs a new device test. The two devices are qualified independently. Publishing a release and creating a branch remain owner decisions.
