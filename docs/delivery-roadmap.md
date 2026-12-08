# Functional delivery roadmap

Approved planning direction; individual implementations and acceptance evidence remain pending. D1–D7 are software deliveries, not replacements for R0–R5 research or E1–E10 experiments. Preserve existing research, hypotheses, evidence and open decisions. Map experiments to deliveries by relevant risk, not by requiring every experiment to close first. Keep scope proportional to demonstrated need.

| Delivery | Scope | Relevant research/experiments |
|---|---|---|
| D1 — Native Agent Core | Experimental native agents.library, private embedded deterministic agents | R0–R2, E1, native baseline of E10 |
| D2 — Asynchronous Agent Execution | Deferred providers, bounded execution and lifecycle | R1–R2, E2–E7 as applicable, E10 |
| D3 — Cognitive Provider Integration | Optional native inference.library adapter | R2–R3, E2–E7 and E10 as applicable |
| D4 — Capability Provider Integration | Optional mcp.library adapter and native capabilities | R2–R3, E2–E7 and E10 as applicable |
| D5 — Persistent Agent Environment | Optional hosting, activation, identity and persistence | R4, E5/E9/E10 |
| D6 — Multi-Agent Computing | Bounded collaboration, delegation and supervision | R4, E8 and relevant concurrency/authority experiments |
| D7 — Agentic Operating Environment | Native desktop/environment integration and optional interoperability | R4, relevant experiments and new evidence gates |

R5 (public ABI review) remains evidence-driven, not a commitment to stabilize at a particular delivery.

## D1 — Native Agent Core

Continue the existing E1 experiments and preserve their evidence; do not restart valid work. Close outstanding oracle, reuse, lifecycle/fault and native cost questions according to the E1 protocol. Deliver an experimental native library and independent client exercising private identity, achievement and maintenance objectives, observations, deterministic strategies, mediated local capabilities and explicit authority. Compare with direct Exec baseline. Accept on native behavior, refusal, bounded progress, ownership, cleanup and measured incremental cost. No LLM, MCP, daemon, mandatory task per agent or stable ABI.

## D2 — Asynchronous Agent Execution

Build on D1. Add substitutable deferred providers and correlated operations/events, explicit ownership, bounded admission, cancellation and quiescence. Validate completion/cancel/late-reply races, independent agents, interleaving, failure recovery, terminal delivery and cleanup on native AROS. Cover relevant E2–E7 hypotheses without requiring shared hosting or every future multi-client scenario. Measure resource costs; avoid locks across external callbacks or waits. No mandatory parallel kernels, persistent hosting or external protocols.

## D3 — Cognitive Provider Integration

Build on D2 and accepted aros-inference capabilities (including E4 for language generation). Use an optional adapter to inference.library, not a duplicate inference runtime. Preserve typed modality-specific semantics and replaceable cognitive providers; deterministic agents must remain usable without inference. Validate real native model/session/request ownership, incremental results, cancellation, quiescence, failure, resource limits and independent agent state. Exercise LLM generation and stateful/adaptive SNN capabilities with bounded reference clients where supported; do not require a hybrid agent or a complete Pestinha port. Keep model selection, context policy and personality outside mandatory core. D3 is the minimum cognitive integration milestone for aros-inference E5.

## D4 — Capability Provider Integration

Build on D2 and the cognitive integration established in D3. Integrate mcp.library as an optional capability provider; reuse its supported discovery, tool access, transport and security mechanisms rather than implementing MCP again. Retain direct native capabilities and no-MCP operation. Define per-agent capability binding, authority, admission, invocation, result correlation, context incorporation, cancellation, unknown effects and provider lifetime. Validate a real native MCP tool call, refusal without effect, bounded failure/cancel behavior and cleanup; exercise a cognitive decision-to-capability-to-result loop. Use safe read-only capabilities first. Do not require full MCP parity, all transports, A2A, AG-UI, remote model APIs or new infrastructure in aros-mcp unless a concrete blocker is identified.

D4 is the strategic stopping point before consolidating aros-inference E5: the three independent infrastructures can be exercised together. D3 remains the technical minimum for cognitive integration; D4 is a planning choice, not a mandatory dependency of inference.library. Candidate validation scenarios are a system agent using ARDA through MCP and Pestinha using adaptive SNN cognition with optional LLM/MCP. Choose bounded vertical slices according to readiness; neither full application nor both demonstrations are mandatory. A minimal native reference agent may establish the integration contract. Do not claim model-driven tool reliability or full application compatibility from synthetic tests.

## D5 — Persistent Agent Environment

Evaluate optional agentsd or alternative hosting, activation, attachment, persistent identity and state recovery. Validate ownership, revision compatibility, stale-generation rejection and bounded storage/recovery. Keep embedded operation independent; distinguish persistence from durable execution. Memory and learning policies remain optional services.

## D6 — Multi-Agent Computing

Evaluate bounded delegation, cooperation, composition, supervision and meta-agents using ordinary agent contracts. Validate authority attenuation, correlation, bounded recursion, failure isolation and resource accounting before model-driven composition. No mandatory external collaboration protocol or general workflow engine.

## D7 — Agentic Operating Environment

Evaluate native desktop integration, perception, mixed initiative, manual control and optional A2A/AG-UI/A2UI adapters where justified. Validate transparent authority, user control, bounded interaction and concrete native use cases. The environment remains the ambition, not the mandatory library feature list.

## Delivery discipline

For each delivery, prepare a bounded implementation proposal, acceptance criteria and non-goals before implementation. Record revisions, native/host evidence separately, resource measurements, failures and limitations. Reuse valid evidence; repeat only tests whose validity is compromised or whose regression coverage is needed by changed contracts. Stop on crashes or stalls and isolate causes before continuing. Keep APIs experimental until reviewed. No mandatory dependencies between the three projects, no monorepo migration, no new workflow subsystem and no release required by this roadmap. Consolidate accepted work and documentation on main.
