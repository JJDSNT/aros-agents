# SE1 foundation audit

Status: draft for owner review, [ISSUE-0001](../AI_context/issues/ISSUE-0001.md)
step A1. Source baseline: `main` at `d94b3ff` (agents.library v4, D1–D4
implementation `4e9bdb9`). This is a static audit of source, headers and
recorded evidence; no native run was made for it. Findings marked
*hypothesis* need a native or host test before they drive a change.

Scope: what SE1 and SE2 need from D1–D4, judged against the SE1–SE7
trajectory in the [master roadmap](https://github.com/JJDSNT/aros-sapience/blob/8b367e3/docs/express-roadmap.md).
Prior acceptance is evidence within its profile, not proof that a contract
fits interaction with an independent UI.

## What SE1–SE2 need

From [express-roadmap](express-roadmap.md) and the AG-UI event model:

1. Session/thread and run identity, correlated with every event.
2. A run lifecycle: started, streamed output, finished, error, cancelled.
3. A state snapshot consistent with a point in the event stream, plus
   resynchronization after loss or reconnect.
4. Attach and detach by a client that holds no authority by attaching:
   detach never cancels; observing never authorizes.
5. Cancellation scoped to what the client may cancel.
6. Streamed text output (generation) as ordered deltas.
7. Tool requests and results, where a request does not grant execution.
8. Bounded human interaction correlated to a pending decision.
9. All of this independent of the UI and of any network transport.

## Reuse: sound mechanisms

These hold up against the needs above and should be reused unchanged.

| Mechanism | Where | Why it fits |
|---|---|---|
| Owner-task model with an explicit pump and signal mask | `AgentAsyncPump`, `AgentAsyncSignal`, `AgentMcpPump` | A UI adapter can join the same wait set, as D4 already does. No hidden worker, no daemon. |
| Admission, terminal and quiescent as distinct states | `src/async.c` slots, `AGENT_*_EVENT` | Maps directly to run accepted / finished / safe to reclaim. Cancel is terminal before quiescence, as AG-UI needs. |
| Unknown effect preserved | `AGENT_EFFECT_UNKNOWN`, D4 post-send cancel | Required for honest `RUN_ERROR` / cancel reporting. |
| Bounded subscriptions with loss flag, watermark and resync | `AgentAsyncSubscribe/Events/Resync` | Already the shape of reconnect-with-snapshot. Unsubscribe does not cancel work, so detach is already non-destructive. |
| Separation of decide / validate / authorize / invoke | `struct AgentConfig`, `agent_action` | A UI or tool request can only become an observation; authority stays in `authorize`. Matches "tool requests do not grant permission". |
| Explicit retention and release of results | `AgentAsyncRelease`, `AgentCogRelease` | A detached client cannot lose a result the owner still holds. |
| Optional components opened on demand | D3 `OpenLibrary("inference.library")`, D4 `mcp.library` | The AG-UI adapter can follow the same opt-in pattern. |

## Findings

Classes: **G** = missing contract needed by SE1–SE2 (gap), **L** =
structural limit of an accepted design that SE2 hits, **R** = risk to verify.
No finding below is a correctness defect within the accepted D1–D4
profiles; they are limits relative to the Express target.

### G1 — No session or run identity

Identity is a per-context `ULONG` operation id (`src/async.c`, `last_id`)
and a per-subscription event sequence. Nothing groups operations into a
run or runs into a session/thread, and events carry no run id. AG-UI
requires `threadId` and `runId` on lifecycle events.

Related: an achievement agent latches `achieved` permanently
(`src/async.c:278`, `src/agents.c:59`), so one agent cannot serve several
achievement runs. Either a run creates a fresh member, or runs use the
maintenance objective. This is a modelling choice, not a defect.

### G2 — No agent-level state snapshot tied to the event stream

`AgentAsyncInspect` reports one operation. There is no way to read a
member's lifecycle (stopped, achieved, charged operations, retained
results) together with the subscription watermark it corresponds to.
`AgentAsyncResync` resets a cursor but gives no state to resync *to*.
AG-UI `STATE_SNAPSHOT` and reconnect need "snapshot at watermark W, then
events after W".

### G3 — Cancellation authority is per context, not per run or client

`AgentAsyncCancel(context, id)` (`src/async.c:342`) lets any code holding
the context cancel any live id. Inside one owner task that is the
application's own trust boundary, which is acceptable for D2. An
attached external client must be limited to its own runs; that scoping
has to live in the attachment layer, since the core has no notion of who
asked.

### G4 — Events are scalar; streamed output is poll-only

`struct AgentEvent` carries kind, operation, outcome and one scalar
observation. Generation pieces are retained by the bridge and read with
`AgentCogRead` by sequence; the bridge publishes no event per piece. A
client learns of new pieces only by being woken by the cognitive signal
and comparing `available_pieces`. That is workable for an adapter on the
owner task (poll on wake, emit deltas), but there is no correlated
"output available" event in the stream, so a snapshot cannot say how many
pieces a reconnecting client has already seen.

### G5 — No deferred human decision

