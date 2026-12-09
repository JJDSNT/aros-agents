# Functional delivery roadmap

Approved planning direction: functional coherence without architectural exhaustiveness. D1–D4 define the active, deliberately non-exhaustive software delivery roadmap, enabling integration with aros-inference and aros-mcp. Each increment must be independently useful and architecturally consistent, not exhaustive of its research domain. R0–R5 research and E1–E10 experiments remain distinct. Preserve all research, hypotheses, evidence and open decisions; map experiments by relevant risk. Completion of D4 is not project completion. Subsequent deliveries will be planned from evidence, without assigning numbers or sequencing now. See [scope traceability](scope-traceability.md).

| Delivery | Scope | Relevant research/experiments |
|---|---|---|
| D1 — Native Agent Core (accepted) | Experimental native agents.library, private embedded deterministic agents | R0–R2, E1, native baseline of E10 |
| D2 — Asynchronous Agent Execution (accepted) | Deferred providers, bounded execution and lifecycle in the unified `agents.library` | R1–R2, E2–E7 as applicable, E10 |
| D3 — Cognitive Provider Integration (accepted) | Optional internal inference.library component in the unified agents library | R2–R3, E2–E7 and E10 as applicable |
| D4 — Capability Provider Integration (accepted) | Optional bidirectional mcp.library adapter and native capabilities | R2–R3, E2–E7 and E10 as applicable |

D4 precedes aros-inference E5. The current native interoperability checkpoint uses the existing experimental asynchronous MCP interface. [Native qualification and limits](d4-qualification.md)

R5 (public ABI review) remains evidence-driven, not a commitment to stabilize at a particular delivery.

## D1 — Native Agent Core

Accepted on hosted x86_64 AROS on 2026-12-08. E1 is closed. Preserve m68k, constrained-hardware and whole-path stack qualification as future work. [D1 acceptance report](d1-acceptance.md)

The D1 scope and acceptance criteria included closing outstanding oracle, reuse, lifecycle/fault and native cost questions according to the E1 protocol. Deliver an experimental native library and independent client exercising private identity, achievement and maintenance objectives, observations, deterministic strategies, mediated local capabilities and explicit authority. Compare with direct Exec baseline. Accept on native behavior, refusal, bounded progress, ownership, cleanup and measured incremental cost. No LLM, MCP, daemon, mandatory task per agent or stable ABI.

## D2 — Asynchronous Agent Execution

The owner accepted D2 in the unified `agents.library` v2 on hosted x86_64 AROS. The core keeps one API, internal modularity and on-demand asynchronous allocation. The split-module results are historical measurements. Qualification limits and the experimental ABI remain explicit. [D2 functional evidence](d2-acceptance.md) · [Accepted unified configuration](d2-consolidation.md)

Build on D1. Add substitutable deferred providers and correlated operations/events, explicit ownership, bounded admission, cancellation and quiescence. Include bounded subscriptions to relevant observations/events with explicit scope, unsubscribe and teardown, overflow/loss and resynchronization semantics; distinguish these from reliable terminal outcomes. Prefer a small native mechanism, not a general broker. Validate completion/cancel/late-reply races, independent agents, interleaving, failure recovery, terminal delivery and cleanup on native AROS. Cover relevant E2–E7 hypotheses without requiring shared hosting or every future multi-client scenario. Measure resource costs; avoid locks across external callbacks or waits. No mandatory parallel kernels, persistent hosting or external protocols.

## D3 — Cognitive Provider Integration

The approved internal component is implemented in the unified `agents.library`. The owner accepted the hosted x86_64 evidence within the documented qualification limits. [Approved D3 proposal](d3-cognitive-provider-proposal.md) · [D3 native acceptance evidence](d3-acceptance.md)

Build on D2 and accepted aros-inference capabilities (including E4 for language generation). Use an optional adapter to inference.library, not a duplicate inference runtime. Preserve typed modality-specific semantics and replaceable cognitive providers; deterministic agents must remain usable without inference. Validate real native model/session/request ownership, incremental results, cancellation, quiescence, failure, resource limits and independent agent state. Exercise LLM generation and stateful/adaptive SNN capabilities with bounded reference clients where supported; do not require a hybrid agent or a complete Pestinha port. Provide basic bounded context assembly with provenance and correlation, keeping model selection, advanced context policy and personality outside mandatory core. D3 is the minimum cognitive integration milestone for aros-inference E5.

## D4 — Capability Provider Integration

D4 is accepted and closed at implementation commit `4e9bdb9` for the hosted x86_64 loopback profile. The optional component uses the unchanged MCP checkpoint, and D1–D3 run with MCP absent. E5 in aros-inference subsequently closed in its hosted x86_64 profile. [Qualification and limits](d4-qualification.md)

