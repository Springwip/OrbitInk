# Requests for comments

An RFC describes a significant change before it is implemented. It is not a task list or a replacement for the [product design](../DESIGN.md). Record the decision in an ADR when it has lasting architectural or product-wide consequences.

| RFC | Status | Scope |
| --- | --- | --- |
| [0001 — Beta.4 reading-first interface](0001-beta4-interface.md) | Revised direction accepted; implementation and physical qualification open | Shared detail, synopsis, multi-book continuity, catalogue, menu and visual completion |
| [0002 — Beta.5 quality cycle](0002-beta5-quality.md) | Scope accepted; execution not yet qualified | Feature freeze, audited optimisation, robustness, final release gates |

A proposal starts as Draft, moves to Review and is ultimately Accepted, Rejected, Deferred or Superseded. Its delivery state is tracked separately in the [engineering plan](../IMPLEMENTATION.md). An accepted proposal does not establish implementation status.

## When an RFC is required

New functionality, changed interaction/data contract, durable format or migration, dependency or hardware-capability change, uncertain resource trade-off, or a significant architectural change. Ordinary bugs that restore an accepted contract need a tracked finding, not a new RFC.

## Template

- Title, status, date, affected requirements and decisions.
- Problem and evidence; current behaviour and affected targets.
- Goals, exclusions, proposed user and technical behaviour.
- Alternatives and trade-offs.
- Data/migration, security, hardware, memory, performance and power consequences where applicable.
- Validation criteria, failure and offline states, rollback and release impact.
- Decision and remaining open questions. Link the implementation and evidence once available.

No proposal adds a feature to a frozen release just because it has been written. A decision changing an owner-approved contract needs owner approval.
