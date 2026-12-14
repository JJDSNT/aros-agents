# SE1 streaming architecture — evaluation of output reporting (proposal)

Status: S2 approved by the owner on 2026-12-14 for implementation within
A4.3, and implemented the same day ([A4.3 record](se1-proposal.md#streamed-output-in-the-session-layer)).
Owner directions: native, extensible output kinds not tied to AG-UI and
not exhaustive; room for push-based providers without freezing a push API;
observer read positions and bounded retention belong to A4.4 but shape the
contracts now; memory measured on the qualified architecture, m68k figures
kept as estimates; AG-UI interleaving stays an SE2 research item.
Implementation differences from section 4: no push entry is reserved in
the header (only the source table as attachment point); the run-level
output sum was replaced by a per-operation snapshot read
(`AgentSessionOperationAt`); a source cannot be removed while a retained
run refers to it. Measured x86_64 costs: operation slot 20 bytes, source
entry 24 bytes (requested size), below `AvailMem` resolution at the test
limits and ceilings.
Requested after the A4.3 review ([ISSUE-0001](../AI_context/issues/ISSUE-0001.md)).
It evaluates the A4.3 design (one output counter per session) against
alternatives. Memory efficiency matters, but it must not restrict the
Agents roadmap (D4, SE2, later providers).

## 1. The A4.3 design (S0)

- One `AgentSessionCounter` per session (`AgentSessionSetCounter`);
  `AgentSessionTrackOutput(session, run, operation)` marks an operation
  as counted; `AgentSessionPump` calls the counter on the owner task and
  emits `AGENT_SE_OUTPUT {detail: D2 id, value: cumulative units}` when the
  count rises, before the operation's final event.
- Per operation slot: `output` (4 bytes) and a `counted` byte; per session:
  two pointers. Slot size 20 bytes (16 before A4.3) on x86_64 and m68k.
- Observed: D3 generation streamed with parity; ordering held; memory
  returned exactly.

D2 operation ids are never reused within a context (monotonic counter,
exhaustion refused: `src/async.c` lines 287 and 308), so an id identifies
an operation reliably.

## 2. Requirements

| # | Requirement | Source |
|---|---|---|
| Q1 | Several operations of one run, or of several runs, streaming at the same time | SE1 contracts, SE2 |
| Q2 | Heterogeneous providers in one session: D3 generation, D3 temporal, D4 tool calls, native capabilities, future providers | D3, D4, roadmap |
| Q3 | Typed output: text pieces, tool-call arguments, tool results, progress, state | AG-UI mapping ([SE2 pin](se2-protocol-pin.md)) |
| Q4 | Incremental payloads without copying into the session; payload bounds owned by the provider | L1/P3, constrained hardware |
| Q5 | Output precedes the operation's final event and the run's finish | AG-UI ordering |
| Q6 | Non-blocking on the owner task; bounded work per pump | Exec model |
| Q7 | Memory proportional to use; small cost when unused | Computational proportionality, m68k |
| Q8 | Protocol independence: native semantic types, no AG-UI names or JSON in the layer | A3 decision |
| Q9 | Retention: a provider with a bounded buffer must not discard data observers have not read | L1/P3 (A4.4), long generations |

## 3. Alternatives

| | Design | Q1 | Q2 | Q3 | Q4 | Q5 | Q6 | Q7 per slot | Q9 |
|---|---|---|---|---|---|---|---|---|---|
| S0 | Session-wide pull counter, count only (A4.3) | Yes, by id | Only through an application dispatch table; counter fixed while any counted operation runs | No: the event does not say what a unit is | By reference | Yes (read before quiescence) | Contract only | +4 B | No |
| S1 | Per-operation pull counter (first A4.3 design) | Yes | Yes | No | By reference | Yes | Contract only | +24 B (98 KB at ceilings) | No |
| S2 | **Small source table + per-operation source index + typed classes (pull)** | Yes | Yes: register a source per provider kind, at any time while table slots are free | Yes: class carried in the event | By reference | Yes | Contract only | +4 B (index fits existing padding: 0 B more than S0) | Hook available (below) |
| S3 | Push: application or adapter calls `AgentSessionOutput(run, op, class, value)` | Yes | Yes | Yes | By reference | Only if the application pushes before pumping the session; late pushes refused (`AGENT_TOO_LATE`), tail lost visibly | Yes by construction | +4 B | Application's duty |
| S4 | Payload copied into the session ring or a session arena | Yes | Yes | Yes | **No**: copies; variable-size events | Yes | Yes | Large (arena per session) | Session owns retention |
| S5 | Providers integrated into the layer (session calls D3/D4 vectors) | Yes | Fixed set | Yes | By reference | Yes | Yes | Small | Possible |

Notes:

- S5 couples the layer to v3/v4 vectors and to provider ABIs; it breaks
  the D2-only, optional-component decision. Rejected for the core; it
  remains possible as optional adapters outside the layer.
- S4 is the only design that serves providers whose data cannot be read
  again later; none exists today (D3 retains its pieces until release).
  Rejected as the default for memory reasons; possible later as an
  optional bounded arena.
- S3 suits facts the application learns at a moment (a tool result
  arriving), but its ordering guarantee depends on call order in every
  application; S0–S2 enforce it in the layer.

## 4. Recommendation: S2, with a reserved push entry

**Shape** (to be reviewed; names indicative):

- `AgentSessionLimits.sources` (new limit, 1–8). `AgentSessionAddSource
  (session, class, counter, data, &source)`; a source is removed only when
  no counted operation using it is live.
- `AgentSessionTrackOutput(session, run, operation, source)`: the
  operation stores a 1-byte source index (fits the existing padding).
- `AGENT_SE_OUTPUT`: `detail` = D2 id, `value` = cumulative units,
  `flags` = class. Classes are native: `TEXT_BYTES` (D3 generation
  pieces), `VECTOR` (D3 temporal result), `TOOL_PHASE` (0 none, 1 request
  with arguments available, 2 result available), `PROGRESS`, reserved
  values for later. Units are defined per class. The event struct does not
  change.
- Payload by reference: the observer reads units `(previous, value]`
  from the provider (D3: `AgentCogRead` per piece). The layer never copies
  payload bytes.
- Counters stay pull-based, called once per counted operation per pump
  (bounded by runs × operations), and must be O(1) reads of provider state
  without waiting or I/O. The layer cannot enforce this; it is the
  documented contract, and the session's busy state prevents re-entry.
- Reserved: a push entry with the same validation (S3) for facts that
  have no readable state, added only when a real provider needs it (D4 if
  its state cannot be polled cheaply).

**Retention hook (Q9).** By-reference payloads are safe while providers
keep every unit until the operation is released, which D3 does today (16
pieces). A bounded provider ring (A4.4, P3 + L1) needs a low-water mark:
the layer can expose, per counted operation, the minimum unit every live
attachment has consumed (attachments already track cursors). The provider
then acknowledges up to that mark. This belongs to A4.4 and is not in
scope here; S2 does not prevent it, whereas S0 has no per-source identity
to hang it on.

**AG-UI mapping (SE2, outside the layer).**

| Class | AG-UI 1.0 events |
|---|---|
| `TEXT_BYTES` | `TEXT_MESSAGE_START` at the first output of an operation; one `TEXT_MESSAGE_CONTENT` per new range (the adapter holds a split UTF-8 tail); `TEXT_MESSAGE_END` at the operation's final event; message id derived from the D2 id |
| `TOOL_PHASE` | Phase 1: `TOOL_CALL_START`, `TOOL_CALL_ARGS`, `TOOL_CALL_END`; phase 2: `TOOL_CALL_RESULT`; a request event grants no execution |
| `PROGRESS`, `VECTOR` | Not mapped at the SE2 gate (`CUSTOM` later) |

To verify before SE2: whether AG-UI 1.0 allows text messages and tool
calls of different ids to interleave within one run (the pinned schema and
conformance streams). If it does not, the adapter serializes per run; the
native layer does not change.

**Memory.**

| Item | S0 (A4.3) | S2 |
|---|---|---|
| Per operation slot | 20 B | 20 B (index in padding) |
| Per session | 2 pointers | `sources` × (counter, data, class): 24 B each on x86_64 (with padding), 12 B on m68k |
| Test limits / ceilings (x86_64) | 4,960 / 204,896 B | +24 per source on x86_64 (estimate, not measured) |

## 5. Restrictions compared

| Restriction | S0 | S2 |
|---|---|---|
| Application must map ids to providers | Yes | No |
| Provider kinds must all be known before streaming starts | Yes | No (while table slots remain) |
| Observer must learn separately what a unit is | Yes | No (class in event) |
| Monotonic counts only (no retraction, no out-of-order parts) | Yes | Yes; a correction or retraction class would be an extension |
| Counter may not block | Contract | Contract |
| Payload must remain readable from the provider until read | Implicit | Explicit, with the A4.4 hook |

Remaining restriction of S2: monotonic cumulative units. A provider that
retracts or revises output (for example, a corrected transcription) needs
a later class with its own semantics; nothing in S2 prevents adding one.

## 6. Decisions for the owner

1. Replace S0 with S2 before A4.3 acceptance, or accept A4.3 with S0 and
   schedule S2 with D4?
2. Initial class set: `TEXT_BYTES`, `VECTOR`, `TOOL_PHASE`, `PROGRESS`?
3. Reserve the push entry (S3) now in the header, or add it with the first
   provider that needs it?
4. Place the retention low-water mark (Q9) in A4.4 (P3 + L1)?