`authorize` is a synchronous callback that must return. A run cannot
wait for a person. AG-UI models a human pause as an interrupt outcome
that ends the run; the client resumes with a new run carrying the answer.
*Hypothesis:* this maps to the existing core without change — the
strategy returns `AGENT_NO_ACTION` with a pending-decision record kept by
the session layer, and the answer arrives as a new observation that
`authorize` checks against that record. Needs a correlation id and
expiry, and must not treat the UI answer itself as authorization
([providers](providers.md#optional-a2a-and-ag-ui-interoperability)).

### G6 — Attachment exists only inside the owner task

Every entry point checks `FindTask(NULL)` against the owner
(`src/agent_private.h:24`, `src/async.c:78`, `src/cognition.c:69`,
`src/mcp.c:37`). A client in another task or process cannot attach at
all. For SE2 this is not blocking: the AG-UI adapter runs on the owner
task and its remote clients attach through the adapter. A native test
client in a *separate* task (SE1 acceptance wording) would need either a
small message-port protocol served by the owner or a minimal host
program. The roadmap allows minimal hosting "only if necessary"; see
decision D-2.

### L1 — D3 generation bounds are demonstration-sized

`src/cognition.c:11-12`: at most 16 output pieces per request
(`COG_PIECES`), a 256-byte prompt (`COG_PROMPT_BYTES`), 4 fragments, 2
slots per bridge and one bridge (one model) per context
(`src/async.c:499`). A streamed-text demonstration with an independent
UI would produce at most 16 tokens per run. This is the same family as
the Pestinha P3 finding (`COG_VECTOR = 8` fixes temporal width): fixed
inline storage sized for the first qualification models.
Recommendation: treat P3 and L1 together as one storage change —
reservation sized per model/request at open, bounded by explicit limits —
rather than two separate constant bumps. The P3 alternatives table in
[d3-pestinha-follow-up](d3-pestinha-follow-up.md) applies to both.

### L2 — D4 is one-in, one-out with a scalar result

The MCP adapter reserves one D2 credit and one inbound loan per instance,
returns a single scalar to inbound callers, and has no authenticated
remote principal ([d4-qualification](d4-qualification.md)). For SE2 tool
calls (`TOOL_CALL_*`), one outbound call per adapter is enough to
demonstrate a tool request and result; it is not enough for parallel
tool calls. The missing principal matters for SE2 authentication only if
the AG-UI identity is forwarded to MCP; it should not be.

### L3 — API error reporting is inconsistent in D4

`AgentMcpOpen` returns `NULL` with no status (`src/mcp.c:40`), unlike
the `LONG` + out-parameter pattern elsewhere. Minor; record only. Do not
change the experimental ABI for this alone.

### R1 — Cognitive pump fault containment (hypothesis)

In `agent_cognitive_pump`, an unmatched or duplicate native completion
returns `AGENT_FAILED_UNKNOWN_EFFECT` after the completion was dequeued.
If that ever happens, the matching operation would stay non-quiescent
with no further completion. Accepted D3 evidence did not hit this path.
Verify with a fault-injection test before relying on long-lived
sessions; no change proposed now.

### R2 — No transport to reuse for AG-UI

AG-UI's common transport is HTTP POST with an SSE response. mcp.library's
SSE support is still incomplete and its interfaces are private and
MCP-specific ([aros-mcp transports](https://github.com/JJDSNT/aros-mcp/blob/main/docs/client-execution-and-transports.md)).
aros-websockets has no implementation yet. SE2 will likely need its own
minimal HTTP/1.1 + SSE listener on bsdsocket inside the adapter,
loopback-first, or a decision to wait for a shared component. This is an
SE2 decision but affects whether SE1 must stay transport-free (it must).

## Where the SE1 contracts should live

Two candidates, to be compared before any ABI decision:

- **A. Session layer as an optional component built on the public D2/D3
  vectors** (same pattern as the D4 adapter): owns thread/run ids, run →
  operation mapping, per-run cancel scope, pending human decisions, and a
  snapshot+watermark read. Core vectors unchanged. Cost: one more owner-
  task object; snapshot consistency relies on single-task access, which
  already holds.
- **B. Extend the D2 core** with run ids on events and a member snapshot
  vector. Tighter consistency, but changes the experimental ABI and
  enlarges `struct AgentEvent` for every deterministic client.

Recommendation: prototype **A** first and compare against a direct
baseline (application code doing the same bookkeeping without the
layer), per the existing delivery discipline. Promote parts into the core
only if A shows a concrete consistency or cost problem.

## Decisions for owner review

- **D-1.** Accept the findings above as the SE1 gap list (G1–G6), with
  L1–L3 recorded and R1–R2 to be verified.
- **D-2.** SE1 attachment: in-process attachment on the owner task only
  (sufficient for SE2), or also a cross-task native test client through a
  small owner-served message port? Recommendation: in-process first; add
  the cross-task path only if SE1 acceptance is read as requiring a
  separate task.
- **D-3.** Session layer placement: option A (optional component, no core
  ABI change) for the first prototype.
- **D-4.** Fold Pestinha P3 and L1 into one D3 storage change, scheduled
  inside SE1 only if the SE2 demonstration uses generation with more than
  16 tokens; otherwise keep P3 on its own track.
- **D-5.** Human interaction modelled as AG-UI interrupt outcome plus
  resume-as-new-run (G5 hypothesis), with no change to `authorize`.

## Next steps after review

1. Bounded SE1 proposal (ISSUE-0001 A3): types, ownership, limits,
   failure codes, non-goals and regression criteria for D1–D4 clients.
2. Host-side model of the session layer and its tests, then a native
   hosted x86_64 probe with a test client attaching, observing,
   cancelling and detaching.
3. In parallel, SE2 protocol pin (B1): AG-UI revision and event subset,
   independent client candidates (including OpenBot) with their licenses.
