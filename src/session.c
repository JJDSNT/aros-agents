/* SE1 session layer: sessions, runs, attachments, interrupts.
 * Optional component on the public D2 interface; see
 * docs/se1-proposal.md. Experimental, not an ABI.
 */
#include <exec/memory.h>
#include <proto/exec.h>
#include <proto/agents.h>
#include <libraries/agents_session.h>

enum { MAX_RUNS = 64, MAX_OPS = 64, MAX_ATTACH = 16, MAX_EVENTS = 1024,
       MAX_INTERRUPTS = 16, MIN_ID = 12, MAX_ID = 128, MAX_ANSWER = 4096, MAX_SOURCES = 8,
       MAX_CURSORS = 16 };

struct SessionOp {
    ULONG id, output;
    ULONG owner_position, released; /* A4.4 retention */
    LONG outcome;
    enum AgentEffect effect;
    UBYTE owned, quiescent, source; /* source: serial, 0 when not counted */
};

struct SessionSource {
    ULONG kind; /* 0: free */
    AgentSessionCounter counter;
    APTR data;
    AgentSessionConsumer consumer;
};

struct SessionCursor {
    ULONG run, operation, position;
    BOOL live;
};

struct SessionRun {
    ULONG serial, state, outcome, flags, count, resumed, starter, id_bytes;
    LONG code;
    struct SessionOp *ops;
    UBYTE *id;
};

struct SessionInterrupt {
    ULONG serial, run, state, reason, expiry, state_version, resume_run, answer;
    ULONG id_bytes, payload_bytes;
    LONG resume_outcome;
    UBYTE *id, *payload;
};

struct AgentAttachment {
    struct AgentSession *session;
    ULONG serial, rights;
    UQUAD cursor;
    BOOL live, revoked;
    struct SessionCursor *holds; /* limits.cursors entries */
};

struct AgentSession {
    struct Task *owner;
    struct AgentAsync *context;
    struct Agent *member;
    struct AgentSubscription *pin;
    struct AgentSessionLimits limits;
    UQUAD sequence;
    ULONG state_version, next_run, next_interrupt, next_attachment, attachments;
    BOOL complete, busy;
    struct SessionSource *sources;
    struct SessionRun *runs;
    struct SessionInterrupt *ints;
    struct AgentAttachment *atts;
    struct AgentSessionEvent *ring;
};

static BOOL same(const UBYTE *a, const UBYTE *b, ULONG n)
{
    while (n--)
        if (*a++ != *b++)
            return FALSE;
    return TRUE;
}

static void copy(UBYTE *to, const UBYTE *from, ULONG n)
{
    while (n--)
        *to++ = *from++;
}

static ULONG align(ULONG n)
{
    return (n + 7) & ~7UL;
}

static LONG entry(const struct AgentSession *s, BOOL mutate)
{
    if (!s)
        return AGENT_INVALID;
    if (s->owner != FindTask(NULL))
        return AGENT_WRONG_TASK;
    return mutate && s->busy ? AGENT_BUSY : AGENT_OK;
}

static void emit(struct AgentSession *s, ULONG kind, ULONG run, ULONG detail, LONG outcome,
                 enum AgentEffect effect, LONG value, ULONG flags)
{
    UQUAD seq = ++s->sequence;
    s->ring[(seq - 1) % s->limits.events] = (struct AgentSessionEvent){
        seq, kind, run, detail, outcome, effect, value, flags};
}

static struct SessionRun *find_run(struct AgentSession *s, ULONG serial)
{
    for (ULONG i = 0; serial && i < s->limits.runs; i++)
        if (s->runs[i].serial == serial)
            return &s->runs[i];
    return NULL;
}

static struct SessionInterrupt *find_interrupt(struct AgentSession *s, const UBYTE *id, ULONG n)
{
    for (ULONG i = 0; i < s->limits.interrupts; i++) {
        struct SessionInterrupt *in = &s->ints[i];
        if (in->serial && in->id_bytes == n && same(in->id, id, n))
            return in;
    }
    return NULL;
}

static ULONG open_interrupts(const struct AgentSession *s, ULONG run)
{
    ULONG n = 0;
    for (ULONG i = 0; i < s->limits.interrupts; i++)
        n += s->ints[i].serial && s->ints[i].state == AGENT_INT_OPEN &&
             (!run || s->ints[i].run == run);
    return n;
}

static ULONG pending(const struct SessionRun *r)
{
    ULONG n = 0;
    for (ULONG i = 0; i < r->count; i++)
        n += !r->ops[i].quiescent;
    return n;
}

static ULONG decimal(UBYTE *to, UBYTE prefix, ULONG v)
{
    UBYTE digits[10];
    ULONG n = 0, len = 0;
    do {
        digits[n++] = (UBYTE)('0' + v % 10);
        v /= 10;
    } while (v);
    to[len++] = prefix;
    while (n)
        to[len++] = digits[--n];
    return len;
}

static BOOL attachment_valid(const struct AgentSession *s, const struct AgentAttachment *a)
{
    return !a || (a->session == s && a->live);
}

