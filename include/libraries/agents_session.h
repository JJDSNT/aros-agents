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
};
#define AGENT_SESSION_ALLOW_STATE_CHANGE 1

enum AgentAttachRights {
    AGENT_RIGHT_START = 1,
    AGENT_RIGHT_CANCEL_OWN = 2,
    AGENT_RIGHT_CANCEL_ANY = 4,
    AGENT_RIGHT_RESUME = 8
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
    AGENT_SE_OUTPUT            /* detail: D2 id; value: output units now available */
};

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
    ULONG output;    /* output units reported over the run's operations */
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
/* Reports how many output units (D3 generation pieces, tool progress) an
 * operation has made available. Called on the owner task from
 * AgentSessionPump while the session is busy; counts never decrease and
 * stay below 2^31. One counter per session; it dispatches by operation
 * when the application has several output sources. */
typedef LONG (*AgentSessionCounter)(APTR data, ULONG operation, ULONG *count);
/* Install or replace the counter; refused while a counted operation is
 * not yet quiescent. A NULL counter removes it. */
LONG AgentSessionSetCounter(struct AgentSession *session, AgentSessionCounter counter, APTR data);
/* Track, and emit AGENT_SE_OUTPUT whenever the count rises. The final count
 * is read before quiescence is reported, so output precedes the operation's
 * final event and the run's finish. The session never reads the output
 * itself; the application or an adapter does. */
LONG AgentSessionTrackOutput(struct AgentSession *session, ULONG run, ULONG operation);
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

/* AGENT_OK, AGENT_EMPTY or AGENT_LOST (resynchronize from a snapshot). */
LONG AgentSessionNext(struct AgentAttachment *attachment, struct AgentSessionEvent *event);
LONG AgentSessionResync(struct AgentAttachment *attachment, UQUAD sequence);

#endif
