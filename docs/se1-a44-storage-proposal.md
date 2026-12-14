# SE1 A4.4 — Output storage, read positions and resource management (proposal)

Status: **accepted and closed on 2026-12-14** within the qualification
scope in section 8, with all implementation decisions approved
(section 8.6). Architecture and decisions 1–6 and the section 7 contract
details were approved on 2026-12-14.
Scope: the P3 and L1 findings ([foundation audit](se1-foundation-audit.md#l1--d3-generation-bounds-are-demonstration-sized),
[Pestinha P3 follow-up](d3-pestinha-follow-up.md)), reviewed against the
current implementation, including the A4.3 typed source table, and the
read-position and retention requirements deferred from A4.3
([streaming architecture](se1-streaming-architecture-proposal.md)).
Policy: the API and ABI are not frozen ([decision register](research-decisions.md));
Agents keeps its headers, SDKs, documentation and own qualification
consistent; downstream projects adapt in their own iterations.

Evidence classes: **[source]** read from the current tree (aros-agents
`main`, inference.library v4 at `814229f`), **[measured]** from earlier
SE1 runs on hosted x86_64, **[estimate]** not measured.

## 1. Findings reviewed against the current implementation

### 1.1 D3 storage (P3, L1) **[source]**

| Item | Where | Current value | Consequence |
|---|---|---|---|
| Temporal vector width | `COG_VECTOR` inline in every `CogOperation` | 8 FP64 in, 8 out | Models wider than 8 refused (`AGENT_COG_UNSUPPORTED`): Pestinha 30 in / 55 out. Generation slots also carry the two unused arrays |
| Generation pieces per request | `COG_PIECES`, bridge tail `COG_SLOTS × COG_PIECES` | 16 | `tokens` ≤ 16; a stream can never be longer than what is retained |
| Bytes per retained piece | `COG_PIECE_BYTES` | 256, fixed per piece | Pieces are a few bytes each (" Paris" is 6); about 272 bytes reserved per token |
| Prompt | `COG_PROMPT_BYTES` | 256 | v4 accepts 4,096 |
| Fragments | `COG_FRAGMENTS` | 4 | Provenance granularity |
| Slots per bridge | `COG_SLOTS` | 2; one operation per binding, bindings ≤ slots | Concurrency fixed at build time |
| Bridges per D2 context | `context->cognition`, single pointer | 1 | One model per context |
| Retention | pieces kept from sequence 1 until `AgentCogRelease` | whole run | No consumption: storage bounds output length |
| Allocation | one `AllocVec` at open (bridge plus generation tail) | 1,592 + 8,704 bytes (generation) **[measured sizes]** | Predictable, but not configurable |

inference.library v4 constraints that A4.4 does not change **[source]**:
at most 128 tokens per generation request
(`INF_GENERATION_REQUEST_MAX_TOKENS`), prompt ≤ 4,096 bytes, one partial
of ≤ 256 bytes in flight per request, and 8 requests per session. A
generation slice that leaves a partial pending pauses its request, and
the worker resumes it only after the partial is acknowledged
(`slice_ready` returns `!partial_pending`, `context.c`; "the retained
partial slot can pause only its owner", `worker.c`). D3 already uses this to hold a piece in the fault stage
(`held_sequence`). This is native backpressure: a bounded consumer can
slow its producer without losing data.

### 1.2 Session layer after A4.3 **[source]**

- **Events.** There is one shared ring (`events`, ≤ 1,024) and a cursor per
  attachment. A slow attachment loses events (`AGENT_LOST`) and
  resynchronizes from a snapshot; it never blocks the run or other
  attachments. That policy is already correct for events.
- **Output.** `AGENT_SE_OUTPUT` reports cumulative units per operation and
  source. The layer never copies payload; observers read units from the
  provider (D3: `AgentCogRead` by sequence). The provider has no way to
  learn what has been read, so it must retain everything. This is the
  gap A4.4 closes.
- **Sources.** At most 8 typed sources per session, 24 bytes each. A
  source is where a push provider would attach; no push API exists.

### 1.3 Architectural limitations versus intentional bounds

| Architectural limitation (remove) | Intentional bound (keep, make explicit and configurable) |
|---|---|
| Stream length tied to retained storage (16 pieces) | Retention window per operation, in bytes and pieces |
| Fixed 256 bytes per piece regardless of size | Ceiling on reservation per bridge |
| Temporal width fixed at 8 for every model and slot | Ceiling on vector width; aggregate budget |
| Prompt 256 while the native limit is 4,096 | Prompt capacity chosen at open, ≤ native limit |
| `tokens` ≤ 16 | `tokens` ≤ native 128 per request (inference bound) |
| Provider cannot learn what was read, so it retains everything | Read positions per holding reader, fixed table per attachment |
| Concurrency fixed at 2 slots at build time | Slots per bridge chosen at open, with a ceiling |
| One bridge (model) per D2 context | Number of bridges bounded by the caller (see 2.7, decision) |
| — | Event ring depth, runs, operations, attachments, sources (existing ceilings) |
| — | inference.library limits (external; documented, not changed) |

## 2. Proposed architecture

### 2.1 Principles

- Reserve everything at open, from caller-chosen capacities checked
  against ceilings. Nothing is allocated on submit, pump, read or
  acknowledgement. Consumption is predictable: the reservation is
  computed, reported and refused before anything is published.
- Output is a bounded window over a cumulative stream. Positions are
  cumulative units, as in A4.3. The window's floor advances when holders
  release, so the stream length is bounded only by the native request
  limits, not by storage.
- A slow reader either slows the producer (if it is entitled to hold
  output) or loses data explicitly (if it is not). It never causes
  unbounded memory, and it never silently drops data.
- Each component owns its storage. D3 owns payload and windows; the
  session layer owns cursors and holds; neither lends pointers into
  reusable storage (copy-out, as today).

### 2.2 D3 capacities and reservation (P3 + L1)

`AgentCogOpen` gains a limits argument (API change, allowed under the
policy; `NULL` selects defaults equal to today's small profile):

```c
struct AgentCognitiveLimits {
    ULONG slots;          /* concurrent operations, 1..8 (today 2) */
    ULONG prompt_bytes;   /* generation: 1..4096 (today 256) */
    ULONG fragments;      /* 1..16 (today 4) */
    ULONG window_bytes;   /* generation: retained output bytes per operation */
    ULONG window_pieces;  /* generation: retained pieces per operation */
    ULONG vector_elements;/* temporal: ceiling for input and output width */
    ULONG budget_bytes;   /* refuse open if the reservation would exceed it */
};
```

- **Temporal (P3).** Exact per-model input and output slices per slot,
  from the validated tensor descriptors (FP64 vector, nonzero, ≤
  `vector_elements`, ceiling 4,096). Generation bridges carry no
  temporal arrays, and vice versa. This is the "reserve exact per-model
  storage at bridge open, all-tail layout" option of the P3 follow-up.
  It changes the small-model layout, which the policy allows.
- **Generation (L1).** Per slot: a prompt buffer of `prompt_bytes`, a byte
  ring of `window_bytes` holding piece payloads back to back, and an
  index ring of `window_pieces` entries (sequence, offset, length,
  token: 16 bytes). Short pieces cost their length plus 16 bytes,
  instead of 272.
- **Layout.** One allocation: bridge header, then per slot the
  operation record and its mode-specific storage. Offsets are computed
  with overflow checks before rounding or multiplying. Open refuses with
  `AGENT_INVALID` (bad shape) or `AGENT_FULL` (budget), and reports which
  bound failed through the accounting structure (`reason` extended, or a
  `failed_limit` field). It rolls back model, attachment and storage.
- **Reporting.** `AgentCogAccounting` adds `reserved_bytes` and the
  effective limits, so a caller can size before deploying.
  `AgentCogReservation(model-shape, limits, &bytes)` without opening
  is considered for predictability; decision 5 below.

Sizing formula, generation, per slot **[estimate, x86_64]**: about
`640 − (inline arrays) + prompt_bytes + window_bytes + 16 ×
window_pieces`. The default profile (prompt 256, window 1,024 bytes and 64
pieces) is about 2.3 KB per slot, against 4.9 KB today, while allowing
128-token streams. m68k figures will be measured or marked as estimates.

### 2.3 Read positions and bounded retention

Per generation operation, D3 keeps `floor` (first retained sequence),
`head` (last copied sequence) and the window. `AgentCogRead(sequence)`:

- `sequence < floor` returns `AGENT_LOST` (an existing code).
- `floor ≤ sequence ≤ head` copies, as today.
- `sequence > head` returns `AGENT_EMPTY`, as today.

New D3 operation: `AgentCogConsume(cognition, id, sequence)` releases
pieces up to `sequence` (idempotent; it never moves backwards; it is
refused beyond `head`). Its retention policy is chosen per submit
(`AgentCognitiveRequest.retention`):

- **HOLD (default).** The floor advances only through `AgentCogConsume`.
  When the window is full, D3 copies the next native partial but does
  not acknowledge it (it holds it, as `held_sequence` already does), so
  inference.library pauses only that request. Consume frees space, and
  D3 acknowledges and resumes. This gives no loss, bounded memory, and a
  slow holder that slows its own operation only.
- **WINDOW.** When the window is full the oldest pieces are discarded
  and the floor advances automatically. The producer never waits; late
  readers get `AGENT_LOST` for discarded positions. This suits
  monitoring.

A terminal operation keeps its window until `AgentCogRelease`. Its total
length is still known (`last_sequence`); only the retained range is
readable.

Temporal results are one unit (`AGENT_OUTPUT_VECTOR`). They are retained
whole until release, as today, so no window is needed.

### 2.4 Session layer: holders, cursors and slow observers

- **Holder right.** `AGENT_RIGHT_HOLD_OUTPUT` (new attachment right):
  only holders can delay a provider. The owner is always a holder. Other
  attachments are lossy readers.
- **Cursor table.** `AgentSessionLimits.cursors`, fixed per attachment
  (0..16, 0 costs nothing). A holder opens a cursor on (run, operation)
  and acknowledges positions with `AgentSessionAck(attachment, run, op,
  position)`. The layer keeps, per counted operation, the minimum
  position over its open cursors and the owner's, and passes it to the
  provider through a new optional callback in the source registration,
  `consume(data, operation, position)`. For D3 that is a thin adapter
  over `AgentCogConsume`. Sources without the
  callback keep today's behaviour: provider-owned retention.
- **Slow holders.** No timers. A holder whose cursor pins the floor
  while the window is full keeps its operation paused (HOLD). This is
  intended: the run's owner granted it the right. The owner can revoke a
  cursor (`AgentSessionDrop(attachment)` or detach); the floor is then
  recomputed and the provider resumes. A revoked cursor returns
  `AGENT_LOST` on its next read.
- **Slow lossy readers.** They read whatever is retained. Below the floor
  they get `AGENT_LOST`, and they resynchronize through
  `AgentSessionOperationAt`, which adds `floor` and `head` to
  `AgentOperationInfo`. This matches the existing event-ring policy.
- **Events.** Unchanged: the shared ring and per-attachment cursor with
  loss and resync.
- **Push providers.** A push provider would deliver into the provider's
  own window and report through the same source. Positions and holds are
  identical, so no push API is needed now.

### 2.5 Ownership, lifecycle and reclamation

| Resource | Owner | Allocated | Reclaimed |
|---|---|---|---|
| Bridge reservation (slots, prompts, windows, vectors) | D3 bridge | Once at `AgentCogOpen` | At `AgentCogClose` only |
| Window space of an operation | D3 slot | Part of the reservation | Reused on consume (HOLD), discard (WINDOW) or `AgentCogRelease` |
| Held native partial | inference.library request, lent to D3 | Native | Acknowledged when window space exists, or at finish |
| Cursor and hold table | Session | With the session (`attachments × cursors`) | Entry on ack past the end, on run release, detach or drop; table at session close |
| Source registration | Session | Fixed table (A4.3) | Remove, refused while referenced (A4.3) |
| R1 residue and pending entries | D3 table | Fixed (A4.3) | Unchanged |

Order rules: a slot is reused only after `AgentCogRelease`, unchanged.
A cursor never keeps a released operation. Release clears the cursors
on it, and readers then get `AGENT_SESSION_STALE` or `AGENT_LOST`. Session
close is refused while cursors pin a live operation, then succeeds.
Nothing is freed on the pump path.

### 2.6 Concurrency and multiple providers

- Windows are per operation; one paused (HOLD) operation never blocks
  another operation, binding or bridge. This follows from the v4 rule
  quoted in 1.1 **[source]** and is to be shown natively.
- Holds are per (source, operation), so a slow holder on one source does
  not affect another source.
- The floor computation costs O(holders) per acknowledgement, with fixed
  tables; there is no per-event allocation.

### 2.7 More than one bridge per D2 context (decision)

Today `context->cognition` is a single pointer, so one model per
context. Options:

- (a) Keep one bridge per context; multiple models use multiple
  contexts.
- (b) Make it a bounded list (`AgentAsyncLimits.cognition`, small
  ceiling), with each bridge keeping its own reservation and pump.

Recommendation: (b) only if a concrete SE2 scenario needs two models in
one session; otherwise record (a) as an intentional bound.

### 2.8 What A4.4 does not do

It does not raise inference.library limits, persist anything, change the
event ring, chain native requests to exceed 128 tokens, add a push API,
or change R1.

## 3. Alternatives considered

| Alternative | Why not preferred |
|---|---|
| Raise the constants (pieces 128, vector 64) | Costs every bridge about 35 KB per generation slot; still fixed; still no consumption |
| Allocate per request or per piece | Allocation on the submit and pump paths; less predictable pressure; fragmentation |
| Session layer copies payload into its own buffers | Duplicates memory; couples the session to payload types; A4.3 kept the session payload-free |
| Window only (no HOLD) | Silent loss for the owner under load; no backpressure even though v4 offers it |
| Unbounded hold by any attachment | Any observer could stall a run; violates attachment rights |
| Time-based eviction of slow holders | Timers in the core; nondeterministic tests; the owner can revoke instead |

## 4. Qualification criteria

Native hosted x86_64 with the `current` pair; host model under
ASan/UBSan for the session parts; mutants for each new rule.

1. **Reservation.** Exact reservation reported and matched by `AvailMem`
   (within allocator resolution) for small, default, Pestinha-shaped
   (30/55) and ceiling profiles. Every limit at, below and above its
   edge, and overflow in each multiplication, is refused without effect,
   with the failed bound reported. Open rollback is verified with fault
   injection; repeated open/close returns memory.
2. **P3.** The 30/55 model opens and runs; all 55 rates are compared with
   the direct native control; small SNN behaviour and results are
   unchanged.
3. **L1.** A 128-token generation streams through a window smaller than
   its output (for example 16 pieces) with byte parity of every piece
   against the direct native control.
4. **HOLD.** With the window full and no consume, the operation pauses:
   its native request stays running with a held partial, the peer
   operation and a pure D2 operation progress, and memory is flat.
   Consume resumes it, and the final output is complete and identical.
5. **WINDOW.** The producer never pauses; reads below the floor return
   `AGENT_LOST`; floor and head are consistent in the snapshot read.
6. **Session holders.** Two holders and one lossy reader on one
   operation: the floor equals the minimum holder position; a slow lossy
   reader loses, resynchronizes and never delays; dropping or detaching
   the slow holder resumes the operation; the run finishes; cursor
   tables are fixed and accounted.
7. **Concurrency and sources.** Two operations on two sources (text, tool
   phase), one paused and one free, are independent; mutants: floor
   above a holder's position, hold by a lossy reader, cursor kept after
   release.
8. **Lifecycle.** Release clears cursors; session and bridge close are
   refused while pinned and succeed after; memory returns to baseline
   with the warm-up rule of A4.3; no allocation on submit, pump, read,
   consume or ack (verified by `AvailMem` around those paths).
9. **Predictability.** A table of formula versus measured reservation for
   each profile; stack frames of the new paths; m68k marked as estimates.
10. **Regressions.** D1–D3, R1 fault suites, session scenarios, D4 and E5
    consumers in aros-agents rebuilt against the new headers. Downstream
    projects are not requalified by Agents.

## 5. Decisions requested

1. Adopt the reservation-at-open model with `AgentCognitiveLimits` and
   `NULL` defaults (2.2)?
2. Adopt HOLD (default) and WINDOW retention with `AgentCogConsume`
   (2.3)?
3. Adopt the holder right, fixed cursor tables and owner revocation for
   slow holders (2.4)?
4. Bridges per context: keep one (a) or a bounded list (b) (2.7)?
5. Offer a sizing query without opening, or rely on accounting after
   open?
6. Default profile: window 1,024 bytes and 64 pieces, prompt 256,
   slots 2, vector ceiling 64 (temporal reservation exact per model)?

## 6. Owner decisions (2026-12-14)

1. Reservation at open, configurable limits, checked arithmetic, explicit
   budgets, rollback on failure; no allocation on submit, pump, read or
   acknowledgement. **Approved.**
2. HOLD by default, WINDOW as the alternative, explicit consumption and
   reclamation. **Approved.**
3. Retention right, bounded reader-position tables, owner revocation; no
   automatic timeout at this stage. **Approved.**
4. One model per cognitive context. **Retained**, with the composition
   question answered in 7.6.
5. Sizing query before open and actual reservation reported after open.
   **Approved** (accuracy limits in 7.5).
6. Default profile (window 1,024 bytes and 64 pieces, prompt 256, 2 slots,
   width ceiling 64) as an initial configurable profile, validated
   against measured consumption. It is not an architectural restriction.
   **Approved.**

Qualification adjustments: no downstream project is an acceptance
dependency. The variable-dimension scenario uses an Agents-owned
synthetic model with 30 inputs and 55 outputs (Pestinha's shape as a
reference only), plus the 64 ceiling and the small control. Its results
are compared with a direct native control on the same model. Agents-owned
integration regressions (its D4 and E5 test clients) are kept;
maintaining external consumers is not. The 128-token stream through a
smaller window is the key L1 criterion. inference.library limits are
external and are not embedded into Agents' structures: Agents validates
`tokens` against its own ceiling and lets the provider refuse what it
cannot do.

## 7. Contract details

Evidence: **[source]** read in aros-agents `main` and inference.library
`814229f`; **[proposed]** contract to implement. Each proposed contract
is to be qualified.

### 7.1 HOLD with no attachment holding retention rights

- **[proposed]** HOLD always has a consumer: whoever owns the operation.
  Without a session, that is the D3 caller, which calls
  `AgentCogConsume`. With a session, the owner has an implicit position
  on every operation it started (`AgentSessionAck` with a `NULL`
  attachment, like the other owner calls). Holders' positions add
  constraints; with no holder, the floor is the owner's position alone.
- No implicit consumption. If nobody consumes, the operation fills its
  window and pauses. This is intended backpressure, never loss, and it
  is visible: a `paused` indication in the D3 result and accounting, and
  in `AgentOperationInfo`.
- A paused operation affects only itself: its D2 operation, its slot
  and its native request. It cannot deadlock the context. Cancellation
  always works (7.3). An application that does not intend to read
  progressively submits WINDOW, or sizes the window for the whole
  output.
- Revoking a holder never consumes on the owner's behalf. It removes
  that holder's constraint only.

### 7.2 A piece larger than the configured byte capacity

- **[source]** `InfGetPartial` copies a partial only when the caller's
  capacity is at least its size. Otherwise it returns `INF_INVALID` and
  the partial stays pending, unread. The maximum partial size is not in
  the public header; it is 256 bytes internally (`INF_PARTIAL_BYTES`).
- **[proposed]** A new limit, `piece_bytes` (default 256), sets the
  bridge's one staging buffer (part of the reservation) used to read a
  partial. Open refuses `window_bytes < piece_bytes`. A piece that fits
  the staging buffer therefore always fits an empty window, and "larger
  than the whole window" cannot occur after staging.
- A partial larger than `piece_bytes` cannot be read. D3 cancels the
  native request; the operation ends with `AGENT_COG_CAPACITY` (new
  code). Pieces already retained stay readable. The effect is reported
  as today for generation, and the event is counted in accounting
  (`oversize`). It is never truncated or split, because a piece is one
  native unit with its own sequence.
- **[proposed, separate]** A public maximum-partial query in
  inference.library would let open validate `piece_bytes` instead of
  relying on a default. This would be an independent inference.library
  proposal, like InfDiscardRequest, and Agents does not depend on it.

### 7.3 Cancellation, release and shutdown while paused

- **[source]** A paused native request is resumed for cancellation even
  while its partial is pending (`resume_slice(worker, true)` selects
  `cancel_requested` regardless of `slice_ready`). Native reclamation
  still requires the pending partial to be acknowledged.
- **[proposed] Cancel.** D2, session or D3 cancellation calls
  `InfCancel`. When a partial is pending and the window has room, it is
  retained; otherwise it is read into staging and acknowledged without
  retention, counted as `discarded`. Settlement then requires every
  sequence up to `last_sequence` to be either retained or discarded
  (instead of `piece_count == last_sequence`). Outcome: cancelled; known
  output stays readable.
- **Release.** Unchanged: `AgentCogRelease` returns `AGENT_BUSY` until the
  operation is settled, and D2 release until quiescent. A paused
  operation must be cancelled (or consumed) first. Release reclaims the
  window and clears every reader position on the operation.
- **Revocation.** Dropping or detaching a holder recomputes the floor and
  may resume the producer. It never cancels.
- **Shutdown.** Session close is refused while operations are held, as
  today. `AgentCogClose` is refused while operations are live (R1), and
  D2 context close while a bridge is attached. The shutdown order is:
  cancel, pump to settlement, release, close. Abandonment keeps the
  existing native-close quiescence path. Pausing adds no new shutdown
  state; it is a running operation that cancellation resumes.

### 7.4 Byte and piece limits, reuse and fragmentation

- **[proposed]** Each slot has a byte ring of `window_bytes` and an index
  ring of `window_pieces` entries (sequence, offset, length, token). A
  piece is admitted only when both a free index entry and its length in
  free bytes exist; whichever limit is reached first pauses (HOLD) or
  discards (WINDOW). Short pieces are limited by the piece count, long
  ones by bytes.
- The byte ring stores a piece across the wrap in two segments. Readers
  never see this because reads copy out. Capacity is therefore exactly
  `window_bytes`, and there is no wrap gap.
- Release is FIFO only: the floor moves in sequence order, freeing
  index entries and bytes together. With in-order release and wrapped
  storage there is no fragmentation by construction: free space is
  always one contiguous logical range. Zero-length pieces use an index
  entry only.
- Storage belongs to the slot and is reused across operations after
  `AgentCogRelease`, which resets the rings. Nothing returns to the
  system before `AgentCogClose`.

### 7.5 Accuracy of the sizing query

- **[source]** Generation storage does not depend on the model. Temporal
  storage depends on the input and output widths, which D3 learns only
  after loading the model (`InfGetTensorInfo` after open).
- **[proposed]** `AgentCogSize(const struct AgentCognitiveShape *shape,
  const struct AgentCognitiveLimits *limits, ULONG *bytes)` takes the mode
  and, for temporal models, the widths. It returns exactly the bytes that
  `AgentCogOpen` will request for Agents' own reservation. Open uses the
  same function, so the query and the post-open report are equal by
  construction, and a test checks this. Allocator overhead (the
  `AllocVec` header and rounding) is excluded and stated.
- It does not account for inference.library's own memory (model
  weights, native context, KV cache, worker stack). That belongs to
  another component, which exposes no sizing query. The post-open
  report separates Agents' reservation from what the native open
  consumed (measured around open, informational).
- For a temporal model whose widths the application does not know, the
  query can't be exact. Agents does not parse model formats. After a
  failed or exploratory open, accounting reports the widths found, so
  an application can size once and reuse the profile.

### 7.6 Several cognitive contexts in one agent or session

- **[source]** Today one bridge attaches per D2 context
  (`agent_async_attach_cognition` returns `AGENT_BUSY` for a second), and
  a session is opened over one D2 context. So two models cannot feed the
  same session today. That is a real constraint, not only a decision.
- **[proposed]** Keep one model per cognitive context (bridge). Let a D2
  context host a bounded number of bridges: a new `cognitive` field in
  `AgentAsyncLimits`, ceiling 8, with 0 or the default meaning 1
  (today's behaviour). The pump and signal iterate over attached
  bridges, so each keeps its own reservation, windows, accounting and R1
  state, and one bridge's disable does not affect another. Bindings tie
  agent members to a bridge, so one agent member can bind to several
  bridges (one binding each). Each bridge registers its own typed
  sources, so a session run can combine generation from one model with
  temporal results from another. That makes multi-model and multimodal
  runs a composition of bridges, not a wider bridge.
- This is small (a list instead of one pointer, iteration in pump and
  signal, close refused while any bridge is attached) and is proposed
  inside A4.4. Qualification: two bridges (generation and temporal) on
  one D2 context and one session, independent pause and cancellation, a
  disable of one with the other unaffected, and the ceiling refused at
  its edge.

## 8. Implementation and qualification (2026-12-14)

Evidence classes as above, plus **[measured]** for the runs below (pair
`2026-12-12-37ec9a91d0-image`, inference.library v4 production bound
read-only, SmolLM2 Q4_K_M GGUF and the E2 synthetic LIF bound, overlay
guests). Raw logs and provenance:
[`AI_context/evidence/se1/a44/`](../AI_context/evidence/se1/a44/).

### 8.1 Interface changes (agents.library 2.1, 3.2, 4.2)

The API and ABI are not frozen; these changes are documented here and in
the headers, and every Agents-owned consumer was rebuilt.

| Change | Where |
|---|---|
| `AgentCogSize(shape, limits, &bytes)` (offset 33) and `AgentCogConsume(cognition, id, sequence)` (offset 34) appended to the D3 table; MCP vectors move from 33–38 to 35–40 | `src/cognitive-vectors.inc` |
| `struct AgentCognitiveLimits` (slots, prompt, fragments, window bytes and pieces, piece bytes, vector elements, budget, flags), passed by `AgentCognitiveModel.limits` (NULL: defaults); `struct AgentCognitiveShape`; `AGENT_COG_CAPACITY`; `AGENT_COG_FLAG_CAPACITY`; `AGENT_COG_READ_BYTES` | `agents_cognitive.h` |
| `AgentCognitiveRequest.retention` (`AGENT_COG_HOLD`, default, or `AGENT_COG_WINDOW`); `tokens` has no Agents ceiling (the provider's applies) | `agents_cognitive.h` |
| `AgentCognitiveResult`: origins become caller storage (`origins`, `origin_capacity`, `origin_count`); new `first_sequence`, `discarded`, `evicted`, `paused` | `agents_cognitive.h` |
| `AgentCognitiveAccounting`: `reserved`, `native` (informational), widths, `oversize`, `discarded`, `evicted`, `paused`, effective `limits` | `agents_cognitive.h` |
| `AgentAsyncLimits.cognitive` (0 means 1, at most 8; must be 0 without D3). A cognitive open beyond the limit returns `AGENT_FULL` (was `AGENT_BUSY` for a second bridge). Close returns `AGENT_BUSY` while any is attached | `agents_async.h` (v2 is now 2.1) |
| Session: `AgentSessionLimits.cursors` (0–16), `AGENT_RIGHT_HOLD_OUTPUT`, `AgentSessionSourceConsumer`, `AgentSessionHold`/`Unhold`, `AgentSessionAck`, `AgentSessionRevoke`; `AgentOperationInfo.released` and `holders` | `agents_session.h` (layer on public vectors) |

Internal: one reservation per cognitive context, carved into the bridge,
per-slot storage (prompt, origins, piece index and circular window for
generation; input and result vectors for temporal), the operation table
and one staging buffer. `src/cognitive_window.h` replaces
`src/cognitive_piece.h`. The fault-stage first-piece hold used by
`held-gen` is now selected explicitly by binding flag 10 instead of
applying implicitly to the first binding.

### 8.2 Refinement of 7.2 found during implementation

- **[source]** Since `InfGetPartial` refuses a capacity smaller than the
  pending partial and only an acknowledgement clears it, a staging buffer
  of `piece_bytes` cannot read, and so cannot acknowledge, a partial
  between `piece_bytes` and the provider's maximum. With a small
  `piece_bytes` the request would stay paused until close.
- **[implemented]** The staging buffer is `max(piece_bytes,
  AGENT_COG_READ_BYTES)`, with `AGENT_COG_READ_BYTES` = 256 taken from
  the provider's source (`INF_PARTIAL_BYTES`, internal, not a public
  contract). A piece above `piece_bytes` but within the staging buffer is
  read, acknowledged and discarded: the operation is cancelled with
  `AGENT_COG_FLAG_CAPACITY`, `oversize` and `discarded` count it, and
  earlier pieces stay readable. Nothing is truncated. A piece above the
  staging buffer is unreadable: the operation is cancelled and the
  native request stays retained until close, which R1's busy-close
  disable contains. That path is defensive: it cannot be reached with v4
  and is not tested.
- `piece_bytes` 0 means 256, or `window_bytes` when that is smaller, so a
  small window is valid without setting it.

### 8.3 Results

| Criterion | Result |
|---|---|
| Window unit and fuzz (`d3store ring`) | wraparound copy, byte and piece limits, FIFO reuse; 200,000 seeded operations against a reference model, 11,258 wrapped writes, 65,576 byte-bound and 2,639 piece-bound refusals **[measured]** |
| Profile validation and sizing (`d3store limits`) | every ceiling accepted at its edge and refused above; `piece_bytes > window_bytes` refused; budget one byte short returns `AGENT_COG_CAPACITY` with the size; temporal widths 0 and above `vector_elements` refused; temporal size difference equals the formula |
| 128-token stream through a 16-piece HOLD window | 128 tokens, 700 bytes, token and byte parity with a direct inference.library control; 7 pauses, retained at most 16 pieces and 95 bytes **[measured]** |
| WINDOW retention, 8 pieces | producer never paused; 120 evicted, reads below the floor return `AGENT_LOST`, newest 8 identical to the control |
| Wraparound under each limit (48 tokens) | byte-bound (32 bytes, 64 pieces): 8 pauses, at most 31 bytes; piece-bound (1,024 bytes, 3 pieces): 15 pauses, at most 3 pieces; parity |
| Oversize piece (`piece_bytes` 4) | first piece of 6 bytes: operation cancelled with the capacity flag, `discarded` 1, `oversize` 1, nothing stored or truncated |
| Cancel while a HOLD window is full (4 pieces) | peer binding completed while paused; caller buffer smaller than a piece refused; cancellation: `last_sequence` 5, 4 readable with parity, `discarded` 1, D2 outcome cancelled after quiescence, `paused` back to 0 |
| Reservation and sizing | `accounting.reserved` equals `AgentCogSize` for every profile and width tested. Default generation profile: 5,576 bytes (2 slots × 2,112 + 1,352); measured free-memory difference between two profiles 154,112 against 153,728 computed; the 384-byte excess equals the allocator's size-class rounding of both blocks (AROS `rom/kernel/tlsf.c`, 32 classes per power of two; an earlier run measured 154,128), excluded by definition; a budget refusal happens before loading and moves no memory |
| Rollback (fault stage) | failed reservation: 0 bytes; failure after every resource existed: 224 bytes, equal to a successful open and close (one inference-context worker process); a second language model is refused `AGENT_BUSY` by the provider without effect; ceiling `AGENT_FULL` |
| Variable widths (`d3store wide`, Agents-owned synthetic LIF) | 30×55, 64×64 (default ceiling) and 65×65 (refused by default, accepted with `vector_elements` 65): rates byte-identical to a direct native control after three advances; reservation equals the sizing query (2,456, 3,144 and 3,176 bytes) |
| Two models in one session (`se1multi`) | generation (HOLD, 4 pieces) paused while the temporal context completed three operations and a WINDOW generation on the same context finished; a holder bounded release, revocation resumed it, owner acknowledgements finished it with parity; cancelling generation left the temporal operation in the same run to finish; generation closed while temporal kept working |
| Fault containment, two contexts (`se1multi fault`) | R1 table exhaustion disabled the generation context (one transition); the temporal context stayed normal and kept finishing work |
| Memory, two contexts | after both close, free memory returns to the warmed baseline less exactly the control cycle's residual (464 bytes stage, 448 fault stage; two inference-context worker processes); Agents reservation 6,128 bytes (stage; 7,376 fault stage, which adds fault structures) |
| Stack | `agent_cognitive_pump` frame 432 → 208 bytes (staging moved into the reservation); `AgentCogOpen` 416, `AgentCogRead` 48, `AgentCogConsume` 64, session `advance` 48, `AgentSessionAck` 80 |
| Regressions | 34 native runs pass: v2 D1 production/fault, D2 production/fault/oracles/consolidation/stall/module, session; v3 the A4.4 suites, D3 integrated-absent/generation/adaptive/held-gen/no-language/probe/absent, R1 temporal and generation, session streaming, session with and without inference.library, R1 probe; v4 D4 `asynctest` and `d4test` with the pinned MCP (servers: peer accepted 2 done 2; stall accepted 10 done 7 cancelled 3, `test_sleep` runs 3, as accepted), D1/D2/D3 without mcp.library, R1 suites and D3 generation |
| Host model | `check-session-host.sh` (ASan/UBSan) including a retention scenario; six new mutants rejected; D1 and D2 host checks pass |

### 8.4 Observations

- **[source, measured]** inference.library v4 loads one language model
  at a time (`src/language/llama.cpp`, `inf_llama_load` returns
  `INF_BUSY`). Two generation contexts with different language models
  cannot be open at once on v4; Agents reports it as `AGENT_BUSY` and
  does not embed the limit. Two models of different modalities (GGUF and
  LIF) qualify.
- **[source]** Each binding is a D2 member with one operation credit, so
  a binding holds at most one unreleased operation; applications use
  more bindings (`slots`) for concurrency.
- **[measured]** 224 bytes per open/close cycle of a cognitive context
  match the established residual per exited process: inference.library
  starts a worker process per context (`src/async/worker.c`). Not an
  Agents allocation.

### 8.5 Not done

- No model discovery or routing, persistence, new inference.library
  capability or multimodal orchestration; inference.library limits
  unchanged.
- The unreadable path (piece above the staging buffer) is not reachable
  with v4 and untested.
- 32-bit, big-endian, m68k, constrained hardware and SMP remain open.
- Downstream consumers (aros-inference E5, Pestinha) were not rebuilt or
  run; they adapt in their own cycles.

### 8.6 Acceptance (2026-12-14)

The owner accepted A4.4, and with it SE1, within the scope above, and
approved every implementation decision in the report:

- read (staging) buffer `max(piece_bytes, AGENT_COG_READ_BYTES)`, with
  the unreadable path contained by R1 (section 8.2);
- the fault-stage first-piece hold selected by binding flag 10;
- agents.library 2.1, 3.2 and 4.2 with the interface changes in
  section 8.1, including `AGENT_FULL` beyond the cognitive-context limit.

Accepted qualification results are those in section 8.3; evidence and
provenance are preserved in
[`AI_context/evidence/se1/a44/`](../AI_context/evidence/se1/a44/).
External constraints, recorded and not embedded in Agents: one language
model at a time in inference.library v4; a 224-byte residual per
inference-context worker process; AROS TLSF size-class rounding outside
the exact reservation. Remaining limitations: those in section 8.5.
Downstream consumers adapt in their own cycles; no acceptance dependency.