static struct SessionOp *find_op(struct AgentSession *s, ULONG run, ULONG operation,
                                 struct SessionRun **out)
{
    struct SessionRun *r = find_run(s, run);
    for (ULONG i = 0; r && i < r->count; i++)
        if (r->ops[i].id == operation) {
            *out = r;
            return &r->ops[i];
        }
    return NULL;
}

static ULONG holders(const struct AgentSession *s, ULONG run, ULONG operation)
{
    ULONG n = 0;
    for (ULONG i = 0; i < s->limits.attachments; i++)
        for (ULONG j = 0; s->atts[i].live && j < s->limits.cursors; j++)
            n += s->atts[i].holds[j].live && s->atts[i].holds[j].run == run &&
                s->atts[i].holds[j].operation == operation;
    return n;
}

/* Release up to the lowest position of the owner and every holder. */
static LONG advance(struct AgentSession *s, ULONG run, struct SessionOp *op)
{
    ULONG low = op->owner_position;
    for (ULONG i = 0; i < s->limits.attachments; i++)
        for (ULONG j = 0; s->atts[i].live && j < s->limits.cursors; j++) {
            const struct SessionCursor *c = &s->atts[i].holds[j];
            if (c->live && c->run == run && c->operation == op->id && c->position < low)
                low = c->position;
        }
    const struct SessionSource *src = op->source ? &s->sources[op->source - 1] : NULL;
    if (low <= op->released || !src || !src->consumer || s->busy)
        return AGENT_OK;
    s->busy = TRUE;
    LONG status = src->consumer(src->data, op->id, low);
    s->busy = FALSE;
    if (status == AGENT_OK)
        op->released = low;
    return status;
}

static void drop_holds(struct AgentSession *s, struct AgentAttachment *a)
{
    for (ULONG j = 0; j < s->limits.cursors; j++) {
        struct SessionCursor *c = &a->holds[j];
        struct SessionRun *r;
        if (!c->live)
            continue;
        c->live = FALSE;
        struct SessionOp *op = find_op(s, c->run, c->operation, &r);
        if (op)
            advance(s, c->run, op); /* a provider refusal leaves released as it was */
    }
}

LONG AgentSessionOpen(struct AgentAsync *context, struct Agent *member,
                      const struct AgentSessionLimits *l, struct AgentSession **result)
{
    if (!result)
        return AGENT_INVALID;
    *result = NULL;
    if (!context || !member || !l || !l->runs || l->runs > MAX_RUNS || !l->operations ||
        l->operations > MAX_OPS || l->attachments > MAX_ATTACH || !l->events ||
        l->events > MAX_EVENTS || l->interrupts > MAX_INTERRUPTS || l->id_bytes < MIN_ID ||
        l->id_bytes > MAX_ID || l->answer_bytes > MAX_ANSWER || l->sources > MAX_SOURCES ||
        l->cursors > MAX_CURSORS ||
        (l->flags & ~(ULONG)AGENT_SESSION_ALLOW_STATE_CHANGE))
        return AGENT_INVALID;

    /* Ceilings keep every product below 2^20. */
    ULONG runs = align(sizeof(struct AgentSession));
    ULONG ops = runs + align(l->runs * sizeof(struct SessionRun));
    ULONG run_ids = ops + align(l->runs * l->operations * sizeof(struct SessionOp));
    ULONG ints = run_ids + align(l->runs * l->id_bytes);
    ULONG int_data = ints + align(l->interrupts * sizeof(struct SessionInterrupt));
    ULONG atts = int_data + align(l->interrupts * (l->id_bytes + l->answer_bytes));
    ULONG ring = atts + align(l->attachments * sizeof(struct AgentAttachment));
    ULONG sources = ring + align(l->events * sizeof(struct AgentSessionEvent));
    ULONG holds = sources + align(l->sources * sizeof(struct SessionSource));
    ULONG bytes = holds + l->attachments * l->cursors * sizeof(struct SessionCursor);

    UBYTE *base = AllocVec(bytes, MEMF_ANY | MEMF_CLEAR);
    if (!base)
        return AGENT_NO_MEMORY;
    struct AgentSession *s = (struct AgentSession *)base;
    LONG status = AgentAsyncSubscribe(member, AGENT_QUIESCENT_EVENT, 1, &s->pin);
    if (status != AGENT_OK) {
        FreeVec(base);
        return status;
    }
    s->owner = FindTask(NULL);
    s->context = context;
    s->member = member;
    s->limits = *l;
    s->runs = (struct SessionRun *)(base + runs);
    s->ints = (struct SessionInterrupt *)(base + ints);
    s->atts = (struct AgentAttachment *)(base + atts);
    s->ring = (struct AgentSessionEvent *)(base + ring);
    s->sources = (struct SessionSource *)(base + sources);
    for (ULONG i = 0; i < l->attachments; i++)
        s->atts[i].holds = (struct SessionCursor *)(base + holds) + i * l->cursors;
    for (ULONG i = 0; i < l->runs; i++) {
        s->runs[i].ops = (struct SessionOp *)(base + ops) + i * l->operations;
        s->runs[i].id = base + run_ids + i * l->id_bytes;
    }
    for (ULONG i = 0; i < l->interrupts; i++) {
        s->ints[i].id = base + int_data + i * (l->id_bytes + l->answer_bytes);
        s->ints[i].payload = s->ints[i].id + l->id_bytes;
    }
    *result = s;
    return AGENT_OK;
}

