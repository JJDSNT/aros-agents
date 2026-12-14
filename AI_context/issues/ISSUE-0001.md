# ISSUE-0001 — Agents Express (SE1–SE2)

Status: SE1 audit in progress (2026-12-13). Owner authorized the start of
SE1 with the audit and this tracker on 2026-12-13, before Passarela Express
E3 completed. No implementation, ABI change or AROS build is authorized
by this tracker yet.
Created: 2026-12-13

## Objective

Deliver Agents Express as defined in [docs/express-roadmap.md](../../docs/express-roadmap.md)
and the [Sapience master roadmap](https://github.com/JJDSNT/aros-sapience/blob/8b367e3/docs/express-roadmap.md):

- SE1 — Agent Environment Foundation: close only the contract gaps needed
  for independent interaction (session/task identity, lifecycle, state
  snapshots, event correlation, UI-independent execution).
- SE2 — Agent Interaction Layer: optional, independently buildable AG-UI
  adapter qualified with an independent external client. SE2 is the
  Express gate.

SE3–SE7 inform design only and are not implementation scope.

## Baseline

- aros-agents `main` at `d94b3ff`; agents.library v4 accepted in the
  hosted x86_64 profiles of D1–D4 (implementation `4e9bdb9`).
- Sapience master roadmap at `8b367e3`.
- Passarela Express (aros-modelhub ISSUE-0001): E1 and E2 qualified,
  E3 in progress at audit time. Not a technical dependency of SE1.
- Open findings carried in: Pestinha P3 temporal width
  ([d3-pestinha-follow-up](../../docs/d3-pestinha-follow-up.md)), D4 remote
  principal limitation ([d4-qualification](../../docs/d4-qualification.md)),
  m68k, constrained hardware, stack high-water and provider-quiescence
  limits from D1–D3.

## Plan

| Step | Content | State |
|---|---|---|
| A1 | Critical audit of D1–D4 against SE1–SE2 and the SE1–SE7 trajectory | Draft: [SE1 foundation audit](../../docs/se1-foundation-audit.md) |
| A2 | Owner review of audit findings and open decisions (below) | Pending |
| A3 | Bounded SE1 proposal: chosen layer, contracts, non-goals, acceptance and regression criteria | Not started |
| A4 | SE1 implementation and native evidence (hosted x86_64 first) | Not authorized |
| B1 | SE2 protocol pin: AG-UI revision, event subset, transport, client choice and licenses | Not started |
| B2 | SE2 adapter, independent client qualification and failure paths | Not authorized |

## Decisions pending owner review

Recorded in the [audit](../../docs/se1-foundation-audit.md#decisions-for-owner-review).
Hypotheses there are not decisions until the owner accepts them here.

## Log

- 2026-12-13: Tracker created. Repository and siblings synchronized;
  `AGENTS.md` merge conflict resolved by keeping both sections (`d94b3ff`).
  Audit draft written from the source at `d94b3ff`; no native run yet.
