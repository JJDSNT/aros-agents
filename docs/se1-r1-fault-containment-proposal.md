# SE1 R1 — Fault containment and recovery for cognitive completions (proposal)

Status: R-2 with the R-3 fallback, the accounting vector and the fault
plan are implemented and qualified on the fault stage (2026-12-14,
[section 9](#9-implementation-2026-12-14)); R-2a stays a documented
temporary limitation; the cross-component discard is a separate
[proposal for aros-inference](se1-inf-discard-request-proposal.md).
Sections 1–8 are the proposal as reviewed.
Owner direction (2026-12-14): R-2 favoured with R-3 as fallback when
quarantine is exhausted, subject to the clarifications in section 8; an
appended diagnostic accounting vector preferred; fault qualification starts
with fault-stage wrappers (an inference.library fault build only if they
cannot exercise the ownership and lifecycle guarantees); a cross-component
solution with aros-inference to be evaluated rather than accepting an
unrecoverable context, R-2a being at most a documented temporary
limitation.
Requested after the A4.3 review ([ISSUE-0001](../AI_context/issues/ISSUE-0001.md)).
Scope: what D3 (`src/cognition.c`) does when inference.library v4
(`814229f`) delivers a completion record that does not fit the contract,
how to test it by injection, and how an affected operation and the
cognitive context reach a safe terminal state.

Evidence classes are marked: **[observed]** (native run), **[source]**
(derived from reading the pinned source), **[untested]** (assumption).

## 1. Baseline

- **[observed]** A direct v4 client saw one terminal record per admitted
  request in every sequence it tried; a record for a handle the caller no
  longer holds appears only after release-before-retrieval; while a
  record is unacknowledged, `InfCloseContext` returns `INF_BUSY`;
  acknowledging it reclaims the slot ([probe log](../AI_context/evidence/se1/a43/r1/se1r1probe.log)).
- **[source]** inference.library keys every request by `{slot,
  generation}`. `InfGetCompletion` dequeues the slot's single envelope and
  sets `borrowed`; `InfAckCompletion` acts only on an entry with that exact
  key and `borrowed` set; a slot is reclaimed only after both acknowledge
  and `InfReleaseRequest`. When the terminal phase is visible to
  `InfPollRequest`, its envelope has already been posted (both happen
  under the worker gate).
- **[source]** On owner-task exit the v4 worker abandons the context:
  reclaims all records, including unacknowledged ones, and reaps the
  task's model and session handles (E3 documentation). There is no vector
  to abandon a context while its owner lives.
- **[source]** D3 releases a native handle only after its terminal record
  was consumed and acknowledged; the completion queue is drained inside
  the library and the inference context is private to D3, so neither the
  application nor the session layer can observe or repair a record.
  Any containment changes `cognition.c` and produces a new v3 binary.
- **[source]** Today an unexpected record is dequeued, never acknowledged,
  and the pump returns `AGENT_FAILED_UNKNOWN_EFFECT` once, without saying
  what happened. Consequences are in the
  [A4.3 record](se1-proposal.md#r1-what-inferencelibrary-v4-delivers-and-the-d3-handling).

## 2. Fault model

| Id | Condition | How it could arise |
|---|---|---|
| F1 | Record whose id matches no D3 operation; handle not live | Released before retrieval (only reachable by misuse); stale generation |
| F2 | Record whose id matches no D3 operation; handle live | D3 lost the mapping (corruption, a future bug) |
| F3 | Duplicate: record for an operation that already holds its terminal record | Envelope posted twice |
| F4 | Non-terminal record (`phase` queued or running) | Contract breach |
| F5 | Misattributed: record carries operation Y's id while Y's poll is not terminal | Key corruption |
| F6 | Late: record after D2 already reported cancel, or after the D2 outcome was released early | Supported today; must stay correct |
| F7 | Out of order: two slots finish in reverse order; terminal before the last partial; a record left in the queue when the pump returned early | Supported today; must stay correct |
| F8 | Lost: an operation's poll is terminal but no record is ever delivered | Envelope dropped, or consumed as F2/F5 |

F6 and F7 are legitimate orderings; they are regression cases for any change.

## 3. Injection

| Option | What | For | Against |
|---|---|---|---|
| I-a (recommended) | Test-only wrappers in the existing fault stage (`AGENTS_TEST_ALLOCATOR`): `InfGetCompletion`, `InfPollRequest` and `InfAckCompletion` go through a scripted table set by the fault client; it can hold, drop, duplicate, reorder, rewrite the key or phase of real records, or fabricate one | Deterministic; owned by aros-agents; same source as production; covers F1–F8 | Simulates inference misbehaviour; real records are mutated, not produced by a faulty library |
| I-b | A fault build of inference.library in the sibling project, as for the existing allocation-fault build | Real library state behind every record | Sibling change and approval; fewer cases are reachable |
| I-c | Direct client against the real library (done for release-before-retrieval) | Real behaviour of the reachable case | Cannot make D3 see it |

Recommendation: I-a for the matrix, I-c kept as the real-library control,
I-b only if the owner wants inference-side evidence.

## 4. Recovery designs

### R-0 — status quo
No change. Unbounded effect: the cognitive component cannot be closed in
the process; a live operation never quiesces; the session run and session
cannot be released. Not acceptable for long-lived sessions.

### R-1 — acknowledge and count every unmatched record
Rejected. Safe for F1 only. For F3 and F4 an acknowledgement could reply
an envelope whose request D3 still treats as live; it recovers nothing
for F5 or F8.

### R-2 — classify by key and poll, bounded quarantine, poll-based recovery (recommended)

Every record is classified before any action. Acknowledgement happens
only when the exact key is proven to belong to no live D3 operation, or
to the operation being finished.

| Case | Classification | Acknowledgement | Ownership and quarantine | Effect reported | Context close |
|---|---|---|---|---|---|
| Normal | Key matches a native operation without a record, phase terminal | In `drain_terminal`, as today | Unchanged | From terminal status, as today | Unaffected |
| F1 | No operation has the key; `InfPollRequest` = invalid | Acknowledge the key (only an entry with that exact key and `borrowed` can be replied) | Nothing D3 owns; count `stray` | None (no D3 operation) | Unblocked by the acknowledgement |
| F2 | No operation has the key; poll valid | If poll is terminal: acknowledge and release; otherwise quarantine the key until poll is terminal | D3 owns every request in its private context, so it may release it, but no D3 storage refers to it; count `orphan` | Unknown, counted (no D3 operation to carry it) | Unblocked once released |
| F3 | Key matches an operation that already holds its record | Never | Drop; count `duplicate` | Unchanged | Unaffected |
| F4 | Key matches an operation; phase not terminal | Never at this point | Operation enters *verify*: each pump polls it; continues normally when the genuine record arrives, or by F8 handling | From the eventual terminal status | Unaffected |
| F5 | Key matches operation Y; poll of Y is not terminal | Never | Treated as F4 for Y; the real owner of the record is recovered by F8 | From Y's eventual status | Unaffected |
| F6, F7 | Legitimate | As today | As today | As today | As today |
| F8 | Operation native; its poll terminal; queue drained to empty with no record for it | Not possible: the envelope is not borrowed by D3 | Read results and pieces while the handle is live (`InfCopyResult`, `InfGetPartial`), then `InfReleaseRequest`; the native slot stays held: count `residue` | From the polled terminal status and flags (applied, absent or unknown by the existing rules); unknown if the poll is invalid | Busy while residue exists (see below) |

Rules that hold for every case:

- **No premature release.** A D2 packet is replied (operation quiescent)
  only after D3 has stopped touching native storage for it: after
  `InfReleaseRequest`, or when the handle is proven invalid. The D3 slot
  is reused only after that.
- **No foreign acknowledgement.** D3 acknowledges only (a) the key of the
  operation it is finishing, or (b) a key that no live D3 operation holds.
  The generation in the key prevents replying another request's envelope
  in the same slot. **[source; injection must confirm]**
- **Unknown effect stays unknown.** An effect is reported applied or absent
  only from a terminal status read from the library (record or poll);
  otherwise unknown, and the session flags the run.
- **Bounded quarantine.** Quarantine and verify use the existing fixed
  slots plus one small table of keys (at most the native queue capacity
  of the context). If it is full, D3 stops admitting submissions
  (`AGENT_BUSY`) and reports a degraded state.
- **Pump status.** A contained case does not fail the pump (it returns
  `AGENT_OK`/`AGENT_MORE`); only an uncontained one (table full) returns an
  error. Today's one-shot error carries no information.
- **No timers.** F8 is decided structurally (terminal poll after the
  queue reads empty in the same pump), not by elapsed time. Because the
  envelope is posted before the phase becomes visible **[source]**, this
  cannot misjudge a record that is merely delayed; injection must confirm
  it.

**Context closure with residue (F8).** A slot whose record was lost can
only be reclaimed by abandonment. Choices:

- *R-2a (recommended):* `AgentCogClose` returns busy and keeps ownership,
  as today; a new degraded state is visible; process exit lets v4
  abandonment reclaim the native side **[source, untested]**. Retained:
  one context, its model and sessions, until exit.
- *R-2b:* replace the inference context in place (new context for new
  work, the old one retained until exit). Restores service but retains a
  second context, and a model pinned by it; memory cost large; not
  recommended for constrained hardware.
- *R-2c:* an inference-side remedy (an owner-initiated abandon or discard
  vector) in aros-inference. Cleanest, but a sibling decision.

### R-3 — degrade the whole component on any anomaly
On the first anomaly D3 stops admitting, finishes all operations through
polling (unknown where not provable), and requires close. Simpler than
R-2, but one injected fault ends cognition for the process even when the
fault was contained. Kept as the fallback for an overflowing quarantine.

## 5. Observability and ABI

R-2 needs counters (`stray`, `orphan`, `duplicate`, `verify`, `residue`)
and a degraded flag.

- Per operation, no ABI change: a D3-defined flag in the existing
  `AgentCognitiveResult.native_flags` (for example "terminal recovered by
  poll").
- Per component: either an appended experimental vector
  (`AgentCogAccounting`, ABI-compatible append, changes the vector table)
  or nothing beyond a distinct error code at close. Recommendation: the
  appended vector, since silent containment would hide faults.

Existing vectors, structures and codes keep their meaning; the binary
changes. Byte identity is replaced by: unchanged vector table prefix,
D1/D2 objects byte-identical, and the full D3 and session regressions.

## 6. Test plan

Fault client on the fault stage, one boot per group, generation and SNN:

1. Each of F1–F8 alone, with the expected row of the table in section 4
   checked: acknowledgement calls (counted by the wrapper), D2 outcome and
   quiescence, `AgentCogRead` status/effect/flags, counters, session run
   state and flags, `AgentCogClose` result.
2. Combinations: F3 after F4 on one operation; F5 with F8 (the misrouted
   record's owner); F1 while the other binding streams; quarantine
   overflow → degraded, refusals without effect.
3. Ownership: after every case, close succeeds (except declared residue),
   D2 accounting returns to zero charged and zero invalid replies, and the
   wrapper confirms no acknowledgement of a key held by a live operation.
4. Real-library controls: the A4.3 probe and the existing D3 modes
   (generation, adaptive, held-gen, no-language, absent), the session
   streaming client and the shared session scenarios.

## 7. Decisions for the owner

1. Adopt R-2 (with R-3 as overflow fallback) as the design to implement?
2. Residue handling: R-2a now, and raise R-2c with aros-inference?
3. Observability: appended `AgentCogAccounting` vector, or flags and codes only?
4. Injection: I-a only, or also I-b?

## 8. Clarifications requested on 2026-12-14

### 8.1 Can existing abandonment recover a context while its owner lives?

No. **[source]** The v4 worker abandons a context only when its owner
task has gone (`src/async/worker.c`: `worker->orphaned &&
FindTaskByPID(owner_id) != owner`); no vector triggers it.
`InfCloseContext` returns `INF_BUSY` while any record is retained and
only then stops the worker. It also quiesces the context on its first
call, even when it returns busy (`stop_locked`: admission closed, queued
requests cancelled), so a busy close is irreversible for that context.
The only way to use abandonment today would be to create the context in a
helper process that exits on purpose; every v4 call is checked against the
owning task, so D3 would have to route all native calls through that
process. That is a redesign, not recommended. Recovery without process
exit needs a new inference.library operation (8.3).

### 8.2 How R-2 tells a lost record from a delayed, held or reordered one

- **[source]** A request's terminal phase is set and its envelope posted
  in the same critical section under the worker gate
  (`src/async/requests.c` lines 97 and 120, then `terminal()` →
  `inf_mailbox_publish`; `InfCancel` likewise), and `InfPollRequest`
  takes the same gate. A terminal poll therefore implies the envelope is
  already in the context's event port, or was already dequeued.
- **Delayed:** a posted envelope can only wait in the event port. R-2
  must (1) poll the operation and see terminal, then (2) drain the port
  until `INF_EMPTY`, and only then (3) declare the record lost. The order
  matters: draining before polling could miss a record posted in between.
  Today's pump takes at most two records per call; R-2 drains to empty,
  bounded by the context's slot count.
- **Reordered:** records are classified by key, never by arrival order,
  so reordering cannot make a record look lost.
- **Held:** inference.library does not hold a terminal envelope after
  posting it **[source]**; D3 holds partial receipts only. A record held
  by an injection wrapper is lost from D3's point of view. If it is
  delivered later, it matches no live operation and its handle is
  released, so it is classified F1 and acknowledged; that acknowledgement
  completes the reclaim of the residue slot. A late reappearance heals the
  residue. **[source; injection must confirm]**
- **Not distinguishable:** a record D3 itself consumed under a corrupted
  key (F5) is, for its real owner, the same as a lost record. It is
  handled as F8 and leaves residue.
- **Also required:** a slot with an unacknowledged partial cannot be
  reclaimed either; the F8 path acknowledges a held partial before
  releasing the handle.

### 8.3 Guarantees an abandon or discard operation must give

Proposed for aros-inference as a cross-component change, request-level
first: `InfDiscardRequest(context, id, &final)`, owner task only, under
the worker gate.

1. **Backend quiescence:** accepted only when the entry is terminal (the
   backend returned and no running or paused slice refers to its work
   buffers); otherwise `INF_BUSY`, and the caller cancels and retries. It
   never frees storage a slice may still touch.
2. **Effect information first:** it returns the final snapshot (status,
   committed and started flags, last partial sequence) before freeing, so
   the caller keeps effect semantics.
3. **Own envelope only:** it removes that slot's envelope from the event
   port if still queued, or treats a borrowed one as acknowledged, and
   drains its receipt. It never touches another slot's envelope (keyed by
   slot and generation).
4. **Complete reclaim:** it clears a pending partial, releases the handle,
   unpins the session once, frees the work, returns the slot to free and
   advances the generation, so stale keys return `INF_INVALID`.
5. **Idempotent and silent:** a second call returns `INF_INVALID`, and no
   completion is posted for a discarded request.
6. **Isolation:** no effect on other requests, contexts, models or module
   references.

A context-level owner abandon would also need the worker stopped and
joined, every entry reclaimed as above, and the caller's model and
session handles left alone (unlike exit abandonment, which reaps them).
The request-level operation is enough for F8 residue. Either is an
append-only addition to inference.library (a minor or major version, to
be decided there); D3 would discover it and fall back to R-2a without it.

### 8.4 What disabling the component (R-3) means

- **Entry:** when the quarantine table is full, or for a later case R-2
  cannot contain. The state is reported by the accounting vector.
- **New work:** `AgentCogSubmit` returns `AGENT_COG_UNAVAILABLE` (existing
  code) on every binding; nothing new is admitted natively.
- **Outstanding operations:** D3 requests cancellation of every native
  operation; each finishes through its record or the R-2 poll path. Effects
  come from the terminal status (a cancellation with committed output
  reports applied); unknown where not provable. A D2 packet is replied
  only after the native handle is released or proven invalid.
  `AgentCogRead` stays valid until `AgentCogRelease`.
- **Ownership:** model, inference sessions, context, module references
  and bindings stay with D3 until close; bindings unbind normally once
  their operations are released.
- **Closure:** `AgentCogClose` calls `InfCloseContext`. Without residue it
  succeeds and everything is released. With residue it returns busy and
  keeps ownership (R-2a, documented as temporary) until the discard
  operation of 8.3 exists (D3 then discards terminal residue and closes) or
  the process exits (abandonment; untested here). D3 never calls close
  merely to probe, since a busy close already stops the context.
- **D2 and session:** the bridge's port stays bound to the D2 context until
  `AgentCogClose` succeeds, so closing the D2 context is expected to be
  refused while residue exists **[source assumption, to be confirmed by
  injection]**. Session runs finish normally (cancelled or unknown
  effect), and the session can be closed.
- **No reset:** a disabled component is not reset in place; recovery is
  close and reopen, which needs no residue.

## 9. Implementation (2026-12-14)

Owner decision (2026-12-14): implement R-2/R-3, the appended accounting
function and the fault plan; preserve generation-aware identity and
strict ownership; qualify contained faults and component disable,
closure, outstanding operations, table exhaustion, late records and
unknown effects; treat a missing record as an observation at a defined
reconciliation boundary; keep R-2a documented as temporary; do not make
D3 depend on a new inference.library operation.

### 9.1 Reconciliation boundary

Each `agent_cognitive_pump` call (`src/cognition.c`):

1. Handles D2 packets and copies partials, as before.
2. **Polls** every native operation not yet settled, and every pending
   table entry. A terminal poll settles the operation with that snapshot;
   an invalid poll marks it unconfirmed.
3. **Drains** the completion queue until `INF_EMPTY` (at most 40 records
   per call; if the bound is reached nothing is decided and the pump
   returns `AGENT_MORE`), classifying each record before any action
   (9.2).
4. **Only if the queue was empty**, finishes settled operations: pieces
   complete, result copied, receipt acknowledged under the operation's own
   key, handle released, D2 packet replied. An operation settled by the
   poll without an accepted record is flagged `AGENT_COG_FLAG_RECOVERED`.
   If the acknowledgement is refused, the request becomes residue.
   Unconfirmed operations finish with unknown effect; terminal pending
   entries are released.
5. Polls once more: an unsettled operation that is now terminal, or no
   longer confirmed, makes the pump return `AGENT_MORE`, because its
   record may already have been consumed and no further signal would come.

A missing record is therefore an observation made at step 4 of one pump,
not a conclusion that it cannot arrive. A record arriving later is
classified like any other: if its handle is gone it is a stray record,
acknowledged under its own key; if that key is residue, the residue is
healed.

Effects come from the terminal poll snapshot, with the existing rules
(the record carries the same snapshot; `snapshot()` in v4). Effect is
unknown when the library does not confirm the request.

### 9.2 Classification

| Record | Action | Counter |
|---|---|---|
| Key of a native operation, phase terminal, fresh poll terminal with the same status | Accepted; finished at the boundary | — |
| Key of a native operation that already accepted one | Ignored, never acknowledged | `duplicate` |
| Key of a native operation, non-terminal phase or disagreeing poll | Refused, never acknowledged; the operation continues and settles by poll | `mismatched` |
| No native operation; poll invalid | Acknowledged under its own key (refused harmlessly if not borrowed); heals residue if the key is residue | `stray` or `healed` |
| No native operation; poll valid and terminal | Acknowledged and released; residue if the acknowledgement is refused | `orphan` |
| No native operation; poll valid, not terminal | Pending entry; released after a terminal poll at a boundary | `orphan` |

D3 acknowledges only the key of an operation it is finishing, or a key no
live D3 operation holds. inference.library replies an envelope only for
the exact `{slot, generation}` whose record this context dequeued
**[source]**, so a stale or foreign key cannot release another request's
envelope; the fault stage checks this (`checks_failed`).

### 9.3 Table, disable and closure

- One table of 4 entries (`2 * COG_SLOTS`) holds pending requests and
  residue. Operation slots are unchanged.
- **R-3.** If an entry is needed and the table is full, the anomaly is
  counted `untracked` and the component is disabled
  (`AGENT_COG_REASON_TABLE`). An unexpected status from the native queue
  disables it as well (`AGENT_COG_REASON_LIBRARY`). The pump returns
  `AGENT_FAILED_UNKNOWN_EFFECT` once, on the transition; every later state
  is in the accounting.
- **Disabled:** `AgentCogSubmit` and `AgentCogBind` return
  `AGENT_COG_UNAVAILABLE`; native operations not yet settled are
  cancelled and finish through the same boundary; a work packet that
  arrives later is finished absent without a native submission; reads and
  releases continue; ownership is unchanged until close.
- **Close.** While the table holds entries and the component is not
  disabled, `AgentCogClose` returns `AGENT_BUSY` without calling
  `InfCloseContext`, because a busy native close stops admission for good.
  Otherwise it closes natively; if that returns busy, the component is
  disabled (`AGENT_COG_REASON_CLOSE`) and close can be retried. Residue
  also pins its inference session, so `AgentCogUnbind` of that binding
  returns busy, and the D2 context cannot close while the bridge is bound.
- **R-2a (temporary limitation).** Residue that no late record heals is
  held until process exit. v4 exit abandonment reclaims the native side
  **[source, untested]**; the agents.library-side allocations (D2 context,
  bridge, ports) and library opens of an application that exits without
  closing are not reclaimed **[source]**. Removing this limitation needs
  [InfDiscardRequest](se1-inf-discard-request-proposal.md) or an
  equivalent in aros-inference; D3 would use it when present and keep
  R-2a otherwise.

### 9.4 Accounting and ABI

- `AgentCogAccounting(cognition, &accounting)` is appended to the D3
  vector table (offset 32). The caller sets `size`; at least the first
  three fields (size, state, reason) are required and at most the
  structure is copied. Fields: state, reason, stray, orphan, duplicate,
  mismatched, recovered, unconfirmed, residue (now), healed, untracked,
  pending (now), capacity, acknowledged, refused, checks_failed (fault
  stage only; always 0 in production).
- `AgentCognitiveResult.native_flags` carries two D3 flags above the
  native ones: `AGENT_COG_FLAG_RECOVERED` (finished from a poll) and
  `AGENT_COG_FLAG_UNCONFIRMED` (library did not confirm; effect unknown).
- Existing vectors, structures and codes keep their meaning; offsets 5 to
  31 are identical to the pre-SE1 build. The v3 build is now version 3.1.
- **D4 (corrected 2026-12-14).** An earlier version of this section called
  D4 pending and unpublished; that was wrong: D4 was accepted at
  `4e9bdb9` and closed, and the closed inference E5 qualification uses its
  MCP vectors. D4 appends its vectors after the D3 table, so they moved
  from 32–37 to 33–38; the v4 build is now version 4.1. Under the
  owner's policy that the API and ABI are not frozen
  ([decision register](research-decisions.md)), this layout is kept as the
  cleanest one: all D3 vectors stay contiguous and every optional
  component appends after the table it extends, with no reserved slots.
  Affected consumers were rebuilt and run
  ([D4 qualification, post-acceptance](d4-qualification.md#post-acceptance-interface-change-se1-r1-2026-12-14)).
- Cost (hosted x86_64, target compiler): bridge 1,592 bytes (was 1,408),
  operation 640 (was 632); pump frame 432 bytes (unchanged),
  `AgentCogAccounting` 128, `AgentCogClose` 48 (was 32).

### 9.5 Injection (I-a)

Fault-stage wrappers around `InfGetCompletion`, `InfPollRequest` and
`InfAckCompletion`, compiled only with `AGENTS_TEST_ALLOCATOR`. A script
is selected by the first binding's `AgentCognitivePolicy.agent.flags`
(refused with `AGENT_INVALID` in production, as before). The records are
real v4 records; the wrappers drop, hold, duplicate, rewrite the phase or
key of, or fabricate them, and can make polls disagree. A held record is
treated as not dequeued: the wrapper refuses its acknowledgement until
`AgentCogAccounting(cognition, NULL)` (fault stage only) delivers it
late. Two scripts make one poll disagree on purpose (misroute: the next
poll of the other operation reports running; vanish: polls of the
operation report invalid once it is terminal, until released), because
the SNN backend finishes too fast for timing to guarantee those states.

The wrappers exercised every ownership and lifecycle guarantee listed in
the plan, so an inference.library fault build (I-b) was not needed.

### 9.6 Qualification (hosted x86_64, `current` pair)

Fault stage, inference.library v4 production build bound read-only
([evidence](../AI_context/evidence/se1/r1/)). Each temporal case opens its
own D2 context and bridge with two bindings, checks D2 accounting (no
charge, no held packet, no invalid reply), unbinds, closes and reports the
heap delta.

| Case | Fault | Observed |
|---|---|---|
| control | none | 1 record accepted and acknowledged |
| F1 | Stale record (live slot, other generation) delivered before the real one | `stray` 1; its acknowledgement refused by key; the live request's record accepted and acknowledged |
| F3 | Real record delivered twice | `duplicate` 1, never acknowledged; finished once |
| F4 | Record with non-terminal phase | `mismatched` 1, `recovered` 1; receipt still returned (acknowledged 1, refused 0) |
| F5 | First record rewritten to the other live operation's key | `mismatched` 1; its owner `recovered` 1; the other finished from its own record; acknowledged 2 |
| F8 | Record dropped | `recovered` 1; receipt returned; no residue |
| F8 residue, late | Record held | `recovered` 1, `residue` 1; component stays normal and serves both bindings; unbind of the affected binding, bridge close and D2 close busy; late delivery heals it (`healed` 1); rebinding and a new operation succeed; close succeeds |
| F2 | Two native requests submitted outside D3; a non-terminal record fabricated for one, its real record held | `orphan` 2: one acknowledged and released from its real record; the other (pending first if still live when its fabricated record was classified; timing-dependent) became residue while its record was held, and was healed by it late |
| Unknown effect | Record dropped; polls invalid once terminal | finished `INF_INVALID`, effect unknown, `AGENT_COG_FLAG_UNCONFIRMED`; key kept pending while unconfirmed; released after a terminal poll |
| Generation F8 | Record dropped | Byte parity of every piece, partials returned, `recovered` 1 |
| Table exhaustion | Every record held, generation | 4 residues fill the table without disabling; the 5th is `untracked`, the component disables once (`reason` table, one transition); the outstanding 16-token request is cancelled and finishes from its poll (`INF_CANCELED`, no piece, effect absent); submit and bind refuse with `AGENT_COG_UNAVAILABLE`; unbind, bridge close and D2 close busy; late delivery heals 4 and acknowledges 2 untracked strays; close succeeds |

`checks_failed` stayed 0 in every case.

Regressions on the new binaries: D3 integrated-absent, generation,
adaptive, held-gen, no-language, probe and absent; the A4.3 R1 contract
probe; the session streaming client and the shared session scenarios on
v3 with and without inference.library. The ordinary D3 runs now also
assert that the accounting shows no anomaly (no recovered record, no
refused acknowledgement). D1/D2 objects are byte-identical to the
pre-SE1 build; v2 is unchanged.

**Memory.** After the first case, every case leaves 224 bytes allocated.
An unscripted control and a loop of bare `InfCreateContext`/
`InfCloseContext` calls without agents.library show the same (224, 224,
240), so the residual follows the v4 context's worker process, not the
R1 paths. It is consistent with the documented 224 bytes per exited child
process ([record](se1-proposal.md#residual-of-224-bytes-per-exited-process)); not investigated further.

### 9.7 Limits

- The faults are simulated on real records by D3's own wrappers; no
  inference.library misbehaviour was observed, and the classification of
  a real library fault is derived from these cases.
- Two scripts rely on a deliberately disagreeing poll (9.5).
- Not exercised: disable on an unexpected native queue status
  (`AGENT_COG_REASON_LIBRARY`) and on a busy native close
  (`AGENT_COG_REASON_CLOSE`); both are source-derived.
- Process-exit abandonment with residue is not tested (R-2a).
- Table capacity 4 is a choice, not a measured need.
- Qualified on hosted x86_64 only; 32-bit, big-endian, m68k and SMP are
  pending as for the rest of SE1.
- The accounting vector is experimental and not a published ABI.