LONG AgentSessionClose(struct AgentSession *s)
{
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    if (s->attachments)
        return AGENT_BUSY;
    for (ULONG i = 0; i < s->limits.runs; i++)
        if (s->runs[i].serial && s->runs[i].state != AGENT_RUN_FINISHED)
            return AGENT_BUSY;
    status = AgentAsyncUnsubscribe(s->pin);
    if (status != AGENT_OK)
        return status;
    FreeVec(s);
    return AGENT_OK;
}

LONG AgentSessionAttach(struct AgentSession *s, ULONG rights, struct AgentAttachment **result)
{
    if (!result)
        return AGENT_INVALID;
    *result = NULL;
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    if (rights & ~(ULONG)(AGENT_RIGHT_START | AGENT_RIGHT_CANCEL_OWN | AGENT_RIGHT_CANCEL_ANY |
                          AGENT_RIGHT_RESUME | AGENT_RIGHT_HOLD_OUTPUT))
        return AGENT_INVALID;
    if (s->next_attachment == ~(ULONG)0)
        return AGENT_EXHAUSTED;
    for (ULONG i = 0; i < s->limits.attachments; i++) {
        struct AgentAttachment *a = &s->atts[i];
        if (a->live)
            continue;
        struct SessionCursor *holds = a->holds;
        *a = (struct AgentAttachment){s, ++s->next_attachment, rights, s->sequence, TRUE, FALSE,
                                      holds};
        for (ULONG j = 0; j < s->limits.cursors; j++)
            holds[j].live = FALSE;
        s->attachments++;
        *result = a;
        return AGENT_OK;
    }
    return AGENT_FULL;
}

LONG AgentSessionDetach(struct AgentAttachment *a)
{
    if (!a || !a->live)
        return AGENT_INVALID;
    LONG status = entry(a->session, FALSE);
    if (status != AGENT_OK)
        return status;
    a->live = FALSE;
    a->session->attachments--;
    drop_holds(a->session, a);
    return AGENT_OK;
}

ULONG AgentAttachmentSerial(const struct AgentAttachment *a)
{
    return a && a->live ? a->serial : 0;
}

static LONG create_run(struct AgentSession *s, const struct AgentAttachment *by,
                       const UBYTE *id, ULONG n, ULONG resumed, ULONG *serial)
{
    if (n > s->limits.id_bytes || (n && !id))
        return AGENT_INVALID;
    struct SessionRun *free_run = NULL;
    for (ULONG i = 0; i < s->limits.runs; i++) {
        struct SessionRun *r = &s->runs[i];
        if (!r->serial) {
            if (!free_run)
                free_run = r;
        } else if (n && r->id_bytes == n && same(r->id, id, n)) {
            return AGENT_INVALID;
        }
    }
    if (!free_run)
        return AGENT_FULL;
    if (s->next_run == ~(ULONG)0)
        return AGENT_EXHAUSTED;
    struct SessionRun *r = free_run;
    struct SessionOp *ops = r->ops;
    UBYTE *buffer = r->id;
    *r = (struct SessionRun){.serial = ++s->next_run, .state = AGENT_RUN_ACTIVE, .resumed = resumed,
                      .starter = by ? by->serial : 0, .ops = ops, .id = buffer};
    if (n) {
        copy(r->id, id, n);
        r->id_bytes = n;
    } else {
        r->id_bytes = decimal(r->id, 'r', r->serial);
    }
    *serial = r->serial;
    emit(s, AGENT_SE_RUN_STARTED, r->serial, resumed, 0, AGENT_EFFECT_UNKNOWN, 0, 0);
    return AGENT_OK;
}

LONG AgentSessionStart(struct AgentSession *s, struct AgentAttachment *by,
                       const UBYTE *id, ULONG id_bytes, ULONG *run)
{
    if (!run)
        return AGENT_INVALID;
    *run = 0;
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    if (!attachment_valid(s, by))
        return AGENT_INVALID;
    if (by && !(by->rights & AGENT_RIGHT_START))
        return AGENT_DENIED;
    if (open_interrupts(s, 0))
        return AGENT_SESSION_INTERRUPTED;
    if (s->complete)
        return AGENT_ACHIEVED;
    return create_run(s, by, id, id_bytes, 0, run);
}

static void finish_resumed(struct AgentSession *s, const struct SessionRun *r)
{
    for (ULONG i = 0; i < s->limits.interrupts; i++) {
        struct SessionInterrupt *in = &s->ints[i];
        if (in->serial && in->state == AGENT_INT_CONSUMING && in->resume_run == r->serial) {
            in->state = AGENT_INT_CONSUMED;
            in->resume_outcome = (LONG)r->outcome;
            emit(s, AGENT_SE_INTERRUPT, r->serial, in->serial, (LONG)in->state,
                 AGENT_EFFECT_UNKNOWN, 0, 0);
        }
    }
}

