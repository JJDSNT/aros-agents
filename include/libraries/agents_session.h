#ifndef LIBRARIES_AGENTS_SESSION_H
#define LIBRARIES_AGENTS_SESSION_H

/* SE1 session layer. Experimental working interface, not an ABI.
 *
 * An optional component linked by applications and adapters. It uses only
 * the public agents.library D2 functions and contains no protocol or
 * serialization code. Every call runs on the owner task of the D2 context
 * (temporary SE1-SE2 restriction; handles carry no other task assumption).
 *
 * Guarantees are session-lifetime only: nothing survives process exit,
 * library expunge or restart. At most one invocation per consumed
 * interrupt; external effects with unknown outcome are reported, never
 * retried.
 */

#include <libraries/agents_async.h>

struct AgentSession;
struct AgentAttachment;

enum AgentSessionCode {
    AGENT_SESSION_INTERRUPTED = 96, /* open interrupts block ordinary input */
    AGENT_SESSION_DUPLICATE,        /* identical resume already accepted */
    AGENT_SESSION_EXPIRED,          /* interrupt no longer answerable */
    AGENT_SESSION_STALE             /* sequence or state version moved */
};

/* Ceilings are validation bounds; the caller sizes each session. */
struct AgentSessionLimits {
    ULONG runs;          /* retained runs, live or finished */
    ULONG operations;    /* operations per run */
    ULONG attachments;
    ULONG events;        /* shared event ring depth */
    ULONG interrupts;    /* retained interrupt records */
    ULONG id_bytes;      /* run and interrupt ids */
    ULONG answer_bytes;  /* resume payload kept for duplicate detection */
    ULONG flags;         /* AGENT_SESSION_ALLOW_STATE_CHANGE */
    ULONG sources;       /* output sources, 0 to 8; 0 costs nothing */
    ULONG cursors;       /* read positions per attachment, 0 to 16; 0 costs nothing */
};
#define AGENT_SESSION_ALLOW_STATE_CHANGE 1

enum AgentAttachRights {
    AGENT_RIGHT_START = 1,
    AGENT_RIGHT_CANCEL_OWN = 2,
    AGENT_RIGHT_CANCEL_ANY = 4,
    AGENT_RIGHT_RESUME = 8,
    AGENT_RIGHT_HOLD_OUTPUT = 16 /* may delay a provider's retention release */
};

enum AgentRunState {
    AGENT_RUN_ACTIVE = 1,
    AGENT_RUN_CLOSING,   /* outcome chosen, waiting for quiescence */
    AGENT_RUN_FINISHED
};

enum AgentRunOutcome {
    AGENT_RUN_NONE = 0,
    AGENT_RUN_SUCCESS,
    AGENT_RUN_INTERRUPT,
    AGENT_RUN_CANCELLED,
    AGENT_RUN_ERROR
};

#define AGENT_RUN_UNKNOWN_EFFECT 1 /* an operation's effect is unknown */
#define AGENT_RUN_APPLIED_EFFECT 2 /* an operation applied an effect */

/* Every change visible in a snapshot emits an event, so a snapshot at S
 * plus the events after S describe the session exactly. */
enum AgentSessionEventKind {
    AGENT_SE_RUN_STARTED = 1,  /* detail: resumed run serial or 0 */
    AGENT_SE_RUN_CLOSING,      /* outcome: requested AgentRunOutcome; value: code */
    AGENT_SE_RUN_FINISHED,     /* outcome: AgentRunOutcome; value: code; flags */
    AGENT_SE_RUN_RELEASED,
    AGENT_SE_OPERATION,        /* detail: D2 id; AGENT_PENDING on admission,
                                  final outcome and effect at quiescence */
    AGENT_SE_INTERRUPT,        /* detail: interrupt serial; outcome: new state */
    AGENT_SE_STATE,            /* detail: new state version */
    AGENT_SE_COMPLETE,         /* achievement objective reached */
    AGENT_SE_OUTPUT            /* detail: D2 id; value: cumulative units now
                                  available; flags: output kind; outcome: source */
};

/* Native output kinds: what one unit of an operation's output is. They are
 * not protocol types, and this set is not exhaustive: 1 to 0x7fff are
 * reserved for native definitions, 0x8000 to 0xffff are private to an
 * application. Units are cumulative from the start of the operation, so a
 * read position can be expressed (and later acknowledged) in the same
 * units. The layer never copies payload; observers read units
 * (previous, value] from the provider. */
#define AGENT_OUTPUT_TEXT_BYTES 1 /* unit: one generation piece; pieces may split UTF-8 */
#define AGENT_OUTPUT_VECTOR     2 /* unit: one typed result vector */
#define AGENT_OUTPUT_TOOL_PHASE 3 /* 1: request and arguments readable; 2: result readable */
#define AGENT_OUTPUT_PROGRESS   4 /* unit: one provider-defined step */
#define AGENT_OUTPUT_PRIVATE    0x8000
#define AGENT_OUTPUT_MAX        0xffff

