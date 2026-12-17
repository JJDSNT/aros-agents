# Agents Express

Status: **SE1 accepted and closed on 2026-12-14** within its documented qualification scope (hosted x86_64; [SE1 record](se1-proposal.md#se1-acceptance-2026-12-14), tracked in [ISSUE-0001](../AI_context/issues/ISSUE-0001.md)). SE2 is pending and not started; its [protocol pin](se2-protocol-pin.md) is approved, implementation pending. Originally planned for review after Passarela Express. The [Sapience master roadmap](https://github.com/JJDSNT/aros-sapience/blob/main/docs/express-roadmap.md) preserves SE1–SE7. The 2026-12-16 KITTY direction below supersedes the prior Express cutoff at SE2. Existing delivery roadmap and native contracts remain authoritative.

## Owner direction — Agents Express for robust KITTY (2026-12-16)

[KITTY](https://github.com/JJDSNT/aros-kitt) is the reference application
and the primary acceptance target for this Express cycle, coordinated
with [Inference Express](https://github.com/JJDSNT/aros-inference/blob/main/docs/roadmap.md#inference-express--kitty-reference-delivery)
and the [Sapience joint gate](https://github.com/JJDSNT/aros-sapience/blob/main/docs/express-roadmap.md#owner-direction--kitty-as-the-joint-express-reference-product-2026-12-16).
SE1 remains closed. The [proposed joint execution roadmap](https://github.com/JJDSNT/aros-sapience/blob/main/docs/kitty-express-joint-roadmap.md)
requires J0 closure of existing Inference work before new joint implementation. J0 exit is a planning review, not approval to start the consumer. Wait for the applicable accepted [J1 provider contract handoff](https://github.com/JJDSNT/aros-sapience/blob/main/docs/kitty-express-joint-roadmap.md#j1--matched-native-foundation-and-reusable-stages) from Inference; VE3 starts consumer adaptation only after the cognitive handoff, VE4 only after the independent voice handoff and VE3.
SE2's AG-UI objective, approved pin and independent-peer acceptance remain
on the general roadmap but are deferred beyond this Express. KITTY's
sole delivery path here is direct native Agents integration; no AG-UI
endpoint, consumer experiment or protocol qualification. Keep SE2–SE7 and all accepted
evidence; do not implement them prematurely.

The [Sapience Voice Express](https://github.com/JJDSNT/aros-sapience/blob/main/docs/voice-express-roadmap.md) is the authoritative cross-project voice workstream. Recover VO12/VO13: Agents provides the optional reusable conversational capability consumed by KITTY, including perception and actuation through native Voice adapters. No voice dependency in the minimal Agents path, no new service or ABI by decree. VE3–VE5 map to the Agents contribution; VE6/VE7 prove and qualify consumption.

Order work by actual consumer blockers (see [K3 audit](https://github.com/JJDSNT/aros-kitt/blob/main/docs/agents-integration.md)):

1. **VE3 — after the accepted cognitive SDK handoff.** Requalify D3 and SE1 against the **current matched Inference SDK** and
   representative chat model. D3 pins v4 and lacks the current v6
   generation option used by ChatML (parse-special). Compare direct and
   agent-backed generation before extending the experimental SDK; preserve
   legacy/default paths and backend neutrality. Validate bounded prompt
   fragments, streamed UTF-8, retention/acknowledgement and prefix reuse
   using bounded multi-turn fixtures, no second language model. Reusable
   history policy itself is VE5, not a VE3 prerequisite.
   Within the same VE3 evidence, qualify one native session with multiple runs and reliable lifecycle:
   output/order, state snapshots/resync, cancellation and quiescence,
   reset/detach/restart, bounded storage, memory pressure, errors and
   repeated operation. Use the linked SE1 layer and public native vectors
   first, not HTTP or a mandatory host daemon.
2. Implement optional native voice perception/action integration (VO12,
   VE4) against the [formal native voice module](https://github.com/JJDSNT/aros-inference/blob/main/docs/voice-architecture.md#formalized-native-voice-module).
   Reuse D2 authority and SE1 operation/events; map typed observations
   and speech actions with bounded native payloads, profile and operation
   correlation, consent, cancellation and quiescence. Standalone Agents
   and Voice stay independent; do not implement audio or model execution
   in Agents.
   Consolidate an optional reusable conversational component (VE5):
   bounded structured history/context, text and voice turns, provider
   binding, streaming, playback-progress-aware interruption semantics and
   reset/close. Reuse SE1, with text-only and deterministic controls;
   prove a minimal Shell consumer. KITTY consumes the same native capability
   (VE6), not a second dialogue controller. No mandatory public ABI
   or daemon; compare packaging and data-plane costs from evidence.

3. **J4/VE6 — scoped product capability.** Prove one bounded, real KITTY native tool path (typed proposal,
   validation, deterministic authorization, execution/result, denial,
   cancellation/unknown effect). The scalar D1/D2 observation/action
   contract and D3 text are not a generic structured tool API. Add only
   necessary generic typed capability mediation from actual evidence;
   never interpret raw generated text as a privileged command. D4
   tracked operations and richer MCP use remain work items, activated
   if concretely demanded by the reference product.

Record VE3–VE5 evidence in the Voice Express checkpoints, not independent duplicate milestones. Acceptance uses the actual KITTY text/voice/authorized-action scenario
and [joint criteria](https://github.com/JJDSNT/aros-sapience/blob/main/docs/express-roadmap.md#joint-functional-acceptance),
with D1–D4/SE1 native regressions, no-inference/no-MCP deterministic
controls and exact matched dependency revisions. Report remaining
limitations including endianness/platform qualification separately.
This is delivery direction, not approval of ABI changes or implementation
start; no new milestone number is assigned.

## SE1 — Agent Environment Foundation

Audit accepted D1–D4 capabilities before implementation. Reuse native identity/context, asynchronous runs, subscriptions, cancellation, cognition and MCP integration where already available. Identify only missing contracts for session/task identity, lifecycle, state snapshots, event correlation and UI-independent execution. Introduce minimal hosting only if necessary. Keep application history and persistence ownership explicit; no advanced memory or scheduler requirement.

Acceptance: native test client can attach to a run, observe correlated events/state, cancel and detach without accidental authorization or cancellation. Qualify resource bounds, cleanup and errors; document any remaining platform limitations.

## SE2 — Agent Interaction Layer (AG-UI; deferred outside this Express)

Pin protocol version and supported event subset. Implement optional, independently buildable adapter in this repository, using native APIs rather than embedding HTTP/SSE in the runtime ABI. Map run start/end/error, text deltas, tool requests/results and state snapshots; qualify streaming, cancellation and bounded human interaction. Define disconnect/reconnect behavior, queue limits, stale events, approval correlation, authentication and authorization boundaries. Tool requests do not grant permission to execute. Do not claim durable replay unless implemented.

Acceptance: independent external AG-UI client demonstrates a native AROS agent run with streamed output, state synchronization, cancellation and a scoped human interaction. Test failure paths and regression of existing native contracts. Evaluate OpenBot as an optional interoperability peer after checking backend and licensing requirements; it is not a mandatory dependency. Record actual target/build/test evidence and limitations.

## Delivery boundary and ownership

Robust direct-native KITTY is the sole joint product delivery gate. SE2 retains its independent interoperability objective and separate future acceptance; its endpoint, independent-peer qualification and any experimental KITTY AG-UI client are deferred outside this Express. Inference E7 OpenAI-compatible serving is independent of this agent interaction endpoint. SE3 A2UI, SE4 A2A, SE5 persistence/proactivity, SE6 workspace and SE7 integrated qualification remain in the master roadmap, outside the native gate. All runtime, adapter, reference test client and protocol qualification code for SE1–SE2 belongs in aros-agents. VE3–VE5 Agents-side provider and conversational components also belong in aros-agents; acoustic implementation remains in aros-inference. Sapience coordinates architecture and distribution. Preserve optional dependencies and native IPC; use existing repository layout rather than imposing a new directory structure. No new repository or ABI change is assumed.

Before starting, reconcile this plan with [delivery roadmap](delivery-roadmap.md), [providers](providers.md) and current implementation; choose concrete increments and qualification targets based on evidence.

## SE3 — A2UI research note (deferred)

Feelin is a historical native Amiga GUI framework with an AROS/x86 port reported in 2005. Its original declarative XML object/application construction, extensible classes and CSS styling make it a relevant candidate for future A2UI research alongside Zune. See the [original project](https://www.feelin.fr/) and [source distributions](https://feelin.fr/download/).

At the SE3 review, evaluate Zune and recovery/modernization of Feelin with native A2UI support initially as independent alternatives. Feelin's potentially greater declarative and dynamic composition flexibility is a motivation for investigating it, not an established comparative result. Only after assessing each toolkit's capabilities should a shared protocol core be considered, where evidence supports reuse without constraining either toolkit. Protocol parsing, validation, data models and event processing may be candidates for sharing; native object creation, layout, styling, incremental rendering and catalogs may remain toolkit-specific. Do not assume equivalent graphical capabilities or require a common graphical abstraction. Preserving each toolkit's native flexibility takes precedence over code reuse; different catalogs and supported capabilities are legitimate outcomes. Evaluate reuse of existing native classes through explicit A2UI catalogs, including agent-interaction components where appropriate. Compare actual source availability, licensing, current AROS build compatibility, incremental updates, data binding, event handling, authorization and object lifecycle. The historical AROS port's presence in upstream Git history is unconfirmed; no current native build or A2UI compatibility has been demonstrated.

This is a preserved research option, not an architecture selection, dependency, implementation commitment or change to SE2 acceptance. Feelin recovery remains an open question; The SE2 protocol milestone itself remains unchanged.

## Design review and reuse discipline

SE1 begins with a critical audit, not unconditional reuse. Evaluate existing D1–D4 contracts and implementations against the SE1–SE7 architecture and actual evidence, including known qualification gaps and application findings. Preserve sound native mechanisms and optional dependencies. Correct or refactor evidenced design defects that compromise the Express foundation or its architectural extensibility; document alternatives, impact, regression criteria and obtain owner review for material changes. Prior acceptance is evidence within its qualified scope, not proof of universal correctness. Avoid sunk-cost reasoning, speculative rewrites and implementing SE3–SE7 early. Structural corrections necessary for the native KITTY gate and accepted foundations are in scope; future functionality is not. Maintain operational state, internal issues and evidence in AI_context.

## R2 — shared HTTP follow-up

Historical owner decision (2026-12-13, before KITTY redirection): retain a minimal, decoupled and replaceable HTTP/SSE listener for SE2 qualification; do not block Agents Express on http.library. Capture transport requirements, qualification evidence and potential reusable code for S26. After SE2, http.library is the next Sapience engineering objective, initially developed in aros-sapience; subsequent Agents integration should replace the provisional transport where qualified. This does not extend the SE2 interoperability milestone or authorize implementation beyond existing review gates; review sequencing under the new native KITTY direction and later transport decisions. The later owner-approved libwebsockets port is the shared transport direction; the deferred SE2 plan will require qualification of HTTP/SSE client/server in that port rather than a duplicate HTTP engine; no transport work is in this native Express. The temporary listener decision is historical; review this transport change without changing the AG-UI pin. See [joint roadmap](https://github.com/JJDSNT/aros-sapience/blob/main/docs/kitty-express-joint-roadmap.md) and [Sapience master roadmap](https://github.com/JJDSNT/aros-sapience/blob/main/docs/express-roadmap.md).