Build on D2 and the cognitive integration established in D3. Integrate mcp.library through an optional bidirectional adapter. D4 requires three functional scenarios: an agent consuming external MCP tools, an agent selectively exposing its own capabilities through an MCP server endpoint, and the same agent exercising both roles simultaneously. Reuse existing mcp.library client/server APIs, discovery, tool registration, endpoints, transport and protocol security; do not implement a second MCP stack. The adapter maps incoming requests to authorized agent operations and outgoing operations to MCP calls. Agent identity, objectives, admission and execution remain independent of MCP endpoints. Audit the actual sibling library APIs before implementation; choose packaging and endpoint ownership based on evidence, without requiring one endpoint per agent. Retain direct native capabilities and no-MCP operation. Define per-agent capability binding, authority, admission, invocation, result correlation, context incorporation, cancellation, unknown effects and provider lifetime. Validate real native outbound and inbound MCP tool calls, including a bounded inbound request that triggers an outbound call by the same agent and returns a correlated result. Verify selective exposure, authorization in both directions, refusal without effect, cancellation, late results, bounded admission, independent operation lifetimes, no deadlock and cleanup. Exercise a cognitive decision-to-capability-to-result loop. Use safe read-only capabilities first. Advanced exposure policies, MCP subscriptions, Agent Skills and general artifact services remain preserved research, not acceptance prerequisites. Basic bidirectionality is required, not full protocol coverage. Do not require full MCP parity, all transports, A2A, AG-UI, remote model APIs or new infrastructure in aros-mcp unless a concrete blocker is identified.

D4 is the strategic stopping point before consolidating aros-inference E5: the three independent infrastructures can be exercised together. D3 remains the technical minimum for cognitive integration; D4 is a planning choice, not a mandatory dependency of inference.library. Candidate validation scenarios are a system agent using ARDA through MCP and Pestinha using adaptive SNN cognition with optional LLM/MCP. Choose bounded vertical slices according to readiness; neither full application nor both demonstrations are mandatory. A minimal native reference agent may establish the integration contract. Do not claim model-driven tool reliability or full application compatibility from synthetic tests.

## Post-D4 reference application

[AROS Pestinha](https://github.com/JJDSNT/aros-pestinha) is the first
application exercise after inference E5. Its initial design uses an
embedded agent on the Workbench owner task. Keep the native character
and its local state usable without optional cognition or MCP.

- Compare direct behavior with D2 under the same desktop workload.
  Measure independent UI progress, bounded admission and cleanup while
  a deferred operation is pending or its result is held. A stalled
  provider can expose a qualification or ownership issue.
- Recreate a live agent from local character state. Revisit persistent
  identity, hosting, attachment and durable recovery research only if
  the application needs those semantics across processes or activation.
- Check simple scalar observations first. Preserve traces of any
  behavior that demonstrably needs correlated data, timing or provenance.
  Compare application context and typed D3 integration before proposing
  a common representation.
- Test one adaptive attention behavior against a fixed policy with
  identical stimuli. Treat behavior improvement and runtime cost as
  separate outcomes. Preserve a deterministic fallback.
- Keep the D4 remote principal limitation visible for future inbound
  authority requirements. A local outbound tool exercise can use the
  qualified contract.

The [Pestinha integration plan](https://github.com/JJDSNT/aros-pestinha/blob/main/docs/agent-integration-review.md)
owns the application probes. Review measured results and attribute any
proposed change to the responsible contract before creating a delivery
milestone. The accepted D1–D4 scope and preserved research roadmap stand.

### Pestinha P2 evidence

The hosted x86_64 application candidate exercised the same character
behavior through direct, D1 and D2 dispatch. A separate deferred member
held one request while the Workbench still accepted input and the
visual member progressed. The application verified full admission,
cancelled but nonquiescent status, late effect clarification, explicit
retention and recovered capacity. A close during pending work drained
the owned provider packets and restored the owner signal mask.

This profile demonstrates sufficient D1/D2 contracts for a private
continuous desktop character using scalar observations and a local
cooperative provider. The application owns event timing and durable
character state. Reopening the local snapshot creates a fresh live
agent. This qualifies neither arbitrary provider shutdown nor
persistent hosting, richer observation representation or new platform
profiles. No agents.library change was needed.
[Native traces and Workbench captures](https://github.com/JJDSNT/aros-pestinha/blob/c5fac3e/docs/evidence/p2-hosted/README.md)

### Pestinha P3 finding

The full model passes native inference and reaches the documented D3
tensor width limit. Evaluate bounded, model-sized slot storage while
preserving small-model cost and existing retention, cancel and
quiescence semantics. Binding-scoped learned-state copy is a separate
contract proposal. [Evidence and alternatives](d3-pestinha-follow-up.md)

## Preserved research beyond the active roadmap

Persistent hosting, activation, identity and recovery; memory, experience, knowledge and learning; durable execution; collaboration, delegation, supervision and meta-agents; native desktop/environment integration and optional interoperability remain in scope as research and future evolution. No delivery numbering or implementation commitment is assigned. See [scope traceability](scope-traceability.md) and the full research index in the README.

## Delivery discipline

For each delivery, prepare a bounded implementation proposal, acceptance criteria and non-goals before implementation. Record revisions, native/host evidence separately, resource measurements, failures and limitations. Reuse valid evidence; repeat only tests whose validity is compromised or whose regression coverage is needed by changed contracts. Stop on crashes or stalls and isolate causes before continuing. Keep APIs experimental until reviewed. No mandatory dependencies between the three projects, no monorepo migration, no new workflow subsystem and no release required by this roadmap. Consolidate accepted work and documentation on main.
