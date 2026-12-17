# Research decision register

Status: incubation. This register separates established project constraints from candidate design choices; it does not adopt an ABI.

## Established constraints
- Native OS-first infrastructure; applications specialize behavior.
- Model/provider independence; remote inference is not remote agent identity.
- No mandatory MCP, daemon, learning engine, model training or external knowledge system.
- Preserve independent projects and private embedded execution.
- Meta-agent role confers no intrinsic privilege; deterministic enforcement independent of inference.
- No claims of kernel isolation, measured footprint or implementation readiness.
- SE1 accepted and closed (owner decision, 2026-12-14) within its documented hosted x86_64 scope; A4.4 implementation decisions approved ([record](se1-a44-storage-proposal.md#86-acceptance-2026-12-14)). One model per cognitive context, up to eight per D2 context; external provider limits are recorded, not embedded.
- API and ABI are not frozen (owner decision, 2026-12-14). Accepting a milestone means its functionality is implemented and qualified, not that its interfaces or vector offsets are permanent. Interfaces may change when architecturally justified; generated headers, SDKs and version information stay consistent; affected consumers, including those in sibling projects, are rebuilt and run against the new interfaces, coordinated with their owners; accepted functionality keeps regression coverage; historical pinned qualification sets stay intact as reproducible evidence. Agents keeps its own headers, SDKs, documentation and functional qualification consistent and documents each interface change; Agents' own consumers (its tests and adapters) are rebuilt and requalified by Agents. Downstream projects adapt and qualify their integrations in their own next iteration: Agents does not maintain downstream clients, does not carry their qualification as a follow-up, and creates no cross-project blockers. Applies until the owner explicitly freezes the API and ABI.

- Owner direction (2026-12-17): future Agent Skills support and agent persistence are functional requirements. Agents owns skill activation/authorization, while optional MCP Skills transport remains independent. Preserve `MODELS:` as the existing shared model-location contract. Evaluate `AGENTS:`, `SKILLS:` and `MCPS:` as natural native assigns; their exact contracts and the persistent agent format remain explicitly undecided. No requirement for a single store, daemon or new Express feature. [Scope and open choices](skills-and-persistence.md).

## Open hypotheses and closure criteria
| Question | Alternatives | Evidence required |
|---|---|---|
| Agent semantics | goal-oriented contract vs generic actor | meaningful advantage over direct Exec baseline |
| Core boundary | minimal operations vs richer runtime | correctness, duplication and unused-feature cost |
| Hosting | library/service/hybrid | ownership, task death, memory and latency |
| Persistence | files/documents, embedded database, journal/checkpoint or hybrid; placement and representation open | recovery, migration, concurrency, inspectability, portability, measured cost |
| Logical locations | AGENTS:, SKILLS:, MCPS:; single or multiple roots, private sources | deterministic discovery and placement, duplicate/offline roots, independent startup |
| Identity | private handles/scoped registry/persistent identity | stale references, attachment and restart |
| Concurrency | serialized/interleaved/concurrent/cooperative | race, reentrancy, deadlock and fairness tests |
| Providers | shared operational substrate vs separate contracts | typed semantics and cancellation without duplication |
| Evolution | declarative revisions vs executable extensions | evaluation, authority, migration and regression |

Record selected alternatives separately with rationale, evidence, revision and remaining limitations. Research references are not adopted dependencies.

## Vision clarification

Established direction: native agentic environment and coherent OS/agent user experience; external cooperation optional. Open hypotheses: system context boundaries, embodiment, continuous cognition, capability exposure, mixed initiative and autonomy policies. No mandatory assistant, avatar, global context or inference. Validate with agentic-seamlessness.md.

## Native perception and collective cognition hypotheses

Preliminary AROS source observations are recorded in native-environment-anatomy.md. Identity independent of hosting and optional cognitive strategies remain guiding directions. Open: sensor/actuator contracts, scoped subscriptions, federated world views, attention, shared workspaces, commitment and conflict resolution. No mandatory blackboard, BDI, tuple space or global broadcast. Close hypotheses through bounded native experiments and comparison with direct Exec mechanisms.

Preserve a small independently useful operational baseline; core expansion requires evidence of necessary shared semantics or measured native benefit. See simplicity-and-scope.md for proposed experimental gates; no ABI decision.

## Programming model hypotheses

Semantic agent anatomy does not prescribe runtime fields. Existing languages, private execution and strategy-owned cognition remain sufficient candidate paths. Compare application-driven, event-driven and hosted activation; no universal loop or new language selected. Computational proportionality and developer ergonomics require measured comparison, not claims. See the five native AOP research documents.

## Operational model refinement

Candidate distinction: operational state versus opaque strategy-owned cognitive state; lifecycle, execution, interaction and capability semantics remain logical, not ABI. E1 synthetic resource controller and direct comparison are proposed experiment choices, not adopted production architecture. See e1-experiment-protocol.md.
