# ISSUE-0001 — Agents Express (SE1–SE2)

Status: A1 reviewed; A3 and B1 drafted for review (2026-12-13). Owner authorized the start of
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
| A2 | Owner review of audit findings and open decisions (below) | Done 2026-12-13: D-1 to D-5 approved with refinements |
| A3 | Bounded SE1 proposal: chosen layer, contracts, non-goals, acceptance and regression criteria | Draft: [SE1 proposal](../../docs/se1-proposal.md) |
| A4 | SE1 implementation and native evidence (hosted x86_64 first) | Not authorized |
| B1 | SE2 protocol pin: AG-UI revision, event subset, transport, client choice and licenses | Draft: [SE2 protocol pin](../../docs/se2-protocol-pin.md) — AG-UI 1.0 at `c19baf7`, `@ag-ui/client` 1.0.5 primary client |
| B2 | SE2 adapter, independent client qualification and failure paths | Not authorized |

## Decisions

Owner, 2026-12-13: D-1 to D-5 of the [audit](../../docs/se1-foundation-audit.md#decisions-for-owner-review) approved with these refinements.

- D-1: G1–G6 are the initial gap baseline, not exhaustive or frozen.
- D-2: owner-task-only attachment is acceptable for SE1–SE2 and must not become a permanent architectural restriction.
- D-3: the session layer stays optional and reusable; the core ABI is preserved.
- D-4: coordinate P3 and L1; long-term removal of fixed-storage limits does not depend solely on the SE2 demonstration.
- D-5: qualify human interaction through interrupts and resumed runs, with session continuity, state preservation, authorization correctness and protection against duplicated effects.
- R1: investigate during SE1 and establish how unexpected inference completions are handled.
- R2: a minimal HTTP/SSE listener is acceptable for qualification if transport stays decoupled from AG-UI and replaceable by shared HTTP infrastructure within AROS Sapience.
- General: Express is an incremental delivery strategy, not a reduction of architectural ambition; temporary qualification constraints must not unnecessarily limit future capabilities.

Open for review in A3/B1: session layer directory and build integration; JSON parser choice; explicit cancel request versus a standard AG-UI cancel (to verify); frontend tools refused at first.

## Log

- 2026-12-13: Tracker created. Repository and siblings synchronized;
  `AGENTS.md` merge conflict resolved by keeping both sections (`d94b3ff`).
  Audit draft written from the source at `d94b3ff`; no native run yet.
- 2026-12-13: Owner approved D-1 to D-5 with refinements and asked for A3 and B1 in parallel. AG-UI pinned from source: protocol 1.0 (schema `https://ag-ui.com/spec/1.0/schema.json`), tag `release/2026-11-17`, commit `c19baf7aa9423ebaf7ee5f5e8a6cb3379bab974d`, packages 1.0.5, MIT. The 1.0 schema defines `RUN_FINISHED.outcome` as success, interrupt or cancelled and `RunAgentInput.resume`. OpenBot recorded at `a2c6f1d` as an optional peer (MIT; PostgreSQL, auth provider, Docker). SE1 proposal and SE2 pin drafted.

- 2026-12-13: Owner confirmed R2 sequencing: qualify SE2 with a minimal replaceable HTTP/SSE listener, recording requirements and reusable code; after SE2, pursue http.library as the next engineering objective in aros-sapience (S26), followed by Agents integration. No new SE2 gate or implementation authorization is introduced by this decision.
