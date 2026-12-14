# ISSUE-0001 — Agents Express (SE1–SE2)

Status: A4.1 accepted (Linux-host scope); A4.2 done for review (owner: its follow-up findings do not invalidate it); A4.3 done for review (2026-12-13). Owner authorized the start of
SE1 with the audit and this tracker on 2026-12-13, before Passarela Express
E3 completed. A4.2 (native hosted x86_64 qualification) is authorized; no ABI change is
authorized.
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
| A3 | Bounded SE1 proposal: chosen layer, contracts, non-goals, acceptance and regression criteria | Approved 2026-12-13 with refinements: [SE1 proposal](../../docs/se1-proposal.md) |
| A4.1 | Session interface, Linux-host model and unit tests | Accepted 2026-12-13 within its Linux-host scope: `include/libraries/agents_session.h`, `src/session.c`, `tests/session/host.c`, `scripts/check-session-host.sh`; [host log](../evidence/se1/a41-host.log) |
| A4.2 | Native hosted x86_64 qualification and D1/D2 regressions | Done for review: [result](../../docs/se1-proposal.md#a42-result-native-hosted-x86_64), [evidence](../evidence/se1/a42/) |
| A4.3 | D3 streaming through the session layer and R1 | Under review; R1 fault injection not done, proposals requested 2026-12-14: [result](../../docs/se1-proposal.md#a43-result-d3-streaming-and-r1-native-hosted-x86_64), [evidence](../evidence/se1/a43/) |
| A4.4 | P3+L1 storage proposal | Not authorized |
| Pending targets | D3, D4, 32-bit, big-endian, m68k, constrained hardware, SMP | Explicitly pending; not removed |
| B1 | SE2 protocol pin: AG-UI revision, event subset, transport, client choice and licenses | Approved 2026-12-13 with refinements: [SE2 protocol pin](../../docs/se2-protocol-pin.md) — AG-UI 1.0 at `c19baf7`, `@ag-ui/client` 1.0.5 primary client |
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

Owner, 2026-12-13: A3 and B1 approved with these refinements.

1. Session layer: independently buildable, reusable component in aros-agents, following existing structure and build conventions; core ABI and protocol independence preserved.
2. JSON: prefer a small maintained parser with compatible license; audit aros-mcp and aros-inference first; evaluate incremental parsing, memory bounds, malformed input. Result: reuse a pinned copy of aros-mcp `mcp_json` (MIT); aros-inference has none ([pin](../../docs/se2-protocol-pin.md#transport)).
3. Cancellation: AG-UI 1.0 defines no client cancel request (verified in the pinned prose); SE2 uses a documented extension; native semantics stay protocol-independent.
4. Client-side tools: deferred for Express without architectural restriction on future support.
5. Idempotency: session-lifetime guarantees distinguished from durable ones; no exactly-once claim for external effects with unknown outcome.
6. R1 quarantine: define ownership, late completion handling, cleanup and quiescence; no unbounded retention.
7. Snapshots: consistent with the event sequence; native session events independent of AG-UI serialization.
8. R2: SE2 keeps a minimal replaceable HTTP/SSE transport and records requirements, evidence and reusable code for http.library, the next Sapience objective after Agents Express; http.library is not an SE2 prerequisite.
9. Protocol qualification preserves the exact pinned schema and client versions. Dojo license resolved: MIT ([pin](../../docs/se2-protocol-pin.md#independent-clients)).

Proceed with A4.1. The host model is an intermediate step, not evidence of native AROS compatibility.

Owner, 2026-12-13: A4.1 accepted within its Linux-host scope; proceed with A4.2 in a registered worktree and build. Native qualification must establish actual compatibility (task ownership, signals, observer lifecycle, cancellation, quiescence, cleanup, memory and stack, late completions and unknown effects, SDK build, unchanged ABI, D1/D2 regressions). D3, D4, 32-bit and big-endian stay explicit pending items. mcp_json reuse approved with pinned provenance and license attribution, independent of mcp.library at runtime.

## Log

- 2026-12-13: Tracker created. Repository and siblings synchronized;
  `AGENTS.md` merge conflict resolved by keeping both sections (`d94b3ff`).
  Audit draft written from the source at `d94b3ff`; no native run yet.
- 2026-12-13: Owner approved D-1 to D-5 with refinements and asked for A3 and B1 in parallel. AG-UI pinned from source: protocol 1.0 (schema `https://ag-ui.com/spec/1.0/schema.json`), tag `release/2026-11-17`, commit `c19baf7aa9423ebaf7ee5f5e8a6cb3379bab974d`, packages 1.0.5, MIT. The 1.0 schema defines `RUN_FINISHED.outcome` as success, interrupt or cancelled and `RunAgentInput.resume`. OpenBot recorded at `a2c6f1d` as an optional peer (MIT; PostgreSQL, auth provider, Docker). SE1 proposal and SE2 pin drafted.

- 2026-12-13: Owner confirmed R2 sequencing: qualify SE2 with a minimal replaceable HTTP/SSE listener, recording requirements and reusable code; after SE2, pursue http.library as the next engineering objective in aros-sapience (S26), followed by Agents integration. No new SE2 gate or implementation authorization is introduced by this decision.
- 2026-12-13: A4.1. Pinned AG-UI 1.0 prose read: no client cancel request (`lifecycle.mdx`, "Cancelled runs"; abandoning a stream is truncation), no SSE stream resumption (`http-sse.mdx`); conformance streams exist under `spec/1.0/conformance/`. Dojo `LICENSE` is MIT. JSON audit: aros-mcp `src/core/mcp_json.{c,h}` (MIT, strict, bounded, non-allocating, not incremental); aros-inference has none. Session layer interface and implementation written on the public D2 vectors only (no core change). `scripts/check-session-host.sh` runs the real `src/async.c` with the session layer under Exec shims, ASan/UBSan: 7 scenarios pass (attach/observe/detach, cancel rights and late/unknown effects, ring overflow and resync, interrupt/resume with one invocation and duplicate detection, expiry/partial/stale, cancel withdrawing interrupts, limits/pin/reentry/wrong task/tracked release/teardown); 7 mutants rejected. D1 and D2 host checks still pass. A 32-bit host build was not possible (no 32-bit libc on this host). [Log](../evidence/se1/a41-host.log)
- 2026-12-13: A4.2. Registered `~/aros-agents-se1-claude` (branch `se1-a42`) and `~/aros-build-agents-se1-claude` in `~/aros-sdk/WORKSPACES.md` (`273df2c`). Pair `2026-12-12-37ec9a91d0-image`. agents.library v2 from `d94b3ff` and from this branch is byte-identical (ABI unchanged). Native build exposed an Exec `struct Interrupt` name clash (fixed by renaming internal types). Scenarios moved to `tests/session/scenarios.inc`, shared by host and native clients. New `scripts/build-session.sh` and `scripts/run-native.py` (overlay guests, no image copies). Native results: 7 shared scenarios plus provider-task/late-completion and observer churn pass; session memory returns exactly (0 bytes over 30 repetitions per scenario); 224 bytes per exited child process, independent of agents.library by controls, origin not established (corrected 2026-12-13); stack peak 4,368 bytes whole path, 224 bytes largest static frame; D1 production/fault and D2 production/fault/oracles/consolidation/stall/module pass. Not run: D1 missing, D2 metrics. [Evidence](../evidence/se1/a42/)
- 2026-12-13: Owner review of A4.2 follow-ups. Overlay: keep `scripts/run-native.py` for now; coordinate with the agent responsible for aros-inference ISSUE-0030 on its intended architecture and status; long-term direction is to evaluate one generic overlay implementation in aros-sdk with project wrappers; neither implementation is removed and no consolidation starts before their requirements and differences are reviewed. Residual: wording corrected (independent of agents.library, origin not established); historical search, nearby records (aros-sdk pertaskbase note, upstream #2052, #2683, #2701) and future controls recorded without implying a relationship ([record](../../docs/se1-proposal.md#residual-of-224-bytes-per-exited-process)); no debugging effort or upstream issue. Neither finding invalidates A4.2 or blocks A4.3. A4.3 authorized.
- 2026-12-13: Overlay coordination recorded in aros-sdk `notes/2026-12-13-overlay-runners-coordination.md` (`3f69e4b`): comparison of `tests/guest.py` and `scripts/run-native.py`, POLICY 6.2 points to review, questions for the ISSUE-0030 owner (its session was not running). Nothing removed or consolidated.
- 2026-12-14: Corrections after owner questions. (1) R1 is open: the A4.3 probe exercised contract edge cases only; no fault was injected into D3 and the R1 branch never ran; consequences were restated (they retain the whole cognitive component and, for a live operation, leave the run and session unreleasable); the ack-and-count option was restated with its limits; any handling changes `cognition.c`. (2) The 224-byte residual reproduces a prior record: [aros-inference E1 implementation record](https://github.com/JJDSNT/aros-inference/blob/eba0774/AI_context/research/2026-12-07-e1-implementation.md) line 29 ("224 bytes per task" for reaped child tasks); the 2026-12-13 historical search missed it. (3) The 208-byte residual: the same record notes a 208-byte baseline change between production runs after a warm-up; relation plausible, not established; one-time versus cross-process not measured. Owner requested an R1 fault containment proposal and a streaming architecture evaluation before deciding on A4.3; neither is to be implemented yet. A4.3 under review; A4.4 pending.
- 2026-12-14: A4.4 architecture and decisions 1–6 approved (one model per cognitive context; sizing query before open; default profile is initial and configurable; no downstream acceptance dependency; Agents-owned 30/55 synthetic scenario). Contract details (HOLD with no holder, oversize piece, cancel/release/shutdown while paused, byte/piece interaction, sizing accuracy, several bridges per context) written in the [proposal](../../docs/se1-a44-storage-proposal.md#7-contract-details) for confirmation before implementation.
- 2026-12-14: **A4.3 accepted and closed** within its documented qualification scope (typed sources, R1 with R-2a limitations accepted, contiguous vector layout, D4/E5 rebuild evidence). InfDiscardRequest stays an independent inference.library initiative. Downstream consumers (Pestinha, aros-inference E5) adapt in their own cycles; no Agents follow-up. A4.4 authorized: [storage and resource-management proposal](../../docs/se1-a44-storage-proposal.md) presented for review before implementation.
- 2026-12-14: Owner policy: API and ABI are not frozen; acceptance means implemented and qualified ([decision register](../../docs/research-decisions.md)). Correction: the R1 record called D4 pending and unpublished; D4 was accepted at `4e9bdb9` and closed, and the closed E5 qualification uses its vectors. The appended layout is kept (D3 contiguous, MCP 33–38), v4 is now 4.1. Affected consumers rebuilt against the new headers and run on hosted x86_64: D4 `asynctest` and `d4test` with the pinned mcp.library and servers (counters identical to the accepted run), E5 `e5overlap` from aros-inference `cb054ee` with its independent verifier, D1/D2/D3 without mcp.library, R1 suites and D3 generation on the v4 builds; Pestinha P3 compiles (D3 vectors only; runtime left to its owner). Historical pinned sets untouched. Coordination note in aros-sdk. [Post-acceptance record](../../docs/d4-qualification.md#post-acceptance-interface-change-se1-r1-2026-12-14), [evidence](../evidence/se1/d4-requal/).
- 2026-12-14: Owner accepted the typed source table within its documented scope; streaming concern resolved for A4.3. R1 implemented as decided: reconciliation boundary (poll, drain to empty, then decide), classification by exact key, poll-based recovery, residue and pending table (4), R-3 disable on exhaustion, `AgentCogAccounting` appended (offset 32, agents.library 3.1; D4 MCP offsets move by one), D3 result flags recovered and unconfirmed. Fault-stage wrappers (I-a) sufficed; no inference.library fault build. Qualified natively: control, F1, F3, F4, F5, F8 (dropped; held with residue, refused close, late heal), F2, unknown effect, generation F8 and table exhaustion with outstanding cancellation; checks_failed 0; D3/session/probe regressions pass; D1/D2 objects byte-identical. 224 bytes per case attributed to the v4 context lifecycle by controls. R-2a documented as temporary; [InfDiscardRequest proposal](../../docs/se1-inf-discard-request-proposal.md) prepared for aros-inference, not implemented. [R1 record](../../docs/se1-r1-fault-containment-proposal.md#9-implementation-2026-12-14), [evidence](../evidence/se1/r1/). A4.3 remains open until owner review of the R1 qualification; A4.4 pending.
- 2026-12-14: Owner decisions. R1: R-2 favoured, R-3 as fallback, subject to clarifications (answered in [section 8](../../docs/se1-r1-fault-containment-proposal.md#8-clarifications-requested-on-2026-12-14): existing abandonment needs the owner task to exit; lost versus delayed is decided by terminal poll then drain-to-empty under the shared gate; guarantees for a request-level `InfDiscardRequest` in aros-inference; R-3 semantics); appended diagnostic accounting vector; fault-stage wrappers first; cross-component solution with aros-inference to be evaluated, R-2a only as a documented temporary limitation; recovery not implemented yet. Streaming: typed source table (S2) approved within A4.3 and implemented (`AgentSessionAddSource`/`RemoveSource`, `TrackOutput` with source, native extensible output kinds, kind and source in `AGENT_SE_OUTPUT`, `AgentSessionOperationAt`; no push API; A4.4 retention considerations recorded). Native: shared scenarios on v2 and on v3 with and without inference.library, D3 streaming through a text source, minimal D1/D2/D3 regressions on the new day's binaries pass; same-day builds before and after SE1 byte-identical (a one-byte `$VER` date explains cross-day hash changes). Costs: slot 20 bytes, source entry 24 bytes (requested; below `AvailMem` resolution); m68k estimates only. AG-UI interleaving kept as SE2 research. [Evidence](../evidence/se1/a43-sources/). A4.3 under review; A4.4 pending.
- 2026-12-14: Proposals for review, not implemented: [R1 fault containment](../../docs/se1-r1-fault-containment-proposal.md) (fault model F1–F8, injection through fault-stage wrappers, recommended classify-by-key-and-poll with bounded quarantine and poll-based recovery; residue retained until process exit; observability options; byte identity replaced by vector-prefix and regression criteria) and [streaming architecture](../../docs/se1-streaming-architecture-proposal.md) (recommended small typed source table with per-operation index in existing padding; push entry reserved; retention low-water mark proposed for A4.4). A source check confirmed that a terminal poll implies the envelope was posted (same worker gate). Also corrected: v4 abandonment reclaims native records, model and sessions when the owning task exits (E3 documentation and source, untested here); agents-side allocations are not reclaimed.
- 2026-12-13: A4.3. Session streamed output: `AgentSessionSetCounter`, `AgentSessionTrackOutput`, `AGENT_SE_OUTPUT`, `AgentRunInfo.output`; layer still D2-only. A per-slot counter design was measured (286,816 bytes at ceilings) and replaced by one counter per session (204,896). Native: SmolLM2 generation streamed through session events with D3 parity, observer cancel mid-stream with committed prefix; shared scenarios on v3 with and without inference.library; D3 regressions on the current pair with the qualified v4 builds bound read-only (`run-native.py --bind`); v3 and v2 libraries byte-identical to before SE1. R1: probe of v4 completion delivery (one record per request in every sequence; release before retrieval is the only unknown-request record and D3 never produces it). *Corrected 2026-12-14: no fault injection was done and R1 remains open (entry above).* 208 bytes after the first generation in a process, outside the session; see the 2026-12-14 correction. [Evidence](../evidence/se1/a43/)