struct AgentSessionEvent {
    UQUAD sequence;
    ULONG kind;
    ULONG run;
    ULONG detail;
    LONG outcome;
    enum AgentEffect effect;
    LONG value;
    ULONG flags;
};

struct AgentSessionSnapshot {
    UQUAD sequence;
    ULONG state_version;
    ULONG runs;
    ULONG interrupts;
    ULONG open_interrupts;
    BOOL complete; /* achievement objective reached */
};

/* Borrowed views: valid until the next call that changes the session. */
struct AgentRunInfo {
    ULONG serial;
    ULONG state;
    ULONG outcome;
    LONG code;
    ULONG flags;
    ULONG operations;
    ULONG pending;   /* operations not yet quiescent */
    ULONG resumed;   /* serial of the interrupted run, or 0 */
    ULONG starter;   /* attachment serial, 0 for the owner */
    const UBYTE *id;
    ULONG id_bytes;
};

enum AgentInterruptState {
    AGENT_INT_OPEN = 1,
    AGENT_INT_CONSUMING,
    AGENT_INT_CONSUMED,
    AGENT_INT_EXPIRED,
    AGENT_INT_WITHDRAWN /* raising run cancelled or failed */
};

enum AgentAnswerStatus { AGENT_ANSWER_RESOLVED = 1, AGENT_ANSWER_CANCELLED };

struct AgentInterruptInfo {
    ULONG serial;
    ULONG run;        /* run that raised it */
    ULONG state;
    ULONG reason;     /* application code */
    ULONG expiry;     /* caller clock, 0 for none */
    ULONG state_version;
    ULONG resume_run; /* run that consumed it, or 0 */
    LONG resume_outcome;
    ULONG answer;     /* AgentAnswerStatus once answered */
    const UBYTE *id;
    ULONG id_bytes;
    const UBYTE *payload;
    ULONG payload_bytes;
};

struct AgentSessionAnswer {
    const UBYTE *interrupt_id;
    ULONG interrupt_id_bytes;
    ULONG status;
    const UBYTE *payload;
    ULONG payload_bytes;
};

/* The member must belong to the context. The session holds one D2
 * subscription on it, which also keeps the member from being destroyed. */
LONG AgentSessionOpen(struct AgentAsync *context, struct Agent *member,
                      const struct AgentSessionLimits *limits, struct AgentSession **result);
/* Refused while runs are unfinished, operations held or attachments live. */
LONG AgentSessionClose(struct AgentSession *session);

/* rights is set by the application, never by a remote client. */
LONG AgentSessionAttach(struct AgentSession *session, ULONG rights, struct AgentAttachment **result);
/* Never cancels or releases work. */
LONG AgentSessionDetach(struct AgentAttachment *attachment);
ULONG AgentAttachmentSerial(const struct AgentAttachment *attachment);

/* A NULL attachment acts for the owner with every right. A zero-length id
 * asks the layer to generate one. */
LONG AgentSessionStart(struct AgentSession *session, struct AgentAttachment *by,
                       const UBYTE *id, ULONG id_bytes, ULONG *run);
LONG AgentSessionSubmit(struct AgentSession *session, ULONG run,
                        const struct AgentObservation *observation, ULONG *operation);
/* Associate an operation submitted elsewhere (D3, D4). Its owner releases it,
 * after the session has reported it quiescent. */
LONG AgentSessionTrack(struct AgentSession *session, ULONG run, ULONG operation);
/* Reports how many units of its source's kind an operation has made
 * available. Called on the owner task from AgentSessionPump while the
 * session is busy (reads allowed, mutation refused); it must return at
 * once without waiting. Counts never decrease and stay below 2^31. */
typedef LONG (*AgentSessionCounter)(APTR data, ULONG operation, ULONG *count);
/* An output source is one provider and kind (D3 generation, a D4 tool
 * adapter, a native capability) with its counter. Every source is polled
 * today; the table is also where a push-based provider would attach once
 * a push contract is defined (none is yet). source receives a serial. */
LONG AgentSessionAddSource(struct AgentSession *session, ULONG kind, AgentSessionCounter counter,
                           APTR data, ULONG *source);
/* Refused while a retained run has an operation counted by the source. */
LONG AgentSessionRemoveSource(struct AgentSession *session, ULONG source);

/* SE1 A4.4 retention. A provider that retains output until released
 * (D3 generation with HOLD) registers a consumer on its source. The layer
 * calls it with the lowest read position over the operation's holders:
 * the owner, whose position moves only through AgentSessionAck with a
 * NULL attachment, and each attachment with AGENT_RIGHT_HOLD_OUTPUT that
 * holds the operation. Nothing is released on anyone's behalf: an
 * operation nobody acknowledges keeps its output and, with HOLD, pauses
 * its producer when the window is full. Other observers never delay a
 * provider: they read what is retained and get AGENT_LOST below it.
 * Called on the owner task while the session is busy; must not wait.
 * Positions are cumulative units, as in AGENT_SE_OUTPUT. */