static void settle(struct AgentSession *s, struct SessionRun *r)
{
    if (r->state != AGENT_RUN_CLOSING || pending(r))
        return;
    r->state = AGENT_RUN_FINISHED;
    emit(s, AGENT_SE_RUN_FINISHED, r->serial, 0, (LONG)r->outcome, AGENT_EFFECT_UNKNOWN,
         r->code, r->flags);
    finish_resumed(s, r);
}

static BOOL tracked(const struct AgentSession *s, ULONG id)
{
    for (ULONG i = 0; i < s->limits.runs; i++)
        for (ULONG j = 0; s->runs[i].serial && j < s->runs[i].count; j++)
            if (s->runs[i].ops[j].id == id && !s->runs[i].ops[j].quiescent)
                return TRUE;
    return FALSE;
}

static void add_op(struct AgentSession *s, struct SessionRun *r, ULONG id, BOOL owned,
                   ULONG source)
{
    r->ops[r->count++] = (struct SessionOp){.id = id, .outcome = AGENT_PENDING,
                                            .effect = AGENT_EFFECT_UNKNOWN, .owned = owned,
                                            .source = (UBYTE)source};
    emit(s, AGENT_SE_OPERATION, r->serial, id, AGENT_PENDING, AGENT_EFFECT_UNKNOWN, 0, 0);
}

LONG AgentSessionSubmit(struct AgentSession *s, ULONG run,
                        const struct AgentObservation *observation, ULONG *operation)
{
    if (!operation)
        return AGENT_INVALID;
    *operation = 0;
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    struct SessionRun *r = find_run(s, run);
    if (!r || r->state != AGENT_RUN_ACTIVE || !observation)
        return AGENT_INVALID;
    if (r->count == s->limits.operations)
        return AGENT_FULL;
    ULONG id;
    s->busy = TRUE;
    status = AgentAsyncSubmit(s->member, observation, &id);
    s->busy = FALSE;
    if (status == AGENT_ACHIEVED && !s->complete) {
        s->complete = TRUE;
        emit(s, AGENT_SE_COMPLETE, run, 0, AGENT_ACHIEVED, AGENT_EFFECT_UNKNOWN, 0, 0);
    }
    if (status == AGENT_PENDING) {
        add_op(s, r, id, TRUE, 0);
        *operation = id;
    }
    return status;
}

static BOOL source_live(const struct AgentSession *s, ULONG source)
{
    return source && source <= s->limits.sources && s->sources[source - 1].kind;
}

static LONG track(struct AgentSession *s, ULONG run, ULONG operation, ULONG source)
{
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    if (source && !source_live(s, source))
        return AGENT_INVALID;
    struct SessionRun *r = find_run(s, run);
    struct AgentAsyncResult result;
    if (!r || r->state != AGENT_RUN_ACTIVE || tracked(s, operation))
        return AGENT_INVALID;
    if (r->count == s->limits.operations)
        return AGENT_FULL;
    status = AgentAsyncInspect(s->context, operation, &result);
    if (status != AGENT_OK)
        return status;
    add_op(s, r, operation, FALSE, source);
    return AGENT_OK;
}

LONG AgentSessionTrack(struct AgentSession *s, ULONG run, ULONG operation)
{
    return track(s, run, operation, 0);
}

LONG AgentSessionTrackOutput(struct AgentSession *s, ULONG run, ULONG operation, ULONG source)
{
    if (!source)
        return s && s->owner != FindTask(NULL) ? AGENT_WRONG_TASK : AGENT_INVALID;
    return track(s, run, operation, source);
}

LONG AgentSessionAddSource(struct AgentSession *s, ULONG kind, AgentSessionCounter counter,
                           APTR data, ULONG *source)
{
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    if (!source || !counter || !kind || kind > AGENT_OUTPUT_MAX)
        return AGENT_INVALID;
    *source = 0;
    for (ULONG i = 0; i < s->limits.sources; i++)
        if (!s->sources[i].kind) {
            s->sources[i] = (struct SessionSource){kind, counter, data, NULL};
            *source = i + 1;
            return AGENT_OK;
        }
    return AGENT_FULL;
}

LONG AgentSessionRemoveSource(struct AgentSession *s, ULONG source)
{
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    if (!source_live(s, source))
        return AGENT_INVALID;
    /* Retained runs keep resolving their operations' kind through it. */
    for (ULONG i = 0; i < s->limits.runs; i++)
        for (ULONG j = 0; s->runs[i].serial && j < s->runs[i].count; j++)
            if (s->runs[i].ops[j].source == source)
                return AGENT_BUSY;
    s->sources[source - 1] = (struct SessionSource){0};
    return AGENT_OK;
}

LONG AgentSessionSourceConsumer(struct AgentSession *s, ULONG source, AgentSessionConsumer consumer)
{
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    if (!source_live(s, source))
        return AGENT_INVALID;
    s->sources[source - 1].consumer = consumer;
    return AGENT_OK;
}

static struct SessionCursor *hold_of(struct AgentAttachment *a, ULONG run, ULONG operation)
{
    for (ULONG j = 0; j < a->session->limits.cursors; j++)
        if (a->holds[j].live && a->holds[j].run == run && a->holds[j].operation == operation)
            return &a->holds[j];
    return NULL;
}

