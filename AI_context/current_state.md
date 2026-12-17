# Current state

The D1 native core proposal was approved on 2026-12-08. The reviewed baseline was main at `c7e8d15`. The approved aros-inference E4 handoff is recorded at `814229f`, with ISSUE-0020 closed.

The owner accepted D1 and closed E1 on 2026-12-08. D1 qualification gaps for m68k, constrained hardware and whole-path stack high-water remain recorded. [D1 acceptance](../docs/d1-acceptance.md) · [Evidence provenance](evidence/d1/provenance.md)

The owner accepted D1 and D2 within the hosted x86_64 scope, including the unified `agents.library` v2 consolidation at `b561590`. D2 acceptance is closed. The accepted direction is one operational core and public interface, internal modularity and on-demand asynchronous allocation. The split prototype is historical evidence. The ABI remains experimental. Preserve the m68k, constrained-hardware and stack high-water gaps and the provider-quiescence recovery limits. [Unified packaging evidence](../docs/d2-consolidation.md) · [D2 functional evidence](../docs/d2-acceptance.md)

The owner approved the revised internal D3 direction at `8619506`. The native loading probe passed at `b0fa9e5`, and the unified cognition implementation landed at `fa6141a`. The hosted x86_64 generative and adaptive examples, absence and failure controls, cancellation tests and measured resource costs were accepted by the owner at the qualification scope documented in `2a69946`. D3 acceptance is closed. The original client-side prototype was preserved locally and its correlation and receipt logic informed the internal implementation. [D3 acceptance](../docs/d3-acceptance.md) · [Raw logs and provenance](evidence/d3/README.md) · [Build and verify](../docs/build-d3.md)

