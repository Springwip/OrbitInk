# Architecture decision records

This register records durable decisions and their consequences. It includes product-wide decisions that affect architecture or engineering constraints. Decisions recorded retrospectively refer to the existing accepted sources; dates here are record creation dates unless an original decision date is stated. Delivery and hardware status are separate.

| ADR | Status | Decision |
| --- | --- | --- |
| [0001](0001-target-devices.md) | Accepted | Two target-specific builds and independent qualification |
| [0002](0002-bookorbit-integration.md) | Accepted | BookOrbit integration and KOReader interoperability |
| [0003](0003-offline-first.md) | Accepted | Offline reading and durable local data |
| [0004](0004-interface-contract.md) | Accepted direction | Editorial interface and coherent navigation |
| [0005](0005-interface-rendering.md) | Accepted for trial | Improve 1-bit UI rendering; defer interface grayscale |
| [0006](0006-release-governance.md) | Accepted, branch model superseded by 0007 | Two permanent development branches and evidence-based release gates |
| [0007](0007-single-branch.md) | Accepted | `develop` as the only permanent branch; the stable is built on the validated RC's code |

## Procedure

Each record contains context, alternatives, decision and consequences, plus status, scope and reference(s). Use a new numbered record to supersede an earlier decision; link both and update the index. Do not silently change the meaning of an accepted decision or erase the original rationale. A trial is not a final production decision; update its status after qualification and owner acceptance.

Ordinary defect fixes do not need an ADR unless they change a durable contract. Proposals go through the [RFC register](../rfc/index.md) when they materially change functionality, architecture or constraints. The [project scope](../../../SCOPE.md) and [development cycle](../../cycle-de-developpement.md) remain authoritative for owner decisions.