LONG AgentSessionHold(struct AgentAttachment *a, ULONG run, ULONG operation)
{
    if (!a || !a->live)
        return AGENT_INVALID;
    struct AgentSession *s = a->session;
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    if (!(a->rights & AGENT_RIGHT_HOLD_OUTPUT))
        return AGENT_DENIED;
    if (a->revoked)
        return AGENT_LOST;
    struct SessionRun *r;
    struct SessionOp *op = find_op(s, run, operation, &r);
    if (!op || !op->source || !s->sources[op->source - 1].consumer || hold_of(a, run, operation))
        return AGENT_INVALID;
    for (ULONG j = 0; j < s->limits.cursors; j++)
        if (!a->holds[j].live) {
            a->holds[j] = (struct SessionCursor){run, operation, op->released, TRUE};
            return AGENT_OK;
        }
    return AGENT_FULL;
}

LONG AgentSessionUnhold(struct AgentAttachment *a, ULONG run, ULONG operation)
{
    if (!a || !a->live)
        return AGENT_INVALID;
    struct AgentSession *s = a->session;
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    struct SessionCursor *c = hold_of(a, run, operation);
    struct SessionRun *r;
    struct SessionOp *op = find_op(s, run, operation, &r);
    if (!c)
        return a->revoked ? AGENT_LOST : AGENT_INVALID;
    c->live = FALSE;
    return op ? advance(s, run, op) : AGENT_OK;
}

LONG AgentSessionAck(struct AgentSession *s, struct AgentAttachment *by, ULONG run,
                     ULONG operation, ULONG position)
{
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    if (!attachment_valid(s, by))
        return AGENT_INVALID;
    struct SessionRun *r;
    struct SessionOp *op = find_op(s, run, operation, &r);
    if (!op || !op->source || position > op->output)
        return AGENT_INVALID;
    ULONG *at = &op->owner_position;
    if (by) {
        struct SessionCursor *c = hold_of(by, run, operation);
        if (!c)
            return by->revoked ? AGENT_LOST : AGENT_INVALID;
        at = &c->position;
    }
    if (position <= *at)
        return AGENT_OK;
    *at = position;
    return advance(s, run, op);
}

LONG AgentSessionRevoke(struct AgentSession *s, struct AgentAttachment *a)
{
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    if (!a || !a->live || a->session != s)
        return AGENT_INVALID;
    a->revoked = TRUE;
    drop_holds(s, a);
    return AGENT_OK;
}

static void close_interrupts(struct AgentSession *s, ULONG run, ULONG state)
{
    for (ULONG i = 0; i < s->limits.interrupts; i++) {
        struct SessionInterrupt *in = &s->ints[i];
        if (in->serial && in->run == run && in->state == AGENT_INT_OPEN) {
            in->state = state;
            emit(s, AGENT_SE_INTERRUPT, run, in->serial, (LONG)state, AGENT_EFFECT_UNKNOWN, 0, 0);
        }
    }
}

LONG AgentSessionComplete(struct AgentSession *s, ULONG run, ULONG outcome, LONG code)
{
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    struct SessionRun *r = find_run(s, run);
    if (!r || r->state != AGENT_RUN_ACTIVE)
        return AGENT_INVALID;
    ULONG open = open_interrupts(s, run);
    if ((outcome == AGENT_RUN_SUCCESS && open) || (outcome == AGENT_RUN_INTERRUPT && !open) ||
        (outcome != AGENT_RUN_SUCCESS && outcome != AGENT_RUN_INTERRUPT &&
         outcome != AGENT_RUN_ERROR))
        return AGENT_INVALID;
    if (outcome == AGENT_RUN_ERROR)
        close_interrupts(s, run, AGENT_INT_WITHDRAWN);
    r->state = AGENT_RUN_CLOSING;
    r->outcome = outcome;
    r->code = code;
    emit(s, AGENT_SE_RUN_CLOSING, run, 0, (LONG)outcome, AGENT_EFFECT_UNKNOWN, code, 0);
    settle(s, r);
    return AGENT_OK;
}

LONG AgentSessionCancel(struct AgentSession *s, struct AgentAttachment *by, ULONG run)
{
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    struct SessionRun *r = find_run(s, run);
    if (!r || !attachment_valid(s, by))
        return AGENT_INVALID;
    if (by && !(by->rights & AGENT_RIGHT_CANCEL_ANY) &&
        !((by->rights & AGENT_RIGHT_CANCEL_OWN) && r->starter == by->serial))
        return AGENT_DENIED;
    if (r->state == AGENT_RUN_FINISHED || r->outcome == AGENT_RUN_CANCELLED)
        return AGENT_TOO_LATE;
    for (ULONG i = 0; i < r->count; i++)
        if (!r->ops[i].quiescent)
            AgentAsyncCancel(s->context, r->ops[i].id); /* TOO_LATE and released are fine */
    close_interrupts(s, run, AGENT_INT_WITHDRAWN);
    r->state = AGENT_RUN_CLOSING;
    r->outcome = AGENT_RUN_CANCELLED;
    r->code = 0;
    emit(s, AGENT_SE_RUN_CLOSING, run, 0, AGENT_RUN_CANCELLED, AGENT_EFFECT_UNKNOWN, 0, 0);
    settle(s, r);
    return AGENT_OK;
}