typedef LONG (*AgentSessionConsumer)(APTR data, ULONG operation, ULONG position);
LONG AgentSessionSourceConsumer(struct AgentSession *session, ULONG source,
                                AgentSessionConsumer consumer);
/* Open a read position at what is released now. AGENT_DENIED without the
 * right; AGENT_FULL when the attachment's cursor table is full. */
LONG AgentSessionHold(struct AgentAttachment *attachment, ULONG run, ULONG operation);
LONG AgentSessionUnhold(struct AgentAttachment *attachment, ULONG run, ULONG operation);
/* Units up to position have been read. NULL acts for the owner. Never
 * moves backwards; refused beyond the reported output. AGENT_LOST once
 * the attachment's holds were revoked. */
LONG AgentSessionAck(struct AgentSession *session, struct AgentAttachment *by, ULONG run,
                     ULONG operation, ULONG position);
/* The application withdraws every hold of an attachment (a slow holder).
 * Never cancels work; the provider may resume. Detach also drops holds. */
LONG AgentSessionRevoke(struct AgentSession *session, struct AgentAttachment *attachment);
/* Track, and emit AGENT_SE_OUTPUT whenever the source's count rises. The
 * final count is read before quiescence is reported, so output precedes the
 * operation's final event and the run's finish. The session never reads
 * payload; the application or an adapter does. */
LONG AgentSessionTrackOutput(struct AgentSession *session, ULONG run, ULONG operation,
                             ULONG source);
/* outcome is SUCCESS, INTERRUPT or ERROR; the run finishes at quiescence. */
LONG AgentSessionComplete(struct AgentSession *session, ULONG run, ULONG outcome, LONG code);
LONG AgentSessionCancel(struct AgentSession *session, struct AgentAttachment *by, ULONG run);
LONG AgentSessionRelease(struct AgentSession *session, ULONG run);

/* Raise on an active run; finish that run with AGENT_RUN_INTERRUPT. */
LONG AgentSessionInterrupt(struct AgentSession *session, ULONG run, const UBYTE *id,
                           ULONG id_bytes, ULONG reason, ULONG expiry, ULONG *interrupt);
/* Answer every open interrupt of one run on a new run. now uses the same
 * caller clock as expiry. A repeated identical resume returns
 * AGENT_SESSION_DUPLICATE with the original run and invokes nothing. */
LONG AgentSessionResume(struct AgentSession *session, struct AgentAttachment *by,
                        const UBYTE *id, ULONG id_bytes,
                        const struct AgentSessionAnswer *answers, ULONG count,
                        ULONG now, ULONG *run);

LONG AgentSessionStateChanged(struct AgentSession *session, ULONG *version);
/* Polls tracked operations; bounded by runs x operations. */
LONG AgentSessionPump(struct AgentSession *session);

LONG AgentSessionSnapshot(struct AgentSession *session, struct AgentSessionSnapshot *result);
/* Refused with AGENT_SESSION_STALE when sequence is not current. */
LONG AgentSessionRunAt(struct AgentSession *session, UQUAD sequence, ULONG index,
                       struct AgentRunInfo *result);
LONG AgentSessionInterruptAt(struct AgentSession *session, UQUAD sequence, ULONG index,
                             struct AgentInterruptInfo *result);
LONG AgentSessionRunInfo(struct AgentSession *session, ULONG run, struct AgentRunInfo *result);

struct AgentOperationInfo {
    ULONG id;        /* D2 operation id */
    ULONG source;    /* output source serial, 0 when not counted */
    ULONG kind;      /* output kind of that source, 0 when not counted */
    ULONG output;    /* cumulative units reported */
    LONG outcome;    /* AGENT_PENDING until quiescent */
    enum AgentEffect effect;
    BOOL quiescent;
    BOOL owned;      /* submitted through the session (released by it) */
    ULONG released;  /* units released to the provider's consumer */
    ULONG holders;   /* attachments holding it, besides the owner */
};
/* Operation index of a run, read at snapshot sequence; refused with
 * AGENT_SESSION_STALE when sequence is not current. */
LONG AgentSessionOperationAt(struct AgentSession *session, UQUAD sequence, ULONG run, ULONG index,
                             struct AgentOperationInfo *result);

/* AGENT_OK, AGENT_EMPTY or AGENT_LOST (resynchronize from a snapshot). */
LONG AgentSessionNext(struct AgentAttachment *attachment, struct AgentSessionEvent *event);
LONG AgentSessionResync(struct AgentAttachment *attachment, UQUAD sequence);

#endif
