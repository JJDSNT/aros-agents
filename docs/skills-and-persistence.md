# Agent Skills, persistence and native logical locations

Owner direction, 2026-12-17. Supporting Agent Skills and agent persistence is
a future functional requirement, beyond the currently approved native KITTY
Express scope. This is not an implementation authorization, a public ABI, a
storage-format decision, a mandatory daemon or a fixed directory layout.
Keep R4 and the existing Sapience SE5 persistence/proactivity workstream;
do not create a new delivery number.

## Agent Skills

Use the open [Agent Skills specification](https://agentskills.io/specification)
as the interoperability reference: a skill package contains a root
`SKILL.md` (YAML metadata and Markdown instructions), with optional supporting
files. Pin the spec revision and reference implementations before implementation.

The Agents side owns discovery, validation, selection, revision/provenance,
on-demand loading of instructions and references, application/agent scope,
authorization and lifecycle. Skills may describe compositions of native
capabilities, tools or remote services, without requiring MCP or a model
provider for the base runtime. A skill's metadata never grants permissions.
Script execution is optional and separately authorized; no implicit arbitrary
native commands or mandatory language runtime.

Optional remote distribution uses the
[MCP Skills extension](https://skills.extensions.modelcontextprotocol.io/specification/beta/skills)
(SEP-2640, specification Beta). The protocol binding belongs to aros-mcp
([ISSUE-0034](https://github.com/JJDSNT/aros-mcp/blob/main/AI_context/issues/ISSUE-0034.md));
the Agents host owns activation, trust and execution. Preserve origin-specific
resource reads, integrity verification, explicit per-skill consent for local
execution, and separation of remote cached skills from trusted local discovery.
The two projects remain independently buildable and usable. Code Mode
([MCP research](https://github.com/JJDSNT/aros-mcp/blob/main/AI_context/issues/ISSUE-0035.md))
is a separate optional tool-composition pattern, not a prerequisite for Skills.

## Persistence: semantics before representation

Agents must eventually support persistent logical identity and recoverable
agent definitions/state independently of an individual UI or process lifetime.
Reuse [agent identity](agent-identity.md), [state model](agent-state-model.md),
[hosting](hosting.md) and [durable execution](durable-execution.md).
Separate the following logical concerns (not prescribed files or tables):

- Definition, identity and revision: behavior, objectives, capability and
  skill references, configuration and activation policy.
- Durable state as appropriate to the agent: authorized goals, preferences,
  memory or session history, and strategy-owned state subject to privacy and
  retention policy; not every agent needs every category.
- Operational records: scheduled work, activation generations, resumable
  checkpoints where appropriate, and intent/outcome/reconciliation records.
  No automatic replay of uncertain external effects.
- Ephemeral live state: handles, task pointers, provider connections,
  allocations and other runtime objects are not persisted as native memory
  images. Reacquire resources and revalidate permissions on activation.

**The persistence representation is deliberately undecided.** Compare
directory/file-based definitions and state, structured document encodings,
embedded databases, journals/checkpoints and hybrid approaches against
inspectability, version migration, transaction/recovery semantics,
concurrency, portability, size, I/O and native AROS evidence. Nothing in
this record selects JSON, YAML, SQLite, IFF, a database schema, a
serialization format, one store per agent, or a global catalog. The YAML
frontmatter of interoperable Skills does not imply the same format for agents.

A private embedded application may own its state or remain fully transient.
Optional agentsd may later manage persistent identities, activation,
scheduling and recovery; it is not mandatory and must not own application
state without an explicit contract. Persistent identity is distinct from
resident execution.

## Native assigns (candidate locations)

The owner identified AROS assigns as a natural platform convention. Assigns
are logical names, not physical paths, formats, an access-control mechanism
or a service dependency. `MODELS:` is the previously accepted shared
Passarela/Inference contract; the other names are candidates for coordination,
not frozen public contracts or installation requirements.

| Assign | Proposed purpose | Ownership / status |
|---|---|---|
| `MODELS:` | Model packages and model discovery, by reference rather than duplicating model files | Existing [Passarela](https://github.com/JJDSNT/aros-modelhub) / Inference contract; preserve it |
| `AGENTS:` | Discoverable agent definitions and, subject to design, managed durable state or references to it | Preferred candidate; Agents owns semantics; mutable-state placement remains open |
| `SKILLS:` | Installed/shared local Agent Skills packages | Candidate; Agents owns discovery and activation; per-agent/project/private sources remain possible |
| `MCPS:` | Installed MCP server descriptors, connection profiles or provider references | Candidate for coordination with aros-mcp; exact scope, spelling and ownership of configuration remain open; not a store for live endpoints, tokens or secrets by default |

Compare one or several physical roots behind each assign, using the existing
`MODELS:` multiassign model as a reference rather than assuming identical
semantics. Define deterministic discovery, duplicate identity handling,
read-only versus writable roots, explicit placement of writes, private
and application-specific sources, missing/offline roots, and migration.
Do not silently create assigns, scan arbitrary volumes, choose the first
writable root implicitly, embed physical paths in the ABI or duplicate
credentials/models. A missing candidate assign must not break the minimal
embedded runtime. Keep installed definitions/packages distinct from
user-specific mutable state and secrets; actual storage roots and configuration
layout must be selected after review. Coordinate naming and ownership with
Sapience and MCP before finalizing the new cross-project contracts.

## Qualification before selecting contracts

- Local Skills: valid/invalid packages, duplicate resolution, bounded discovery
  and progressive access, absent roots, scope and denial controls; optional
  remote Skills interoperability and a no-MCP control.
- Persistence: activate/attach/detach, restart and recover, version migration,
  power-loss/interrupted writes, corruption, storage exhaustion, read-only
  and offline roots, concurrent access, stale generation rejection, no
  authority elevation or blind replay of uncertain effects.
- Compare formats and native storage mechanisms with measured footprint,
  latency and lifecycle behavior. Validate endian-independent persistent
  bytes, explicit encoding/versioning, and hosted x86_64 versus big-endian
  m68k results separately under the shared aros-sdk portability policy.
- Preserve independent deterministic/cognitive operation, no-daemon/no-MCP
  controls and the accepted SE1/D1–D4 evidence. Do not expand the current
  KITTY native delivery gate without owner approval.

No implementation or qualification is claimed by this planning record.
