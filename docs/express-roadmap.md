# Agents Express

Status: **SE1 accepted and closed on 2026-12-14** within its documented qualification scope (hosted x86_64; [SE1 record](se1-proposal.md#se1-acceptance-2026-12-14), tracked in [ISSUE-0001](../AI_context/issues/ISSUE-0001.md)). SE2 is pending and not started; its [protocol pin](se2-protocol-pin.md) is a draft. Originally planned for review after Passarela Express. The [Sapience master roadmap](https://github.com/JJDSNT/aros-sapience/blob/main/docs/express-roadmap.md) preserves SE1–SE7. Agents Express ends at SE2. Existing delivery roadmap and native contracts remain authoritative.

## SE1 — Agent Environment Foundation

Audit accepted D1–D4 capabilities before implementation. Reuse native identity/context, asynchronous runs, subscriptions, cancellation, cognition and MCP integration where already available. Identify only missing contracts for session/task identity, lifecycle, state snapshots, event correlation and UI-independent execution. Introduce minimal hosting only if necessary. Keep application history and persistence ownership explicit; no advanced memory or scheduler requirement.

Acceptance: native test client can attach to a run, observe correlated events/state, cancel and detach without accidental authorization or cancellation. Qualify resource bounds, cleanup and errors; document any remaining platform limitations.

## SE2 — Agent Interaction Layer (AG-UI)

Pin protocol version and supported event subset. Implement optional, independently buildable adapter in this repository, using native APIs rather than embedding HTTP/SSE in the runtime ABI. Map run start/end/error, text deltas, tool requests/results and state snapshots; qualify streaming, cancellation and bounded human interaction. Define disconnect/reconnect behavior, queue limits, stale events, approval correlation, authentication and authorization boundaries. Tool requests do not grant permission to execute. Do not claim durable replay unless implemented.

Acceptance: independent external AG-UI client demonstrates a native AROS agent run with streamed output, state synchronization, cancellation and a scoped human interaction. Test failure paths and regression of existing native contracts. Evaluate OpenBot as an optional interoperability peer after checking backend and licensing requirements; it is not a mandatory dependency. Record actual target/build/test evidence and limitations.

## Delivery boundary and ownership

SE2 is the Express delivery gate. SE3 A2UI, SE4 A2A, SE5 persistence/proactivity, SE6 workspace and SE7 integrated qualification remain in the master roadmap, outside this gate. All runtime, adapter, reference test client and protocol qualification code for SE1–SE2 belongs in aros-agents. Sapience coordinates architecture and distribution. Preserve optional dependencies and native IPC; use existing repository layout rather than imposing a new directory structure. No new repository or ABI change is assumed.

Before starting, reconcile this plan with [delivery roadmap](delivery-roadmap.md), [providers](providers.md) and current implementation; choose concrete increments and qualification targets based on evidence.

## SE3 — A2UI research note (deferred)

Feelin is a historical native Amiga GUI framework with an AROS/x86 port reported in 2005. Its original declarative XML object/application construction, extensible classes and CSS styling make it a relevant candidate for future A2UI research alongside Zune. See the [original project](https://www.feelin.fr/) and [source distributions](https://feelin.fr/download/).

At the SE3 review, evaluate Zune and recovery/modernization of Feelin with native A2UI support initially as independent alternatives. Feelin's potentially greater declarative and dynamic composition flexibility is a motivation for investigating it, not an established comparative result. Only after assessing each toolkit's capabilities should a shared protocol core be considered, where evidence supports reuse without constraining either toolkit. Protocol parsing, validation, data models and event processing may be candidates for sharing; native object creation, layout, styling, incremental rendering and catalogs may remain toolkit-specific. Do not assume equivalent graphical capabilities or require a common graphical abstraction. Preserving each toolkit's native flexibility takes precedence over code reuse; different catalogs and supported capabilities are legitimate outcomes. Evaluate reuse of existing native classes through explicit A2UI catalogs, including agent-interaction components where appropriate. Compare actual source availability, licensing, current AROS build compatibility, incremental updates, data binding, event handling, authorization and object lifecycle. The historical AROS port's presence in upstream Git history is unconfirmed; no current native build or A2UI compatibility has been demonstrated.

This is a preserved research option, not an architecture selection, dependency, implementation commitment or change to SE2 acceptance. Feelin recovery remains an open question; Agents Express continues through SE2 unchanged.

## Design review and reuse discipline

SE1 begins with a critical audit, not unconditional reuse. Evaluate existing D1–D4 contracts and implementations against the SE1–SE7 architecture and actual evidence, including known qualification gaps and application findings. Preserve sound native mechanisms and optional dependencies. Correct or refactor evidenced design defects that compromise the Express foundation or its architectural extensibility; document alternatives, impact, regression criteria and obtain owner review for material changes. Prior acceptance is evidence within its qualified scope, not proof of universal correctness. Avoid sunk-cost reasoning, speculative rewrites and implementing SE3–SE7 early. Structural corrections necessary for SE1–SE2 are in scope; future functionality is not. Maintain operational state, internal issues and evidence in AI_context.

## R2 — shared HTTP follow-up

Owner decision (2026-12-13): retain a minimal, decoupled and replaceable HTTP/SSE listener for SE2 qualification; do not block Agents Express on http.library. Capture transport requirements, qualification evidence and potential reusable code for S26. After SE2, http.library is the next Sapience engineering objective, initially developed in aros-sapience; subsequent Agents integration should replace the provisional transport where qualified. This does not extend the SE2 gate or authorize implementation beyond existing review gates. See [Sapience master roadmap](https://github.com/JJDSNT/aros-sapience/blob/main/docs/express-roadmap.md).