D4 and inference E5 are closed within their qualified profiles. The independent AROS Pestinha project is the next reference application before inference E6. Its [post-D4 evidence plan](../docs/delivery-roadmap.md#post-d4-reference-application) links application probes to preserved agent research. A native hosted probe with the real agents.library v3 and unchanged experimental mcp.library passed 58 checks. The first probe remains historical evidence. The prior blocking-runner draft is retained as historical context. [Checkpoint and reproduction](../tests/d4/README.md)

The optional bidirectional MCP component is packaged in agents.library v4. Hosted x86_64 evidence covers successful composition, composed cancellation, and the D3 result-to-authorized-MCP path. The maintainer accepted D4 at implementation commit `4e9bdb9` within the documented hosted loopback scope. All recorded qualification limits remain open for later review. [Qualification](../docs/d4-qualification.md)

The Pestinha P2 candidate qualified the existing D1/D2 contracts in
a hosted Workbench case, including parallel desktop progress with a
held result and fresh-instance snapshot restore. Native trace and
remaining research boundaries are recorded in the
[post-D4 roadmap](../docs/delivery-roadmap.md#pestinha-p2-evidence).

Pestinha P2 is accepted. P3 reproduced the D3 temporal width limit for a
model the inference SDK accepts. The bounded storage alternatives
and acceptance tests are tracked for review. D1–D4 remain accepted in
their recorded scopes. [D3 follow-up](../docs/d3-pestinha-follow-up.md)

## Planned next intervention — Agents Express (2026-12-13)

Owner direction: prepare SE1–SE2 for review after Passarela Express; implementation is not started or authorized by this note. Read [Agents Express](../docs/express-roadmap.md) and the [SE1–SE7 master roadmap](https://github.com/JJDSNT/aros-sapience/blob/main/docs/express-roadmap.md). SE2 is the Express gate; SE3 A2UI, SE4 A2A, SE5 persistence/proactivity, SE6 workspace and SE7 integrated qualification remain future evolution, not active implementation scope. Preserve all prior research, issues, acceptance evidence and qualification gaps.

SE1 first audits D1–D4 and outstanding findings (including Pestinha P3) against the full architectural trajectory. Reuse sound contracts and implementations; do not preserve design flaws merely because work was accepted in a narrower profile. Correct or refactor demonstrated structural defects necessary for SE1–SE2, with evidence, bounded proposals, regression criteria and owner review for material scope or ABI changes. Avoid speculative rewrites and premature future features. SE2 qualifies optional AG-UI interoperability with an independent client. Record findings, decisions, tasks, revisions, test evidence and blockers in this tracker and the existing internal issue structure. Check current sibling SDKs and known Inference limitations before qualification; do not silently absorb sibling defects into Agents scope.

## SE1 started — audit (2026-12-13)

Owner authorized the start of SE1 with the audit and the tracker, ahead of Passarela Express E3. No implementation, ABI change or AROS build is authorized yet. Tracker: [ISSUE-0001](issues/ISSUE-0001.md). Audit draft for review: [SE1 foundation audit](../docs/se1-foundation-audit.md) — reusable D1–D4 mechanisms, gaps G1–G6 (run/session identity, snapshot tied to the event stream, scoped cancel, streamed output events, deferred human decision, cross-task attachment), D3 generation bounds L1 (same storage family as Pestinha P3) and decisions D-1 to D-5 pending owner review.

Owner approved D-1 to D-5 with refinements on 2026-12-13 (recorded in ISSUE-0001). Drafts for review: [SE1 proposal](../docs/se1-proposal.md) (optional session layer on public vectors, attachments with rights, run/session identity, snapshot at a session sequence, interrupts with idempotent resume, R1 and P3+L1 inside SE1) and [SE2 protocol pin](../docs/se2-protocol-pin.md) (AG-UI 1.0 at `c19baf7`, event subset, replaceable HTTP/SSE transport, `@ag-ui/client` 1.0.5 as primary independent client, OpenBot optional).

A3 and B1 approved with refinements on 2026-12-13 (ISSUE-0001). A4.1 done for review: the session layer interface (`include/libraries/agents_session.h`) and implementation (`src/session.c`) on the public D2 vectors, with a Linux-host model (`scripts/check-session-host.sh`: 7 scenarios under ASan/UBSan, 7 mutants rejected). This is intermediate host evidence, not native AROS evidence. Next: A4.2 native hosted probe, pending authorization.

A4.1 accepted within its Linux-host scope. A4.2 done for review on hosted x86_64 with the `current` pair: unchanged agents.library ABI (byte-identical v2), session layer qualified natively (scenarios, provider task, late completion, observer churn, memory and stack), D1/D2 regressions pass. Observation: 224 bytes per exited child process on this image, independent of agents.library, origin not established; it reproduces a prior aros-inference E1 record (corrected 2026-12-14) ([record](../docs/se1-proposal.md#residual-of-224-bytes-per-exited-process)). A4.3 authorized. Previously worded as a platform observation; corrected. Pending: A4.3 (D3 streaming, R1), A4.4 (P3+L1), D4 tracked operations, 32-bit, big-endian, m68k, constrained hardware. [Result](../docs/se1-proposal.md#a42-result-native-hosted-x86_64)

A4.3 done for review: streamed D3 generation through session events (application counter, `AGENT_SE_OUTPUT`, output before finish), session scenarios on v3 with and without inference.library, D3 regressions on the current pair, Streaming uses the typed source table, accepted 2026-12-14. R1 implemented and qualified on the fault stage (2026-12-14): R-2 reconciliation and recovery, R-3 disable on table exhaustion, `AgentCogAccounting` (agents.library 3.1), injection of F1–F5, F8, late records, unknown effect and exhaustion; R-2a documented as a temporary limitation; InfDiscardRequest proposed to aros-inference, not implemented. A4.3 accepted and closed 2026-12-14. A4.4 authorized; its [storage proposal](../docs/se1-a44-storage-proposal.md) awaits owner decisions before implementation. API and ABI are not frozen (owner policy 2026-12-14): the R1 vector moved the D4 MCP offsets; v3 is 3.1, v4 4.1; D4 and E5 consumers were rebuilt and requalified, historical pinned sets kept. The 208-byte first-generation residual has a counterpart in the aros-inference E1 record; relation not established. Overlay runners: coordination note in aros-sdk, no consolidation. Pending: A4.4 (P3+L1), D4 tracked operations, 32-bit, big-endian, m68k, constrained hardware, SMP; SE2 not started. [Result](../docs/se1-proposal.md#a43-result-d3-streaming-and-r1-native-hosted-x86_64)

A4.4 implemented and qualified on hosted x86_64 (2026-12-14), for owner review: configurable reservation per cognitive context with `AgentCogSize` equal to the reported reservation, circular generation windows bounded in bytes and pieces with HOLD (default) and WINDOW retention and `AgentCogConsume`, oversize pieces cancelled and counted without truncation, session holders with owner acknowledgement and revocation, up to eight cognitive contexts per D2 context, temporal widths up to a configurable ceiling. Qualified: 128-token stream through a 16-piece window with parity against a direct control, WINDOW eviction, wraparound under each limit, cancel while full, rollback, Agents-owned synthetic 30×55, 64×64 and 65×65 models byte-identical to a direct control, generation and temporal models in one session with independent backpressure, cancellation, R1 containment and reclamation; D1–D4 Agents-owned regressions rerun. Interface: agents.library 2.1, 3.2, 4.2 (vectors 33–34 appended, MCP at 35–40). Observed external limits: one language model at a time in inference.library v4; 224 bytes per inference-context worker process. Downstream E5 and Pestinha adapt in their own cycles. Pending: D4 tracked operations, 32-bit, big-endian, m68k, constrained hardware, SMP; SE2 not started. [Record](../docs/se1-a44-storage-proposal.md#8-implementation-and-qualification-2026-12-14)

**SE1 accepted and closed (2026-12-14)** within its documented qualification scope, including A4.4 and all its implementation decisions. Remaining limits: D4 tracked operations, 32-bit, big-endian, m68k, constrained hardware, SMP; external constraints recorded in the [A4.4 record](../docs/se1-a44-storage-proposal.md#86-acceptance-2026-12-14). The SE1 workspace is closed. **Next: SE2 (AG-UI interaction layer), pending; not started.** [SE1 record](../docs/se1-proposal.md#se1-acceptance-2026-12-14)


## Express redirection — KITTY (2026-12-16)

Owner direction supersedes the earlier pending SE2-only plan: robust native agent-backed KITTY is the reference product for both Agents and Inference Express. See the [revised Express roadmap](../docs/express-roadmap.md) and [joint Sapience gate](https://github.com/JJDSNT/aros-sapience/blob/main/docs/express-roadmap.md#joint-functional-acceptance). SE1 remains accepted; SE2's approved AG-UI pin remains, implementation pending. The [proposed joint roadmap](https://github.com/JJDSNT/aros-sapience/blob/main/docs/kitty-express-joint-roadmap.md) now records the owner's clarified direction: direct native KITTY product delivery only; defer SE2 endpoint, independent-peer qualification and experimental KITTY AG-UI consumption outside this Express. Preserve the approved pin and research for later review. J0 precedes joint implementation. Next planning increment: reconcile D3 with the current Inference SDK (ChatML generation options, model/session and resource lifecycle), derive concrete native text/voice/action acceptance from KITTY, then review bounded implementation proposals with the owner. Preserve all prior evidence and standalone applications. No code, ABI or test execution is claimed by this record.


## Owner direction — Skills and persistence (2026-12-17)

Record future support for Agent Skills and persistent agents in R4, coordinated
with Sapience SE5. Keep the persistence format, layout and hosting mechanism
open. Preserve the established `MODELS:` contract; evaluate `AGENTS:`,
`SKILLS:` and `MCPS:` as candidate logical roots. See the
[scope and decisions](../docs/skills-and-persistence.md). Optional MCP Skills
transport is tracked separately by aros-mcp; no mandatory dependency or
change to the direct-native KITTY gate. Documentation only; no implementation
or qualification started.
