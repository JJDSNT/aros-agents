# InfDiscardRequest — owner-initiated discard of a terminal request (proposal for aros-inference)

Status: technical proposal for coordination with the aros-inference
project, 2026-12-14. Nothing is implemented, and aros-inference is not
modified by aros-agents. The owner approved preparing it (2026-12-14) as
a possible generic recovery capability; the decision to adopt, change or
reject it belongs to aros-inference.
Origin: SE1 R1 ([fault containment](se1-r1-fault-containment-proposal.md),
[ISSUE-0001](../AI_context/issues/ISSUE-0001.md)).
Reference revision: aros-inference `814229f` (inference.library v4, the
revision D3 is built against). Source statements below are marked
**[source]** and were read at that revision; nothing here was run against
a modified library.

## 1. Problem

A v4 request slot is reclaimed only when the request is terminal, its
completion receipt has been acknowledged, its handle released, and no
partial is pending (`requests.c`, `reclaim`) **[source]**. A consumer can
release a handle and acknowledge a receipt, but only for an envelope it
dequeued (`InfAckCompletion` requires the exact `{slot, generation}` and
the slot's `borrowed` flag) **[source]**.

If a terminal envelope is never delivered to the consumer, or delivered to
something other than the consumer's completion loop, the slot cannot be
reclaimed while the owner task lives. `InfCloseContext` then returns
`INF_BUSY` after quiescing the context for good (`stop_locked`), and only
owner-task exit makes the worker abandon the context **[source]**. In
agents.library D3 this is the R-2a residue: the cognitive component keeps
its model, sessions and context until process exit.

The consumer already knows the request's outcome in that case: a terminal
`InfPollRequest` snapshot, which v4 makes visible only after the envelope
was posted (same worker gate) **[source]**. What is missing is a way to
return the slot.

D3 does not depend on this operation: R-2/R-3 and the R-2a limitation are
implemented and qualified without it (see section 8).

## 2. Proposed operation

```c
/* Appended vector; owner task only. */
LONG InfDiscardRequest(struct InfContext *context,
                       const struct InfRequestID *id,
                       struct InfAsyncStatus *final);
```

| Result | Meaning |
|---|---|
| `INF_OK` | The request was terminal and is now reclaimed; `*final` holds its terminal snapshot taken before reclamation |
| `INF_BUSY` | The request exists and is not terminal; nothing changed (cancel, then retry after it is terminal) |
| `INF_INVALID` | No request with that exact key exists in this context (never issued, already reclaimed, already discarded), wrong task, or NULL arguments; nothing changed |

Under the worker gate, for an entry found by exact key:

1. Refuse unless the phase is terminal.
2. Fill `*final` with the same snapshot `InfPollRequest` returns.
3. Envelope: if it is still in the events port, remove it (`Remove`, with
   the gate held, before any consumer can `GetMsg` it); if it is borrowed
   (dequeued, not acknowledged), treat it as acknowledged and clear
   `borrowed`. In both cases mark the receipt as returned without a
   reply/`GetMsg` round trip, or reply it and take the receipt back in the
   same critical section as `InfAckCompletion` does.
4. Clear `partial_pending` and the handle, then call the existing
   `reclaim` path (free the work, unpin the session once, slot to free).
5. Post nothing; signal nothing.

## 3. Questions raised by the owner

### 3.1 Idempotency after the request and its record have been reclaimed

- A discarded or normally reclaimed slot is `INF_QUEUE_FREE`; its key can
  no longer be found because `inf_queue_find` requires a non-free entry
  with the same generation, and a new admission in the slot gets a new
  generation (`++queue->generation`, 64-bit, admission refused at
  `UINT64_MAX`) **[source]**. A repeated discard therefore returns
  `INF_INVALID` and changes nothing, whether the slot is free or holds a
  newer request.
- Idempotency is "no second effect", not "the same answer": the second
  call cannot return the snapshot again. The caller must keep the `*final`
  of the first `INF_OK`. Returning it again would require remembering
  discarded keys (section 3.5).
- The same holds for every other vector after a discard: poll, cancel,
  copy, partial, acknowledge and release on the old key return
  `INF_INVALID`, exactly as after a normal reclaim **[source: they all use
  `lookup`]**.

### 3.2 Ownership of completion envelopes already delivered to a consumer

- The envelope is library memory (`mailbox->envelopes[slot]`). A consumer
  never owns it: `InfGetCompletion` dequeues it, copies a snapshot into
  the caller's `InfAsyncStatus` and sets `borrowed`; the envelope itself
  stays in the library until `InfAckCompletion` replies it and takes the
  receipt back **[source]**. The consumer's copy is plain data and stays
  valid after a discard.
- So "delivered" means "the consumer holds a copy and the library holds a
  borrowed envelope". Discard may complete the receipt of a borrowed
  envelope, because the consumer cannot reach that envelope except through
  the key, and the key becomes invalid.
- Consequence for consumers that discard a request whose record they have
  in hand: a later `InfAckCompletion` on that key returns `INF_INVALID`.
  A consumer must not treat that as a fault of the library.
- An undelivered envelope must be removed from the events port under the
  gate, so a concurrent `InfGetCompletion` cannot return a record for a
  key that no longer exists. If the implementation cannot remove it
  safely, the alternative is to leave it queued and make `InfGetCompletion`
  skip envelopes whose key is no longer live; either way a discarded
  request must not produce a record afterwards.

### 3.3 Reclamation is not certainty about effects

- Discard reclaims memory, the slot, the session pin and the receipt. It
  does not add or remove knowledge about the operation's effect.
- Effect knowledge is exactly what the terminal snapshot says: `status`,
  `INF_ASYNC_EFFECTS_COMMITTED`, `INF_ASYNC_EFFECTS_STARTED`,
  `INF_ASYNC_CANCEL_REQUESTED`. Because discard is refused unless the
  request is terminal, the snapshot it returns is final; a caller that
  could not obtain a terminal snapshot cannot discard and must keep the
  effect unknown.
- Discard never cancels. A caller that wants to stop a live request
  cancels it, and discards only after a terminal poll.
- D3 keeps its own rule: an effect is reported applied or absent only
  from a terminal status read from the library; otherwise unknown.

### 3.4 Concurrency, generation safety and compatibility

- **Owner only.** Checked with `owns_context`, like every v4 vector.
- **Worker.** Terminal means the worker has returned from the request's
  last slice and published it under the gate (`inf_queue_finish`, then
  `terminal()`); a queued request cancelled before running is terminal
  without a slice **[source]**. A discard under the gate therefore never
  frees work a slice can touch. Other requests, running or paused, are
  untouched.
- **Generation.** Every lookup is by exact `{generation, slot}`; a stale
  key cannot reach a newer occupant of the slot **[source]**.
- **Receipts.** `InfAckCompletion` replies an envelope and takes a
  receipt in one critical section, and verifies that the receipt is the
  one it replied **[source]**. Discard must keep the receipts port in the
  same state: either never reply (mark returned directly) or reply and
  take back within the gate.
- **Close.** After a discard, `retained_bytes` drops as for a normal
  reclaim, so a later `InfCloseContext` can succeed. A discard on a
  context whose close already returned busy (admission stopped) is
  allowed, since it only removes terminal state.
- **Existing clients.** No existing vector changes meaning. The new vector
  is appended; clients that never call it see no difference. A client that
  discards must expect `INF_INVALID` from its own later calls on that key.
- **Exit abandonment.** Unchanged; a discarded slot is simply free when
  the worker abandons the context.

### 3.5 Without unbounded historical storage

Yes, with the semantics above. The operation needs only state v4 already
keeps: the per-slot entry and the per-context generation counter. It
remembers nothing about discarded keys. What it gives up is the ability to
tell a caller "this key was discarded earlier, here is its snapshot";
callers keep the snapshot they received. A bounded "recently discarded"
ring could return `INF_OK` again for a repeated call, but it would make
the answer depend on history size and is not proposed.

## 4. Context-level alternative

An owner-initiated `InfAbandonContext` would quiesce and stop the worker,
reclaim every entry as in section 2, and leave the caller's model and
session handles alone (exit abandonment reaps them). It is larger, makes
a live context unusable, and is not needed for D3's residue, which is per
request. Not proposed now.

## 5. Discovery and integration in agents.library D3

- D3 would detect the vector by inference.library version or revision
  (to be decided in aros-inference) and fall back to R-2a without it.
- With it, a residue entry would be discarded instead of waiting for a
  late record: the table entry is freed when the call returns `INF_OK` or
  `INF_INVALID`; the residue and healed counters keep their meaning.
- A late record for a discarded key cannot arrive if section 3.2 is
  implemented; if it did, D3 already classifies it as stray and its
  acknowledgement is refused harmlessly.

## 6. Tests the operation would need (aros-inference side)

1. Discard of a terminal, delivered and unacknowledged request: `INF_OK`,
   correct snapshot, close then succeeds.
2. Discard of a terminal, undelivered request: no record is delivered
   afterwards; close succeeds.
3. Discard of a queued or running request: `INF_BUSY`, nothing changed.
4. Discard with a held partial pending: slot reclaimed.
5. Repeated discard and every other vector on the key: `INF_INVALID`.
6. Stale key whose slot holds a newer request: `INF_INVALID`; the newer
   request unaffected.
7. Wrong task: `INF_INVALID`.
8. Discard after a busy close: allowed; the next close succeeds.
9. Exit abandonment with discarded and residual slots.

## 7. Open points for aros-inference

- Version or revision that would carry it, and how clients detect it.
- Remove-from-port versus skip-on-dequeue for undelivered envelopes.
- Whether `INF_INVALID` should distinguish "never issued" (generation
  above the context counter) from "reclaimed"; not needed by D3.

## 8. What agents.library does without it

R-2 contains the faults it can classify, R-3 disables the component when
its table is exhausted, and R-2a keeps ownership until a late record or
process exit; all qualified on the fault stage ([R1 record](se1-r1-fault-containment-proposal.md#9-implementation-2026-12-14)).
R-2a remains a documented temporary limitation.