static BOOL retained(struct AgentSession *s, ULONG serial)
{
    return serial && find_run(s, serial);
}

LONG AgentSessionRelease(struct AgentSession *s, ULONG run)
{
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    struct SessionRun *r = find_run(s, run);
    if (!r)
        return AGENT_INVALID;
    if (r->state != AGENT_RUN_FINISHED)
        return AGENT_BUSY;
    r->serial = 0;
    /* Released output has no reader positions left. */
    for (ULONG i = 0; i < s->limits.attachments; i++)
        for (ULONG j = 0; j < s->limits.cursors; j++)
            if (s->atts[i].holds[j].live && s->atts[i].holds[j].run == run)
                s->atts[i].holds[j].live = FALSE;
    for (ULONG i = 0; i < s->limits.interrupts; i++) {
        struct SessionInterrupt *in = &s->ints[i];
        if (in->serial && in->state != AGENT_INT_OPEN && in->state != AGENT_INT_CONSUMING &&
            !retained(s, in->run) && !retained(s, in->resume_run))
            in->serial = 0;
    }
    emit(s, AGENT_SE_RUN_RELEASED, run, 0, 0, AGENT_EFFECT_UNKNOWN, 0, 0);
    return AGENT_OK;
}

LONG AgentSessionInterrupt(struct AgentSession *s, ULONG run, const UBYTE *id, ULONG id_bytes,
                           ULONG reason, ULONG expiry, ULONG *interrupt)
{
    if (!interrupt)
        return AGENT_INVALID;
    *interrupt = 0;
    LONG status = entry(s, FALSE); /* allowed from a strategy callback */
    if (status != AGENT_OK)
        return status;
    struct SessionRun *r = find_run(s, run);
    if (!r || r->state != AGENT_RUN_ACTIVE || id_bytes > s->limits.id_bytes ||
        (id_bytes && (!id || find_interrupt(s, id, id_bytes))))
        return AGENT_INVALID;
    if (s->next_interrupt == ~(ULONG)0)
        return AGENT_EXHAUSTED;
    for (ULONG i = 0; i < s->limits.interrupts; i++) {
        struct SessionInterrupt *in = &s->ints[i];
        if (in->serial)
            continue;
        UBYTE *ib = in->id, *pb = in->payload;
        *in = (struct SessionInterrupt){.serial = ++s->next_interrupt, .run = run,
                                 .state = AGENT_INT_OPEN, .reason = reason, .expiry = expiry,
                                 .state_version = s->state_version, .id = ib, .payload = pb};
        if (id_bytes) {
            copy(in->id, id, id_bytes);
            in->id_bytes = id_bytes;
        } else {
            in->id_bytes = decimal(in->id, 'i', in->serial);
        }
        *interrupt = in->serial;
        emit(s, AGENT_SE_INTERRUPT, run, in->serial, AGENT_INT_OPEN, AGENT_EFFECT_UNKNOWN, 0, 0);
        return AGENT_OK;
    }
    return AGENT_FULL;
}

static BOOL answer_matches(const struct SessionInterrupt *in, const struct AgentSessionAnswer *a)
{
    return in->answer == a->status && in->payload_bytes == a->payload_bytes &&
           same(in->payload, a->payload, a->payload_bytes);
}

LONG AgentSessionResume(struct AgentSession *s, struct AgentAttachment *by,
                        const UBYTE *id, ULONG id_bytes,
                        const struct AgentSessionAnswer *answers, ULONG count,
                        ULONG now, ULONG *run)
{
    if (!run)
        return AGENT_INVALID;
    *run = 0;
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    if (!attachment_valid(s, by) || !answers || !count || count > s->limits.interrupts)
        return AGENT_INVALID;
    if (by && !(by->rights & AGENT_RIGHT_RESUME))
        return AGENT_DENIED;

    struct SessionInterrupt *found[MAX_INTERRUPTS];
    for (ULONG i = 0; i < count; i++) {
        const struct AgentSessionAnswer *a = &answers[i];
        if ((a->status != AGENT_ANSWER_RESOLVED && a->status != AGENT_ANSWER_CANCELLED) ||
            a->payload_bytes > s->limits.answer_bytes || (a->payload_bytes && !a->payload) ||
            (a->status == AGENT_ANSWER_CANCELLED && a->payload_bytes) || !a->interrupt_id)
            return AGENT_INVALID;
        found[i] = find_interrupt(s, a->interrupt_id, a->interrupt_id_bytes);
        if (!found[i] || found[i]->run != found[0]->run ||
            found[i]->state != found[0]->state || found[i]->resume_run != found[0]->resume_run)
            return AGENT_INVALID; /* unknown, mixed or forgotten: never executed */
        for (ULONG j = 0; j < i; j++)
            if (found[j] == found[i])
                return AGENT_INVALID;
    }
    ULONG raised = found[0]->run;

    if (found[0]->state == AGENT_INT_CONSUMING || found[0]->state == AGENT_INT_CONSUMED) {
        ULONG consumed = 0;
        for (ULONG i = 0; i < s->limits.interrupts; i++)
            consumed += s->ints[i].serial && s->ints[i].resume_run == found[0]->resume_run;
        if (consumed != count)
            return AGENT_DENIED;
        for (ULONG i = 0; i < count; i++)
            if (!answer_matches(found[i], &answers[i]))
                return AGENT_DENIED;
        *run = found[0]->resume_run;
        return AGENT_SESSION_DUPLICATE;
    }
    if (found[0]->state == AGENT_INT_EXPIRED)
        return AGENT_SESSION_EXPIRED;
    if (found[0]->state != AGENT_INT_OPEN)
        return AGENT_INVALID;
    if (count != open_interrupts(s, raised))
        return AGENT_INVALID; /* partial resume */
    for (ULONG i = 0; i < count; i++)
        if (found[i]->expiry && now >= found[i]->expiry) {
            close_interrupts(s, raised, AGENT_INT_EXPIRED);
            return AGENT_SESSION_EXPIRED;
        }
    if (!(s->limits.flags & AGENT_SESSION_ALLOW_STATE_CHANGE))
        for (ULONG i = 0; i < count; i++)
            if (found[i]->state_version != s->state_version)
                return AGENT_SESSION_STALE;

    status = create_run(s, by, id, id_bytes, raised, run);
    if (status != AGENT_OK)
        return status;
    for (ULONG i = 0; i < count; i++) {
        struct SessionInterrupt *in = found[i];
        in->state = AGENT_INT_CONSUMING;
        in->resume_run = *run;
        in->answer = answers[i].status;
        in->payload_bytes = answers[i].payload_bytes;
        copy(in->payload, answers[i].payload, answers[i].payload_bytes);
        emit(s, AGENT_SE_INTERRUPT, *run, in->serial, (LONG)in->state, AGENT_EFFECT_UNKNOWN, 0, 0);
    }
    return AGENT_OK;
}

