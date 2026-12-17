# Research roadmap

R0: audit candidates, pin revisions, identify reuse and measure minimal builds. R1: internal runtime prototype with mock models/tools, budgets, lifecycle model and mutants. R2: native integration and small profile measurements. R3: protected remote model adapter and optional MCP adapter; OpenPets and MIDI exercises. R4: evaluate persistence, skills, A2A, AG-UI and agentsd. R5: public ABI only after evidence and review.

Open decisions: C versus C++ subset, allocation, ownership, provider contracts, context, storage, identity, policy, scheduling, protocol versions, distribution and license. No upstream code or mandatory dependency approved. Independent of aros-mcp milestones.

## Agent Skills and persistent agents (owner direction, 2026-12-17)

Support for Agent Skills and persistent agents is a future functional
requirement within R4, coordinated with the existing Sapience SE5
persistence/proactivity workstream. The persistent representation is explicitly
open. `MODELS:` remains the established model contract; `AGENTS:`, `SKILLS:`
and `MCPS:` are candidate native logical locations (not frozen contracts).
See [Skills, persistence and logical locations](skills-and-persistence.md)
for scope, boundaries and qualification. No new delivery number, mandatory
daemon, runtime or change to approved Express scope.

## Additional research gates

Before committing to an ABI, compare minimal loop and optional orchestration, context and memory providers, artifact references and bounded event delivery. Investigate durability separately from session persistence; evaluate task quality separately from correctness and footprint. See [evaluation](evaluation.md) and [durable execution](durable-execution.md). Existing milestone ordering remains provisional; no new mandatory dependencies.

## Optional learning research

Investigate bounded experience capture, external or local learning providers, scoped knowledge retrieval and validation before selecting interfaces. Compare synchronous, deferred and remote consolidation; keep the minimal runtime independent. Learning evaluation must establish improvement beyond retention. No new mandatory milestone or dependency.

## Native subsystem and meta-agent research gates

Before ABI selection, investigate identity/ownership/attachment, registry and activation, native IPC, shared provider scheduling and deterministic supervision. Compare library/service/hybrid costs. Prototype bounded factory and delegation with mock agents before model-driven composition; validate revision and authority contracts before evolution. No mandatory new service or implementation milestone.

## Core research gates

Use research-decisions.md and core-experiments.md to close hypotheses with evidence. Prioritize operational semantics, ownership and cancellation before higher-level services; compare direct Exec and mock providers before live inference.

## Environment research direction

Investigate native environment capabilities, continuous cognition and mixed-initiative interaction alongside core contracts. Compare a non-LLM behavioral agent and native specialist cooperation with manual baseline before claiming experiential unity. No mandatory UI or external platform. See agentic-seamlessness.md.

## Native integration and collective cognition research

Continue source inspection of task.resource, application.library, Workbench, ARexx, CAMD, DNS-SD and timer.device. Pin source revisions before implementation. Investigate perception and existence contracts, then bounded cooperation, conflict resolution and vertical demonstration. Preserve manual baseline and resource measurements.

## Recovering simplicity

Use the minimal vertical slice and evidence gates in simplicity-and-scope.md to bound experiments. Separate optional cognitive and collective services from necessary core semantics. Establish measured baseline costs before fixing numerical budgets.

## Convergence before core expansion

Consolidate agent semantics, minimal anatomy, programming model, developer experience and computational proportionality. Use E1 as the first discriminating experiment, then E2/E3 where justified. Behavioral desktop, MIDI and shell mock examples test generality without modifying external projects. Higher-level collective research remains open, not a prerequisite.

## Operational convergence gate

Use e1-experiment-protocol.md and the five refined operational models to prepare an internal private deterministic prototype. E1 closed on its hosted native evidence with D1 acceptance. E2/E3 now inform the D2 proposal. Host harness results do not establish native AROS footprint or safety.

## External agent and user-interface interoperability

Within the provisional R4 research scope, evaluate optional A2A and AG-UI adapters after the native core contracts are established. Compare agent delegation and task lifecycle against native semantics, and UI event streaming, state resynchronization and human approval against bounded interaction contracts. Use independent peers and native or remote UI demonstrations; measure footprint and failure recovery. See [protocol boundaries](providers.md#optional-a2a-and-ag-ui-interoperability). No new mandatory gate, repository or dependency; E1 remains the first core experiment.

## Shared communication research

Within optional R4 research, evaluate A2UI and reusable transport components alongside A2A and AG-UI. Follow the [aros-mcp transport research](https://github.com/JJDSNT/aros-mcp/blob/main/docs/opencode-interoperability.md) for evidence, not as a mandatory dependency. Preserve E1 priority and independent runtime operation; OpenCode delivery belongs to the MCP interoperability workstream.

## Functional delivery track

The [D1–D4 functional delivery roadmap](delivery-roadmap.md) complements R0–R5 and E1–E10. D1 is accepted and E1 is closed. The synchronous and asynchronous APIs now share one experimental library after D2 validation. D3 (cognitive provider integration with inference.library) and D4 (capability provider integration with mcp.library) remain separate optional integrations. D3 is accepted on hosted x86_64 AROS. D4 is accepted within its [hosted qualification scope](d4-qualification.md). aros-inference E5 is accepted within its hosted x86_64 profile. [AROS Pestinha](https://github.com/JJDSNT/aros-pestinha) is the next reference application before inference E6. Its desktop and adaptive probes can inform the open agent research gates. ARDA remains a separate candidate integration exercise. Broader research remains preserved without future delivery numbering or sequencing. [Scope traceability](scope-traceability.md) · [Unified D1/D2 packaging](d2-consolidation.md)
