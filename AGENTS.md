# Contributor guidance

Read README and docs/roadmap.md. Record evidence, revisions and licenses before reuse. Distinguish hypotheses from decisions. Keep projects independent, resources bounded and ownership explicit. No public ABI or mandatory daemon before experiments. English documentation; approved changes directly on main.

Read docs/vision.md and the expanded research index in README before architecture work. Treat reference capabilities as alternatives to investigate, not mandatory features or adopted dependencies. Record decisions separately from research; preserve the minimal embedded path.

Read docs/learning-engineering.md when investigating learning capabilities. Distinguish retention, knowledge validation and measured behavioral improvement. Do not assume a mandatory learning engine, model training or external knowledge system.

Read docs/native-agent-subsystem.md and docs/meta-agents.md for OS-first work. Preserve native agent execution, application specialization, optional hosting and private embedded paths. Treat meta-agent operations as authorized ordinary capabilities; keep deterministic enforcement independent of inference. Do not infer a mandatory global registry or physical modules from logical planes.

Read docs/research-decisions.md, docs/agent-core.md and docs/core-experiments.md before implementation proposals. Distinguish established constraints from hypotheses; compare direct Exec baseline and preserve optional services. No public ABI before evidence.

Treat docs/agentic-operating-environment.md as the project north star and docs/agentic-seamlessness.md as proposed experiential validation. External agent integration is complementary, not the primary goal. Preserve direct OS interaction, continuous non-LLM agents, private agents, optional representations and explicit authority. Do not equate seamlessness with concealed actions or mandatory inference.

Read docs/native-environment-anatomy.md, agent-existence.md and agent-perception.md before proposing native integration. Distinguish source observations from hypotheses; use public APIs and verify ownership/teardown. Read agent-coherence.md before proposing collective coordination. No mandatory cognitive architecture or global workspace.

Consult docs/comparative-agent-infrastructure.md for comparative research and terminology. Treat external initiatives as research leads, not dependencies or mandatory architectural choices. Verify primary sources before deriving requirements.

Before expanding core scope, consult docs/simplicity-and-scope.md. Preserve a minimal private deterministic agent baseline, compare native alternatives, and require evidence for core additions. Warp is an experience reference only (docs/warp-reference.md).

For programming-model research, consult docs/agent-oriented-programming.md, docs/minimal-agent-anatomy.md, docs/agent-programming-model.md, docs/agent-developer-experience.md and docs/computational-proportionality.md. Treat semantic anatomy as distinct from API representation; compare direct native baselines before promoting core mechanisms.

For operational convergence consult the five agent state/lifecycle/execution/interaction/capability model documents and docs/e1-experiment-protocol.md. These are candidate semantics, not mandatory API objects. E1 compares equivalent direct and candidate implementations; do not expand its scope to deferred or shared execution.

## Agents Express preparation

Before Express work, read [AI_context/current_state.md](AI_context/current_state.md), [Agents Express](docs/express-roadmap.md), the [functional delivery roadmap](docs/delivery-roadmap.md) and the linked Sapience master roadmap. Owner direction (2026-12-16): robust native KITTY is the joint Agents/Inference Express reference delivery and acceptance gate, subject to owner start approval. SE1 remains accepted; SE2 AG-UI remains a planned independently qualified endpoint and, under the [joint roadmap proposal](https://github.com/JJDSNT/aros-sapience/blob/main/docs/kitty-express-joint-roadmap.md), KITTY is the direct native product. SE2 endpoint implementation, independent conformance and possible experimental KITTY AG-UI client are deferred outside this Express. J0 must close the existing Inference commitments before owner-authorized joint implementation; SE2–SE7 inform design but are not active implementation scope. Follow [Sapience Voice Express](https://github.com/JJDSNT/aros-sapience/blob/main/docs/voice-express-roadmap.md) for VE3–VE5, the optional reusable native conversation and voice-provider integration; KITTY is the reference consumer, not the orchestration owner. Prioritize actual KITTY blockers and preserve standalone deterministic and cognitive Agents controls. Critically audit D1–D4 before reuse; fix evidenced design defects needed for a sound Express foundation rather than preserving them by inertia. Avoid unjustified rewrites and premature features. Keep existing internal issues, current state, decisions, raw evidence and qualification limits current. Follow shared aros-sdk POLICY.md, WORKFLOW.md and WORKSPACES.md before manipulating shared AROS worktrees, builds or images; use only owned resources.

## AROS toolchains, SDKs and shared workspaces

AROS toolchains, SDKs and working rules live in `~/aros-sdk` (own git repository, https://github.com/JJDSNT/aros-sdk). Follow `~/aros-sdk/POLICY.md` and `~/aros-sdk/WORKFLOW.md`; read and update `~/aros-sdk/WORKSPACES.md` before creating, switching, building in, testing with or deleting any AROS worktree, build, image or shared host resource. Work only in directories your agent owns.

## Endianness independence (required)

Follow the [shared endianness policy](https://github.com/JJDSNT/aros-sdk/blob/main/POLICY.md#7-endianness-independence). Design portable code for both little-endian and big-endian targets; never implicitly depend on host byte order. Use explicit format/protocol conversions at binary boundaries, preserving existing native ABI semantics. Do not infer big-endian runtime qualification from cross-compilation or host tests.

Retrospective audit: schedule an explicit open work item in the existing tracker or backlog at the next relevant development cycle. Apply the requirement immediately to new or modified code.

Audit focus: agent session/state and event representations, persisted data, typed MCP/Inference adapters and AG-UI/A2A serialization; reuse the recorded pending big-endian qualification. Record exact revisions, configurations, findings, corrective actions, byte-vector/interoperability tests and actual LE/BE qualification or blockers. Preserve approved priorities and Express scope.