LONG AgentSessionStateChanged(struct AgentSession *s, ULONG *version)
{
    LONG status = entry(s, FALSE);
    if (status != AGENT_OK)
        return status;
    if (s->state_version == ~(ULONG)0)
        return AGENT_EXHAUSTED;
    s->state_version++;
    if (version)
        *version = s->state_version;
    emit(s, AGENT_SE_STATE, 0, s->state_version, 0, AGENT_EFFECT_UNKNOWN, 0, 0);
    return AGENT_OK;
}

static void quiesce(struct AgentSession *s, struct SessionRun *r, struct SessionOp *op, LONG outcome,
                    enum AgentEffect effect)
{
    op->quiescent = TRUE;
    op->outcome = outcome;
    op->effect = effect;
    if (effect == AGENT_EFFECT_UNKNOWN)
        r->flags |= AGENT_RUN_UNKNOWN_EFFECT;
    else if (effect == AGENT_EFFECT_APPLIED)
        r->flags |= AGENT_RUN_APPLIED_EFFECT;
    emit(s, AGENT_SE_OPERATION, r->serial, op->id, outcome, effect, 0, 0);
}

static LONG observe_output(struct AgentSession *s, struct SessionRun *r, struct SessionOp *op)
{
    ULONG count = op->output;
    s->busy = TRUE; /* the counter may read the session, not change it */
    const struct SessionSource *src = &s->sources[op->source - 1];
    LONG status = src->counter(src->data, op->id, &count);
    s->busy = FALSE;
    if (status != AGENT_OK)
        return status;
    if (count < op->output || count > 0x7fffffffUL)
        return AGENT_INVALID;
    if (count > op->output) {
        op->output = count;
        emit(s, AGENT_SE_OUTPUT, r->serial, op->id, (LONG)op->source, AGENT_EFFECT_UNKNOWN,
             (LONG)count, src->kind);
    }
    return AGENT_OK;
}

LONG AgentSessionPump(struct AgentSession *s)
{
    LONG status = entry(s, TRUE);
    if (status != AGENT_OK)
        return status;
    struct AgentEvent event;
    struct AgentEventCursor cursor;
    while ((status = AgentAsyncEvents(s->pin, &event, &cursor)) == AGENT_OK)
        ;
    if (status != AGENT_EMPTY && status != AGENT_LOST)
        return status;
    if (status == AGENT_LOST && (AgentAsyncEvents(s->pin, NULL, &cursor) != AGENT_OK ||
                                 AgentAsyncResync(s->pin, &cursor) != AGENT_OK))
        return AGENT_FAILED_UNKNOWN_EFFECT;

    for (ULONG i = 0; i < s->limits.runs; i++) {
        struct SessionRun *r = &s->runs[i];
        if (!r->serial || r->state == AGENT_RUN_FINISHED)
            continue;
        for (ULONG j = 0; j < r->count; j++) {
            struct SessionOp *op = &r->ops[j];
            struct AgentAsyncResult result;
            if (op->quiescent)
                continue;
            status = AgentAsyncInspect(s->context, op->id, &result);
            if (status == AGENT_INVALID) {
                /* Released by its owner; the layer never saw it settle. */
                quiesce(s, r, op, AGENT_FAILED_UNKNOWN_EFFECT, AGENT_EFFECT_UNKNOWN);
                continue;
            }
            if (status != AGENT_OK)
                return status;
            if (op->source) {
                /* Read before quiescence: output precedes the final events. */
                status = observe_output(s, r, op);
                if (status != AGENT_OK)
                    return status;
            }
            if (!result.quiescent)
                continue;
            quiesce(s, r, op, result.outcome, result.effect);
            if (op->owned && AgentAsyncRelease(s->context, op->id) != AGENT_OK)
                return AGENT_FAILED_UNKNOWN_EFFECT;
        }
        settle(s, r);
    }
    return AGENT_OK;
}

LONG AgentSessionSnapshot(struct AgentSession *s, struct AgentSessionSnapshot *out)
{
    LONG status = entry(s, FALSE);
    if (status != AGENT_OK)
        return status;
    if (!out)
        return AGENT_INVALID;
    *out = (struct AgentSessionSnapshot){.sequence = s->sequence,
        .state_version = s->state_version, .open_interrupts = open_interrupts(s, 0),
        .complete = s->complete};
    for (ULONG i = 0; i < s->limits.runs; i++)
        out->runs += s->runs[i].serial != 0;
    for (ULONG i = 0; i < s->limits.interrupts; i++)
        out->interrupts += s->ints[i].serial != 0;
    return AGENT_OK;
}

static void run_info(const struct SessionRun *r, struct AgentRunInfo *out)
{
    *out = (struct AgentRunInfo){r->serial, r->state, r->outcome, r->code, r->flags, r->count,
                                 pending(r), r->resumed, r->starter, r->id, r->id_bytes};
}

LONG AgentSessionRunAt(struct AgentSession *s, UQUAD sequence, ULONG index,
                       struct AgentRunInfo *out)
{
    LONG status = entry(s, FALSE);
    if (status != AGENT_OK)
        return status;
    if (!out)
        return AGENT_INVALID;
    if (sequence != s->sequence)
        return AGENT_SESSION_STALE;
    for (ULONG i = 0; i < s->limits.runs; i++)
        if (s->runs[i].serial && !index--) {
            run_info(&s->runs[i], out);
            return AGENT_OK;
        }
    return AGENT_EMPTY;
}

LONG AgentSessionOperationAt(struct AgentSession *s, UQUAD sequence, ULONG run, ULONG index,
                             struct AgentOperationInfo *out)
{
    LONG status = entry(s, FALSE);
    if (status != AGENT_OK)
        return status;
    struct SessionRun *r = find_run(s, run);
    if (!r || !out)
        return AGENT_INVALID;
    if (sequence != s->sequence)
        return AGENT_SESSION_STALE;
    if (index >= r->count)
        return AGENT_EMPTY;
    const struct SessionOp *op = &r->ops[index];
    *out = (struct AgentOperationInfo){op->id, op->source,
        op->source ? s->sources[op->source - 1].kind : 0, op->output, op->outcome, op->effect,
        op->quiescent, op->owned, op->released, holders(s, run, op->id)};
    return AGENT_OK;
}

LONG AgentSessionRunInfo(struct AgentSession *s, ULONG run, struct AgentRunInfo *out)
{
    LONG status = entry(s, FALSE);
    if (status != AGENT_OK)
        return status;
    struct SessionRun *r = find_run(s, run);
    if (!r || !out)
        return AGENT_INVALID;
    run_info(r, out);
    return AGENT_OK;
}

LONG AgentSessionInterruptAt(struct AgentSession *s, UQUAD sequence, ULONG index,
                             struct AgentInterruptInfo *out)
{
    LONG status = entry(s, FALSE);
    if (status != AGENT_OK)
        return status;
    if (!out)
        return AGENT_INVALID;
    if (sequence != s->sequence)
        return AGENT_SESSION_STALE;
    for (ULONG i = 0; i < s->limits.interrupts; i++) {
        const struct SessionInterrupt *in = &s->ints[i];
        if (in->serial && !index--) {
            *out = (struct AgentInterruptInfo){in->serial, in->run, in->state, in->reason,
                in->expiry, in->state_version, in->resume_run, in->resume_outcome, in->answer,
                in->id, in->id_bytes, in->payload, in->payload_bytes};
            return AGENT_OK;
        }
    }
    return AGENT_EMPTY;
}

LONG AgentSessionNext(struct AgentAttachment *a, struct AgentSessionEvent *event)
{
    if (!a || !a->live || !event)
        return AGENT_INVALID;
    struct AgentSession *s = a->session;
    LONG status = entry(s, FALSE);
    if (status != AGENT_OK)
        return status;
    if (a->cursor == s->sequence)
        return AGENT_EMPTY;
    UQUAD depth = s->limits.events;
    UQUAD oldest = s->sequence > depth ? s->sequence - depth + 1 : 1;
    if (a->cursor + 1 < oldest)
        return AGENT_LOST;
    *event = s->ring[a->cursor % depth];
    a->cursor++;
    return AGENT_OK;
}

LONG AgentSessionResync(struct AgentAttachment *a, UQUAD sequence)
{
    if (!a || !a->live)
        return AGENT_INVALID;
    LONG status = entry(a->session, FALSE);
    if (status != AGENT_OK)
        return status;
    if (sequence != a->session->sequence)
        return AGENT_SESSION_STALE;
    a->cursor = sequence;
    return AGENT_OK;
}
