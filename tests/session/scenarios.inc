/* SE1 session scenarios shared by the Linux-host model (host.c) and the
 * native AROS client (client.c). The including file provides the Exec
 * environment and three hooks:
 *   platform_balance()        all memory returned after teardown
 *   platform_other_task(fn)   run fn on a different Exec task and wait
 *   platform_scenario(name)   called after each scenario (measurements)
 */
/* ---- application under test ---- */

enum { ACT = 1, ACHIEVE = 2, ASK = 3 };

struct App {
    struct AgentAsync *context;
    struct MsgPort *port;
    struct Agent *agent;
    struct AgentSession *session;
    ULONG run;          /* run on whose behalf the next submit is made */
    unsigned invoked;   /* work packets the provider received */
    BOOL reenter;
};
static struct App app;

static enum AgentDecision decide(APTR data, const struct AgentObservation *o,
                                 struct AgentAction *a)
{
    (void)data;
    if (o->kind == ACHIEVE)
        return AGENT_SATISFIED;
    if (o->kind == ASK) {
        ULONG interrupt;
        /* A strategy may raise an interrupt from its callback. */
        assert(AgentSessionInterrupt(app.session, app.run, NULL, 0, 7, 0, &interrupt) == AGENT_OK);
        return AGENT_NO_ACTION;
    }
    *a = (struct AgentAction){1, o->value};
    return AGENT_PROPOSE;
}

static BOOL validate(APTR data, const struct AgentAction *a)
{
    (void)data;
    return a->capability == 1;
}

/* Authorization reads the session; a UI answer alone authorizes nothing. */
static BOOL authorize(APTR data, const struct AgentAction *a)
{
    (void)data;
    if (app.reenter) {
        ULONG op;
        struct AgentObservation o = {ACT, 1};
        assert(AgentSessionSubmit(app.session, app.run, &o, &op) == AGENT_BUSY);
        assert(AgentSessionPump(app.session) == AGENT_BUSY);
        assert(AgentSessionClose(app.session) == AGENT_BUSY);
    }
    struct AgentRunInfo info;
    assert(AgentSessionRunInfo(app.session, app.run, &info) == AGENT_OK);
    if (!info.resumed)
        return a->argument > 0;
    struct AgentSessionSnapshot snap;
    struct AgentInterruptInfo in;
    assert(AgentSessionSnapshot(app.session, &snap) == AGENT_OK);
    for (ULONG i = 0; AgentSessionInterruptAt(app.session, snap.sequence, i, &in) == AGENT_OK; i++)
        if (in.resume_run == app.run)
            return in.answer == AGENT_ANSWER_RESOLVED && in.payload_bytes == 3 &&
                   !memcmp(in.payload, "yes", 3);
    return FALSE;
}

static struct AgentPacket *take(void)
{
    struct AgentPacket *p = (struct AgentPacket *)GetMsg(app.port);
    if (p && p->kind == AGENT_WORK)
        app.invoked++;
    return p;
}

static void reply(struct AgentPacket *p, enum AgentEffect effect)
{
    p->effect = effect;
    p->value = 42;
    ReplyMsg(&p->message);
}

static void pump(void)
{
    while (AgentAsyncPump(app.context, 8) == AGENT_MORE)
        ;
    assert(AgentSessionPump(app.session) == AGENT_OK);
}

static const struct AgentSessionLimits LIMITS = {8, 4, 3, 64, 8, 16, 16, 0, 2, 2};

static void setup(ULONG events)
{
    struct AgentAsyncLimits al = {16, 2, 1, 2, 4, 0, 0};
    memset(&app, 0, sizeof app);
    assert(AgentAsyncOpen(&al, &app.context) == AGENT_OK);
    app.port = CreateMsgPort();
    assert(AgentAsyncBind(app.context, app.port, 8) == AGENT_OK);
    struct AgentConfig config = {.objective = AGENT_MAINTENANCE, .decide = decide,
        .capability = 1, .validate = validate, .authorize = authorize};
    assert(AgentAsyncCreate(app.context, app.port, &config, 8, &app.agent) == AGENT_OK);
    struct AgentSessionLimits l = LIMITS;
    l.events = events;
    assert(AgentSessionOpen(app.context, app.agent, &l, &app.session) == AGENT_OK);
}

static void teardown(void)
{
    struct AgentRunInfo info;
    struct AgentSessionSnapshot snap;
    assert(AgentSessionSnapshot(app.session, &snap) == AGENT_OK);
    while (AgentSessionRunAt(app.session, snap.sequence, 0, &info) == AGENT_OK) {
        assert(AgentSessionRelease(app.session, info.serial) == AGENT_OK);
        assert(AgentSessionSnapshot(app.session, &snap) == AGENT_OK);
    }
    assert(AgentSessionClose(app.session) == AGENT_OK);
    assert(AgentAsyncEnd(app.agent, TRUE) == AGENT_OK);
    assert(AgentAsyncBind(app.context, app.port, 0) == AGENT_OK);
    assert(AgentAsyncClose(app.context) == AGENT_OK);
    DeleteMsgPort(app.port);
    platform_balance();
}

static LONG submit(ULONG run, ULONG kind, LONG value, ULONG *op)
{
    struct AgentObservation o = {kind, value};
    app.run = run;
    return AgentSessionSubmit(app.session, run, &o, op);
}

static ULONG start(struct AgentAttachment *by, const char *id)
{
    ULONG run;
    assert(AgentSessionStart(app.session, by, (const UBYTE *)id, id ? strlen(id) : 0, &run) ==
           AGENT_OK);
    return run;
}

static void finish_success(ULONG run)
{
    assert(AgentSessionComplete(app.session, run, AGENT_RUN_SUCCESS, 0) == AGENT_OK);
}

/* 1: attach mid-run, correlated events, consistent snapshot, harmless detach. */
static void attach_observe_detach(void)
{
    setup(64);
    ULONG run = start(NULL, "run-1"), op;
    assert(submit(run, ACT, 1, &op) == AGENT_PENDING);

    struct AgentAttachment *watcher;
    struct AgentSessionSnapshot snap;
    struct AgentRunInfo info;
    assert(AgentSessionAttach(app.session, 0, &watcher) == AGENT_OK);
    assert(AgentSessionSnapshot(app.session, &snap) == AGENT_OK && snap.runs == 1);
    assert(AgentSessionRunAt(app.session, snap.sequence, 0, &info) == AGENT_OK);
    assert(info.serial == run && info.pending == 1 && info.id_bytes == 5 &&
           !memcmp(info.id, "run-1", 5));
    assert(AgentSessionResync(watcher, snap.sequence) == AGENT_OK);

    reply(take(), AGENT_EFFECT_APPLIED);
    pump();
    finish_success(run);

    struct AgentSessionEvent e;
    UQUAD seq = snap.sequence;
    assert(AgentSessionNext(watcher, &e) == AGENT_OK && e.sequence == ++seq &&
           e.kind == AGENT_SE_OPERATION && e.run == run && e.detail == op &&
           e.outcome == AGENT_APPLIED && e.effect == AGENT_EFFECT_APPLIED);
    assert(AgentSessionNext(watcher, &e) == AGENT_OK && e.sequence == ++seq &&
           e.kind == AGENT_SE_RUN_CLOSING);
    assert(AgentSessionNext(watcher, &e) == AGENT_OK && e.sequence == ++seq &&
           e.kind == AGENT_SE_RUN_FINISHED && e.outcome == AGENT_RUN_SUCCESS &&
           e.flags == AGENT_RUN_APPLIED_EFFECT);
    assert(AgentSessionNext(watcher, &e) == AGENT_EMPTY);

    /* Snapshot reads refuse a moved sequence. */
    assert(AgentSessionRunAt(app.session, snap.sequence, 0, &info) == AGENT_SESSION_STALE);

    /* Detach during a live run cancels nothing. */
    ULONG run2 = start(NULL, NULL), op2;
    assert(submit(run2, ACT, 1, &op2) == AGENT_PENDING);
    assert(AgentSessionDetach(watcher) == AGENT_OK);
    assert(AgentSessionDetach(watcher) == AGENT_INVALID);
    struct AgentPacket *p = take();
    assert(p && p->kind == AGENT_WORK && !GetMsg(app.port)); /* no cancel packet */
    reply(p, AGENT_EFFECT_APPLIED);
    pump();
    assert(AgentSessionRunInfo(app.session, run2, &info) == AGENT_OK &&
           info.state == AGENT_RUN_ACTIVE && info.pending == 0 &&
           info.id_bytes == 2 && !memcmp(info.id, "r2", 2));
    finish_success(run2);
    teardown();
    puts("PASS attach mid-run, correlated events, snapshot consistency, detach without cancel");
    platform_scenario("attach mid-run, correlated events, snaps");
}

/* 2: cancellation rights, cancelled after quiescence, effect reported. */
static void cancel_rights(void)
{
    setup(64);
    struct AgentAttachment *a, *b;
    assert(AgentSessionAttach(app.session, AGENT_RIGHT_START | AGENT_RIGHT_CANCEL_OWN, &a) ==
           AGENT_OK);
    assert(AgentSessionAttach(app.session, AGENT_RIGHT_START | AGENT_RIGHT_CANCEL_OWN, &b) ==
           AGENT_OK);
    struct AgentAttachment *observer;
    assert(AgentSessionAttach(app.session, 0, &observer) == AGENT_OK);
    ULONG run;
    assert(AgentSessionStart(app.session, observer, NULL, 0, &run) == AGENT_DENIED);

    ULONG ra = start(a, "a"), rb = start(b, "b"), opa, opb;
    assert(submit(ra, ACT, 1, &opa) == AGENT_PENDING);
    assert(submit(rb, ACT, 1, &opb) == AGENT_PENDING);
    struct AgentPacket *wa = take(), *wb = take();

    assert(AgentSessionCancel(app.session, b, ra) == AGENT_DENIED);
    assert(AgentSessionCancel(app.session, a, ra) == AGENT_OK);
    assert(AgentSessionCancel(app.session, a, ra) == AGENT_TOO_LATE);
    struct AgentPacket *cancel = take();
    assert(cancel && cancel->kind == AGENT_CANCEL && cancel->id == opa);
    ReplyMsg(&cancel->message);
    pump();

    /* D2 terminal is cancelled, but the work is still held: not finished. */
    struct AgentRunInfo info;
    assert(AgentSessionRunInfo(app.session, ra, &info) == AGENT_OK &&
           info.state == AGENT_RUN_CLOSING && info.pending == 1);
    reply(wa, AGENT_EFFECT_APPLIED); /* late effect after cancel */
    pump();
    assert(AgentSessionRunInfo(app.session, ra, &info) == AGENT_OK &&
           info.state == AGENT_RUN_FINISHED && info.outcome == AGENT_RUN_CANCELLED &&
           info.flags == AGENT_RUN_APPLIED_EFFECT);

    /* Unknown effect is reported, never turned into success. */
    reply(wb, AGENT_EFFECT_UNKNOWN);
    pump();
    finish_success(rb);
    assert(AgentSessionRunInfo(app.session, rb, &info) == AGENT_OK &&
           info.flags == AGENT_RUN_UNKNOWN_EFFECT);
    assert(AgentSessionDetach(a) == AGENT_OK && AgentSessionDetach(b) == AGENT_OK &&
           AgentSessionDetach(observer) == AGENT_OK);
    teardown();
    puts("PASS cancel rights, cancelled after quiescence, late and unknown effects reported");
    platform_scenario("cancel rights, cancelled after quiescenc");
}

/* 3: ring overflow, loss, snapshot resync, no gap or duplicate after S. */
static void overflow_resync(void)
{
    setup(4);
    struct AgentAttachment *w;
    struct AgentSessionEvent e;
    struct AgentSessionSnapshot snap;
    assert(AgentSessionAttach(app.session, 0, &w) == AGENT_OK);
    for (int i = 0; i < 6; i++)
        assert(AgentSessionStateChanged(app.session, NULL) == AGENT_OK);
    assert(AgentSessionNext(w, &e) == AGENT_LOST);
    assert(AgentSessionNext(w, &e) == AGENT_LOST); /* stays lost until resync */
    assert(AgentSessionSnapshot(app.session, &snap) == AGENT_OK && snap.state_version == 6);
    assert(AgentSessionResync(w, snap.sequence - 1) == AGENT_SESSION_STALE);
    assert(AgentSessionResync(w, snap.sequence) == AGENT_OK);
    for (int i = 0; i < 3; i++)
        assert(AgentSessionStateChanged(app.session, NULL) == AGENT_OK);
    for (UQUAD s = snap.sequence + 1; s <= snap.sequence + 3; s++)
        assert(AgentSessionNext(w, &e) == AGENT_OK && e.sequence == s &&
               e.kind == AGENT_SE_STATE && e.detail == (ULONG)(s - snap.sequence + 6));
    assert(AgentSessionNext(w, &e) == AGENT_EMPTY);
    assert(AgentSessionDetach(w) == AGENT_OK);
    teardown();
    puts("PASS ring overflow, loss, snapshot resync without gap or duplicate");
    platform_scenario("ring overflow, loss, snapshot resync wit");
}

static LONG resume(struct AgentAttachment *by, const char *id, const char *iid,
                   ULONG status, const char *payload, ULONG now, ULONG *run)
{
    struct AgentSessionAnswer a = {(const UBYTE *)iid, strlen(iid), status,
                                   (const UBYTE *)payload, payload ? strlen(payload) : 0};
    return AgentSessionResume(app.session, by, (const UBYTE *)id, id ? strlen(id) : 0,
                              &a, 1, now, run);
}

static ULONG interrupted_run(const char *id)
{
    ULONG run = start(NULL, id), op;
    assert(submit(run, ASK, 0, &op) == AGENT_IDLE); /* decide raised the interrupt */
    assert(AgentSessionComplete(app.session, run, AGENT_RUN_SUCCESS, 0) == AGENT_INVALID);
    assert(AgentSessionComplete(app.session, run, AGENT_RUN_INTERRUPT, 0) == AGENT_OK);
    return run;
}

/* 4: interrupt, resume, duplicate, refusal by the person. */
static void interrupt_resume(void)
{
    setup(64);
    struct AgentAttachment *ui, *viewer;
    assert(AgentSessionAttach(app.session, AGENT_RIGHT_START | AGENT_RIGHT_RESUME, &ui) ==
           AGENT_OK);
    assert(AgentSessionAttach(app.session, AGENT_RIGHT_START, &viewer) == AGENT_OK);
    ULONG first = interrupted_run("ask"), run, again, op;
    struct AgentSessionSnapshot snap;
    assert(AgentSessionSnapshot(app.session, &snap) == AGENT_OK && snap.open_interrupts == 1);

    /* Open interrupts block ordinary input; bad answers change nothing. */
    assert(AgentSessionStart(app.session, ui, NULL, 0, &run) == AGENT_SESSION_INTERRUPTED);
    assert(resume(viewer, "x", "i1", AGENT_ANSWER_RESOLVED, "yes", 0, &run) == AGENT_DENIED);
    assert(resume(ui, "x", "nope", AGENT_ANSWER_RESOLVED, "yes", 0, &run) == AGENT_INVALID);
    assert(resume(ui, "x", "i1", AGENT_ANSWER_CANCELLED, "yes", 0, &run) == AGENT_INVALID);
    assert(AgentSessionSnapshot(app.session, &snap) == AGENT_OK && snap.open_interrupts == 1);

    /* Approve: exactly one invocation for the consumed interrupt. */
    unsigned before = app.invoked;
    assert(resume(ui, "go", "i1", AGENT_ANSWER_RESOLVED, "yes", 0, &run) == AGENT_OK);
    ULONG go = run;
    assert(submit(run, ACT, 1, &op) == AGENT_PENDING);
    reply(take(), AGENT_EFFECT_APPLIED);
    pump();
    finish_success(run);
    assert(app.invoked == before + 1);
    struct AgentRunInfo info;
    assert(AgentSessionRunInfo(app.session, run, &info) == AGENT_OK && info.resumed == first &&
           info.outcome == AGENT_RUN_SUCCESS);

    /* Identical resume returns the original run and invokes nothing;
     * a different answer after consumption is refused. */
    assert(resume(ui, "go2", "i1", AGENT_ANSWER_RESOLVED, "yes", 0, &again) ==
           AGENT_SESSION_DUPLICATE && again == go);
    assert(resume(ui, "go3", "i1", AGENT_ANSWER_RESOLVED, "no!", 0, &again) == AGENT_DENIED &&
           again == 0);
    assert(app.invoked == before + 1);

    /* Refusal by the person: authorize denies, nothing is invoked. */
    interrupted_run("ask2");
    assert(resume(ui, "deny", "i2", AGENT_ANSWER_RESOLVED, "nah", 0, &run) == AGENT_OK);
    assert(submit(run, ACT, 1, &op) == AGENT_DENIED);
    finish_success(run);
    assert(app.invoked == before + 1);

    /* Records outlive neither their runs: a forgotten interrupt is refused. */
    assert(AgentSessionRelease(app.session, first) == AGENT_OK);
    assert(AgentSessionRelease(app.session, go) == AGENT_OK);
    assert(resume(ui, "go4", "i1", AGENT_ANSWER_RESOLVED, "yes", 0, &run) == AGENT_INVALID);
    assert(app.invoked == before + 1);
    assert(AgentSessionDetach(ui) == AGENT_OK && AgentSessionDetach(viewer) == AGENT_OK);
    teardown();
    puts("PASS interrupt and resume: rights, one invocation, duplicate, refusal, forgotten record");
    platform_scenario("interrupt and resume: rights, one invoca");
}

/* 5: expiry, partial resume and a state change since the interrupt. */
static void expiry_partial_stale(void)
{
    setup(64);
    ULONG run, i1, i2;
    ULONG ex = start(NULL, "exp");
    assert(AgentSessionInterrupt(app.session, ex, (const UBYTE *)"e1", 2, 1, 100, &i1) ==
           AGENT_OK);
    assert(AgentSessionComplete(app.session, ex, AGENT_RUN_INTERRUPT, 0) == AGENT_OK);
    assert(resume(NULL, "late", "e1", AGENT_ANSWER_RESOLVED, "yes", 100, &run) ==
           AGENT_SESSION_EXPIRED);
    assert(resume(NULL, "late", "e1", AGENT_ANSWER_RESOLVED, "yes", 50, &run) ==
           AGENT_SESSION_EXPIRED);
    finish_success(start(NULL, "unblocked"));

    ULONG two = start(NULL, "two");
    assert(AgentSessionInterrupt(app.session, two, (const UBYTE *)"p1", 2, 1, 0, &i1) == AGENT_OK);
    assert(AgentSessionInterrupt(app.session, two, (const UBYTE *)"p1", 2, 1, 0, &i2) ==
           AGENT_INVALID);
    assert(AgentSessionInterrupt(app.session, two, (const UBYTE *)"p2", 2, 1, 0, &i2) == AGENT_OK);
    assert(AgentSessionComplete(app.session, two, AGENT_RUN_INTERRUPT, 0) == AGENT_OK);
    assert(resume(NULL, "half", "p1", AGENT_ANSWER_RESOLVED, "yes", 0, &run) == AGENT_INVALID);
    struct AgentSessionAnswer both[2] = {
        {(const UBYTE *)"p1", 2, AGENT_ANSWER_RESOLVED, (const UBYTE *)"yes", 3},
        {(const UBYTE *)"p2", 2, AGENT_ANSWER_CANCELLED, NULL, 0}};
    struct AgentSessionAnswer twice[2] = {both[0], both[0]};
    assert(AgentSessionResume(app.session, NULL, NULL, 0, twice, 2, 0, &run) == AGENT_INVALID);
    assert(AgentSessionStateChanged(app.session, NULL) == AGENT_OK);
    assert(AgentSessionResume(app.session, NULL, NULL, 0, both, 2, 0, &run) ==
           AGENT_SESSION_STALE);
    struct AgentSessionSnapshot snap;
    assert(AgentSessionSnapshot(app.session, &snap) == AGENT_OK && snap.open_interrupts == 2);

    /* The interrupted run has finished: cancelling it is too late. */
    assert(AgentSessionCancel(app.session, NULL, two) == AGENT_TOO_LATE);
    assert(AgentSessionStart(app.session, NULL, NULL, 0, &run) == AGENT_SESSION_INTERRUPTED);
    /* Close is allowed with open interrupts once every run has finished. */
    teardown();
    puts("PASS expiry, partial, duplicate-entry and stale resumes refused");
    platform_scenario("expiry, partial, duplicate-entry and sta");
}

/* 6: cancelling a closing interrupted run withdraws its interrupts. */
static void cancel_withdraws(void)
{
    setup(64);
    ULONG run = start(NULL, "w"), op, interrupt, next;
    assert(submit(run, ACT, 1, &op) == AGENT_PENDING);
    assert(AgentSessionInterrupt(app.session, run, NULL, 0, 2, 0, &interrupt) == AGENT_OK);
    assert(AgentSessionComplete(app.session, run, AGENT_RUN_INTERRUPT, 0) == AGENT_OK);
    assert(AgentSessionStart(app.session, NULL, NULL, 0, &next) == AGENT_SESSION_INTERRUPTED);
    struct AgentPacket *work = take();
    assert(AgentSessionCancel(app.session, NULL, run) == AGENT_OK);
    struct AgentPacket *cancel = take();
    ReplyMsg(&cancel->message);
    reply(work, AGENT_EFFECT_ABSENT);
    pump();
    struct AgentRunInfo info;
    assert(AgentSessionRunInfo(app.session, run, &info) == AGENT_OK &&
           info.outcome == AGENT_RUN_CANCELLED && info.flags == 0);
    finish_success(start(NULL, "after"));
    teardown();
    puts("PASS cancel of a closing interrupted run withdraws its interrupts");
    platform_scenario("cancel of a closing interrupted run with");
}

static struct {
    ULONG run;
    struct AgentAttachment *attachment;
    int refused;
} wrong;

/* Runs on another Exec task. */
static void wrong_task_calls(void)
{
    struct AgentSessionEvent e;
    struct AgentSessionSnapshot snap;
    ULONG run;
    wrong.refused += AgentSessionPump(app.session) == AGENT_WRONG_TASK;
    wrong.refused += AgentSessionCancel(app.session, NULL, wrong.run) == AGENT_WRONG_TASK;
    wrong.refused += AgentSessionStart(app.session, NULL, NULL, 0, &run) == AGENT_WRONG_TASK;
    wrong.refused += AgentSessionSnapshot(app.session, &snap) == AGENT_WRONG_TASK;
    wrong.refused += AgentSessionNext(wrong.attachment, &e) == AGENT_WRONG_TASK;
}

/* 7: limits, reentry, wrong task, tracked operations, teardown. */
static void bounds_and_teardown(void)
{
    struct AgentSession *s;
    struct AgentSessionLimits bad = LIMITS;
    setup(64);
    bad.id_bytes = 11;
    assert(AgentSessionOpen(app.context, app.agent, &bad, &s) == AGENT_INVALID);
    bad = LIMITS;
    bad.runs = 65;
    assert(AgentSessionOpen(app.context, app.agent, &bad, &s) == AGENT_INVALID);
    bad = LIMITS;
    bad.flags = 2;
    assert(AgentSessionOpen(app.context, app.agent, &bad, &s) == AGENT_INVALID);
    bad = LIMITS;
    bad.sources = 9;
    assert(AgentSessionOpen(app.context, app.agent, &bad, &s) == AGENT_INVALID);
    bad = LIMITS;
    bad.cursors = 17;
    assert(AgentSessionOpen(app.context, app.agent, &bad, &s) == AGENT_INVALID);

    /* The session's D2 subscription keeps its member alive. */
    assert(AgentAsyncEnd(app.agent, TRUE) == AGENT_BUSY);

    struct AgentAttachment *a[3], *extra;
    for (int i = 0; i < 3; i++)
        assert(AgentSessionAttach(app.session, AGENT_RIGHT_START, &a[i]) == AGENT_OK);
    assert(AgentSessionAttach(app.session, 0, &extra) == AGENT_FULL);
    assert(AgentSessionAttach(app.session, 32, &extra) == AGENT_INVALID);

    ULONG runs[8], run, op;
    for (int i = 0; i < 8; i++)
        runs[i] = start(NULL, NULL);
    assert(AgentSessionStart(app.session, NULL, NULL, 0, &run) == AGENT_FULL);
    assert(AgentSessionStart(app.session, NULL, (const UBYTE *)"r1", 2, &run) == AGENT_INVALID);
    char long_id[17] = "0123456789abcdef";
    assert(AgentSessionStart(app.session, NULL, (const UBYTE *)long_id, 17, &run) ==
           AGENT_INVALID);

    /* Operation bound per run, reentry refused from a callback. */
    app.reenter = TRUE;
    for (int i = 0; i < 4; i++)
        assert(submit(runs[0], ACT, 1, &op) == AGENT_PENDING);
    app.reenter = FALSE;
    assert(submit(runs[0], ACT, 1, &op) == AGENT_FULL);

    /* Wrong task: every entry refuses another task, observers included. */
    wrong.run = runs[0];
    wrong.attachment = a[0];
    wrong.refused = 0;
    platform_other_task(wrong_task_calls);
    assert(wrong.refused == 5);

    /* Close refused while attached, then while work is held. */
    assert(AgentSessionClose(app.session) == AGENT_BUSY);
    for (int i = 0; i < 3; i++)
        assert(AgentSessionDetach(a[i]) == AGENT_OK);
    assert(AgentSessionClose(app.session) == AGENT_BUSY);
    assert(AgentSessionRelease(app.session, runs[0]) == AGENT_BUSY);

    /* A tracked operation released by its own owner is reported unknown. */
    ULONG tracked_id, direct_id;
    struct AgentObservation o = {ACT, 1};
    assert(AgentSessionTrack(app.session, runs[1], 999) == AGENT_INVALID);
    for (int i = 0; i < 4; i++) {
        struct AgentPacket *p = take();
        reply(p, AGENT_EFFECT_APPLIED);
    }
    pump();
    app.run = runs[1];
    assert(AgentAsyncSubmit(app.agent, &o, &direct_id) == AGENT_PENDING);
    tracked_id = direct_id;
    assert(AgentSessionTrack(app.session, runs[1], tracked_id) == AGENT_OK);
    assert(AgentSessionTrack(app.session, runs[2], tracked_id) == AGENT_INVALID);
    struct AgentPacket *p = take();
    reply(p, AGENT_EFFECT_APPLIED);
    while (AgentAsyncPump(app.context, 8) == AGENT_MORE)
        ;
    assert(AgentAsyncRelease(app.context, tracked_id) == AGENT_OK);
    assert(AgentSessionPump(app.session) == AGENT_OK);
    struct AgentRunInfo info;
    assert(AgentSessionRunInfo(app.session, runs[1], &info) == AGENT_OK &&
           info.flags == AGENT_RUN_UNKNOWN_EFFECT && info.pending == 0);

    for (int i = 0; i < 8; i++)
        finish_success(runs[i]);
    assert(AgentSessionRunInfo(app.session, runs[0], &info) == AGENT_OK &&
           info.state == AGENT_RUN_FINISHED && info.operations == 4 &&
           info.flags == AGENT_RUN_APPLIED_EFFECT);
    struct AgentAsyncStats stats;
    assert(AgentAsyncAccounting(app.context, &stats) == AGENT_OK && stats.charged == 0);
    teardown();
    puts("PASS limits, member pin, reentry, wrong task, tracked release, accounting, teardown");
    platform_scenario("limits, member pin, reentry, wrong task,");
}

/* 8: streamed output from typed sources (D3 pieces, tool phases, progress). */
struct Stream {
    ULONG count;
    unsigned reads;
    LONG fail;
    BOOL reenter;
    ULONG released;        /* A4.4: last position the session released */
    unsigned consumes;
    LONG consume_fail;
};
static struct Stream text, tool;

static LONG count_output(APTR data, ULONG operation, ULONG *count)
{
    struct Stream *st = data;
    (void)operation;
    st->reads++;
    if (st->reenter) {
        ULONG run, source;
        struct AgentRunInfo info;
        assert(AgentSessionStart(app.session, NULL, NULL, 0, &run) == AGENT_BUSY);
        assert(AgentSessionPump(app.session) == AGENT_BUSY);
        assert(AgentSessionAddSource(app.session, AGENT_OUTPUT_PROGRESS, count_output, st, &source) ==
               AGENT_BUSY);
        assert(AgentSessionRunInfo(app.session, app.run, &info) == AGENT_OK);
    }
    if (st->fail)
        return st->fail;
    *count = st->count;
    return AGENT_OK;
}

static void session_pump_only(void)
{
    while (AgentAsyncPump(app.context, 8) == AGENT_MORE)
        ;
    assert(AgentSessionPump(app.session) == AGENT_OK);
}

static struct AgentOperationInfo op_info(ULONG run, ULONG index)
{
    struct AgentSessionSnapshot snap;
    struct AgentOperationInfo info;
    assert(AgentSessionSnapshot(app.session, &snap) == AGENT_OK);
    assert(AgentSessionOperationAt(app.session, snap.sequence, run, index, &info) == AGENT_OK);
    return info;
}

static void streamed_output(void)
{
    setup(64);
    struct AgentAttachment *ui;
    struct AgentObservation o = {ACT, 1};
    struct AgentRunInfo info;
    struct AgentSessionSnapshot snap;
    struct AgentOperationInfo oi;
    ULONG gen, call, other, src_text, src_tool, spare, extra;
    assert(AgentSessionAttach(app.session, AGENT_RIGHT_START, &ui) == AGENT_OK);
    memset(&text, 0, sizeof text);
    memset(&tool, 0, sizeof tool);

    /* Sources: bounded by limits.sources, typed, validated. */
    assert(AgentSessionAddSource(app.session, 0, count_output, &text, &spare) == AGENT_INVALID);
    assert(AgentSessionAddSource(app.session, AGENT_OUTPUT_MAX + 1, count_output, &text, &spare) ==
           AGENT_INVALID);
    assert(AgentSessionAddSource(app.session, AGENT_OUTPUT_TEXT_BYTES, NULL, &text, &spare) ==
           AGENT_INVALID);
    assert(AgentSessionAddSource(app.session, AGENT_OUTPUT_TEXT_BYTES, count_output, &text,
                                 &src_text) == AGENT_OK);
    assert(AgentSessionAddSource(app.session, AGENT_OUTPUT_TOOL_PHASE, count_output, &tool,
                                 &src_tool) == AGENT_OK && src_tool != src_text);
    assert(AgentSessionAddSource(app.session, AGENT_OUTPUT_PRIVATE, count_output, &tool, &spare) ==
           AGENT_FULL);

    ULONG run = start(ui, "stream");
    app.run = run;
    assert(AgentAsyncSubmit(app.agent, &o, &gen) == AGENT_PENDING);
    assert(AgentAsyncSubmit(app.agent, &o, &call) == AGENT_PENDING);
    assert(AgentSessionTrackOutput(app.session, run, gen, 0) == AGENT_INVALID);
    assert(AgentSessionTrackOutput(app.session, run, gen, 7) == AGENT_INVALID);
    assert(AgentSessionTrackOutput(app.session, run, gen, src_text) == AGENT_OK);
    assert(AgentSessionTrackOutput(app.session, run, gen, src_text) == AGENT_INVALID);
    assert(AgentSessionTrackOutput(app.session, run, call, src_tool) == AGENT_OK);
    assert(AgentSessionRemoveSource(app.session, src_tool) == AGENT_BUSY);

    session_pump_only();                  /* zero: nothing to report */
    text.count = 2;
    tool.count = 1;                       /* tool request readable */
    session_pump_only();
    session_pump_only();                  /* unchanged: no event */
    text.count = 5;
    text.reenter = TRUE;
    session_pump_only();
    text.reenter = FALSE;
    text.count = 4;                       /* a decreasing count is refused */
    assert(AgentSessionPump(app.session) == AGENT_INVALID);
    text.count = 5;
    text.fail = AGENT_FAILED_NO_EFFECT;   /* so is a failing counter */
    assert(AgentSessionPump(app.session) == AGENT_FAILED_NO_EFFECT);
    text.fail = 0;

    /* Per-operation snapshot read, refused across a moved sequence. */
    oi = op_info(run, 0);
    assert(oi.id == gen && oi.source == src_text && oi.kind == AGENT_OUTPUT_TEXT_BYTES &&
           oi.output == 5 && !oi.quiescent && !oi.owned && oi.outcome == AGENT_PENDING);
    oi = op_info(run, 1);
    assert(oi.id == call && oi.kind == AGENT_OUTPUT_TOOL_PHASE && oi.output == 1);
    assert(AgentSessionSnapshot(app.session, &snap) == AGENT_OK);
    assert(AgentSessionOperationAt(app.session, snap.sequence, run, 2, &oi) == AGENT_EMPTY);
    assert(AgentSessionOperationAt(app.session, snap.sequence, 999, 0, &oi) == AGENT_INVALID);
    tool.count = 2;                       /* tool result readable */
    session_pump_only();
    assert(AgentSessionOperationAt(app.session, snap.sequence, run, 0, &oi) == AGENT_SESSION_STALE);

    /* Final units arrive with quiescence: output first, then the finish. */
    finish_success(run);
    reply(take(), AGENT_EFFECT_APPLIED);
    reply(take(), AGENT_EFFECT_APPLIED);
    text.count = 7;
    session_pump_only();
    assert(AgentSessionRunInfo(app.session, run, &info) == AGENT_OK &&
           info.state == AGENT_RUN_FINISHED && info.outcome == AGENT_RUN_SUCCESS &&
           info.flags == AGENT_RUN_APPLIED_EFFECT);
    oi = op_info(run, 0);
    assert(oi.output == 7 && oi.quiescent && oi.effect == AGENT_EFFECT_APPLIED);
    unsigned reads = text.reads;
    assert(AgentAsyncRelease(app.context, gen) == AGENT_OK);
    assert(AgentAsyncRelease(app.context, call) == AGENT_OK);
    session_pump_only();
    assert(text.reads == reads);          /* quiescent: never read again */

    static const struct { ULONG kind; ULONG detail; LONG value; ULONG output; } expected[] = {
        {AGENT_SE_RUN_STARTED, 0, 0, 0}, {AGENT_SE_OPERATION, 1, 0, 0},
        {AGENT_SE_OPERATION, 2, 0, 0}, {AGENT_SE_OUTPUT, 1, 2, AGENT_OUTPUT_TEXT_BYTES},
        {AGENT_SE_OUTPUT, 2, 1, AGENT_OUTPUT_TOOL_PHASE}, {AGENT_SE_OUTPUT, 1, 5, AGENT_OUTPUT_TEXT_BYTES},
        {AGENT_SE_OUTPUT, 2, 2, AGENT_OUTPUT_TOOL_PHASE}, {AGENT_SE_RUN_CLOSING, 0, 0, 0},
        {AGENT_SE_OUTPUT, 1, 7, AGENT_OUTPUT_TEXT_BYTES}, {AGENT_SE_OPERATION, 1, 0, 0},
        {AGENT_SE_OPERATION, 2, 0, 0}, {AGENT_SE_RUN_FINISHED, 0, 0, 0}};
    struct AgentSessionEvent e;
    UQUAD last = 0;
    for (unsigned i = 0; i < sizeof expected / sizeof expected[0]; i++) {
        assert(AgentSessionNext(ui, &e) == AGENT_OK);
        assert(e.kind == expected[i].kind && e.run == run && e.sequence > last);
        if (expected[i].detail)
            assert(e.detail == (expected[i].detail == 1 ? gen : call));
        if (e.kind == AGENT_SE_OUTPUT)
            assert(e.value == expected[i].value && e.flags == expected[i].output &&
                   (ULONG)e.outcome == (expected[i].detail == 1 ? src_text : src_tool));
        last = e.sequence;
    }
    assert(AgentSessionNext(ui, &e) == AGENT_EMPTY);

    /* Released by its owner before the session saw it settle: unknown
     * effect, and the counter of a released operation is not read. */
    ULONG second = start(NULL, NULL);
    app.run = second;
    assert(AgentAsyncSubmit(app.agent, &o, &other) == AGENT_PENDING);
    assert(AgentSessionTrackOutput(app.session, second, other, src_text) == AGENT_OK);
    reply(take(), AGENT_EFFECT_APPLIED);
    while (AgentAsyncPump(app.context, 8) == AGENT_MORE)
        ;
    assert(AgentAsyncRelease(app.context, other) == AGENT_OK);
    reads = text.reads;
    assert(AgentSessionPump(app.session) == AGENT_OK);
    assert(text.reads == reads);
    assert(AgentSessionRunInfo(app.session, second, &info) == AGENT_OK &&
           info.flags == AGENT_RUN_UNKNOWN_EFFECT);
    assert(op_info(second, 0).output == 0);
    finish_success(second);
    session_pump_only();

    /* A source stays while retained runs refer to it; then it frees a slot. */
    assert(AgentSessionRemoveSource(app.session, src_text) == AGENT_BUSY);
    assert(AgentSessionRelease(app.session, run) == AGENT_OK);
    assert(AgentSessionRemoveSource(app.session, src_tool) == AGENT_OK);
    assert(AgentSessionRemoveSource(app.session, src_tool) == AGENT_INVALID);
    assert(AgentSessionAddSource(app.session, AGENT_OUTPUT_PRIVATE, count_output, &tool, &extra) ==
           AGENT_OK && extra == src_tool);
    assert(AgentSessionDetach(ui) == AGENT_OK);
    teardown();
    puts("PASS streamed output: typed sources, concurrent operations, per-operation snapshot, "
         "ordered before the finish, refusals without effect");
    platform_scenario("streamed output");
}

/* 9 (A4.4): retention positions. The owner and holders bound what the
 * provider may release; observers without the right never do. */
static LONG consume_output(APTR data, ULONG operation, ULONG position)
{
    struct Stream *st = data;
    ULONG run;
    (void)operation;
    st->consumes++;
    assert(AgentSessionStart(app.session, NULL, NULL, 0, &run) == AGENT_BUSY);
    assert(AgentSessionAck(app.session, NULL, app.run, operation, position) == AGENT_BUSY);
    if (st->consume_fail)
        return st->consume_fail;
    assert(position > st->released);
    st->released = position;
    return AGENT_OK;
}

static void retention_holds(void)
{
    setup(64);
    struct AgentAttachment *fast, *slow, *viewer;
    struct AgentObservation o = {ACT, 1};
    ULONG src_text, src_tool, gen, call, third;
    memset(&text, 0, sizeof text);
    memset(&tool, 0, sizeof tool);
    assert(AgentSessionAttach(app.session, AGENT_RIGHT_START | AGENT_RIGHT_HOLD_OUTPUT, &fast) ==
           AGENT_OK);
    assert(AgentSessionAttach(app.session, AGENT_RIGHT_HOLD_OUTPUT, &slow) == AGENT_OK);
    assert(AgentSessionAttach(app.session, 0, &viewer) == AGENT_OK);
    assert(AgentSessionAddSource(app.session, AGENT_OUTPUT_TEXT_BYTES, count_output, &text,
                                 &src_text) == AGENT_OK);
    assert(AgentSessionAddSource(app.session, AGENT_OUTPUT_TOOL_PHASE, count_output, &tool,
                                 &src_tool) == AGENT_OK);
    assert(AgentSessionSourceConsumer(app.session, 7, consume_output) == AGENT_INVALID);
    assert(AgentSessionSourceConsumer(app.session, src_text, consume_output) == AGENT_OK);

    ULONG run = start(fast, "hold");
    app.run = run;
    assert(AgentAsyncSubmit(app.agent, &o, &gen) == AGENT_PENDING);
    assert(AgentAsyncSubmit(app.agent, &o, &call) == AGENT_PENDING);
    assert(AgentSessionTrackOutput(app.session, run, gen, src_text) == AGENT_OK);
    assert(AgentSessionTrackOutput(app.session, run, call, src_tool) == AGENT_OK);

    /* Rights, consumers and bounds. */
    assert(AgentSessionHold(viewer, run, gen) == AGENT_DENIED);
    assert(AgentSessionHold(fast, run, call) == AGENT_INVALID); /* no consumer: provider-owned */
    assert(AgentSessionHold(fast, run, 999) == AGENT_INVALID);
    assert(AgentSessionHold(fast, run, gen) == AGENT_OK);
    assert(AgentSessionHold(fast, run, gen) == AGENT_INVALID);
    assert(AgentSessionHold(slow, run, gen) == AGENT_OK);
    assert(AgentSessionAck(app.session, viewer, run, gen, 0) == AGENT_INVALID);

    text.count = 10;
    session_pump_only();
    assert(AgentSessionAck(app.session, NULL, run, gen, 11) == AGENT_INVALID);
    assert(AgentSessionAck(app.session, NULL, run, call, 0) == AGENT_OK);
    /* Owner at 6, holders at 0: nothing is released for anyone. */
    assert(AgentSessionAck(app.session, NULL, run, gen, 6) == AGENT_OK && !text.consumes);
    assert(AgentSessionAck(app.session, fast, run, gen, 8) == AGENT_OK && !text.consumes);
    assert(AgentSessionAck(app.session, slow, run, gen, 4) == AGENT_OK);
    assert(text.consumes == 1 && text.released == 4);
    struct AgentOperationInfo oi = op_info(run, 0);
    assert(oi.released == 4 && oi.holders == 2);
    assert(AgentSessionAck(app.session, slow, run, gen, 3) == AGENT_OK && text.consumes == 1);

    /* A failing provider keeps released where it was. */
    text.consume_fail = AGENT_INVALID;
    assert(AgentSessionAck(app.session, slow, run, gen, 5) == AGENT_INVALID);
    assert(op_info(run, 0).released == 4);
    text.consume_fail = 0;

    /* The slow holder is revoked: the floor moves to the owner. */
    assert(AgentSessionRevoke(app.session, slow) == AGENT_OK);
    assert(text.released == 6 && op_info(run, 0).holders == 1);
    assert(AgentSessionAck(app.session, slow, run, gen, 7) == AGENT_LOST);
    assert(AgentSessionHold(slow, run, gen) == AGENT_LOST);
    assert(AgentSessionUnhold(slow, run, gen) == AGENT_LOST);

    /* Cursor tables are bounded per attachment (limits.cursors = 2). */
    assert(AgentAsyncSubmit(app.agent, &o, &third) == AGENT_PENDING);
    assert(AgentSessionTrackOutput(app.session, run, third, src_text) == AGENT_OK);
    assert(AgentSessionHold(fast, run, third) == AGENT_OK);
    ULONG fourth;
    assert(AgentAsyncSubmit(app.agent, &o, &fourth) == AGENT_PENDING);
    assert(AgentSessionTrackOutput(app.session, run, fourth, src_text) == AGENT_OK);
    assert(AgentSessionHold(fast, run, fourth) == AGENT_FULL);
    assert(AgentSessionUnhold(fast, run, third) == AGENT_OK);

    /* Owner ahead, holder detached: release follows the owner alone. */
    assert(AgentSessionAck(app.session, NULL, run, gen, 10) == AGENT_OK && text.released == 8);
    assert(AgentSessionDetach(fast) == AGENT_OK && text.released == 10);
    assert(op_info(run, 0).holders == 0);

    /* Run release clears positions; a released run cannot be held. */
    struct AgentAttachment *late;
    assert(AgentSessionAttach(app.session, AGENT_RIGHT_HOLD_OUTPUT, &late) == AGENT_OK);
    assert(AgentSessionHold(late, run, gen) == AGENT_OK);
    finish_success(run);
    for (int i = 0; i < 4; i++)
        reply(take(), AGENT_EFFECT_APPLIED);
    session_pump_only();
    assert(AgentSessionRelease(app.session, run) == AGENT_OK);
    assert(AgentSessionAck(app.session, late, run, gen, 10) == AGENT_INVALID);
    assert(AgentSessionUnhold(late, run, gen) == AGENT_INVALID);
    assert(AgentSessionHold(late, run, gen) == AGENT_INVALID);
    const ULONG ids[] = {gen, call, third, fourth};
    for (unsigned i = 0; i < 4; i++)
        assert(AgentAsyncRelease(app.context, ids[i]) == AGENT_OK);
    assert(AgentSessionDetach(late) == AGENT_OK && AgentSessionDetach(slow) == AGENT_OK &&
           AgentSessionDetach(viewer) == AGENT_OK);
    teardown();
    puts("PASS retention: owner and holder positions bound release, observers never delay, "
         "revocation and detach release, bounded cursor tables, release clears positions");
    platform_scenario("retention holds");
}

static void run_scenarios(void)
{
    attach_observe_detach();
    cancel_rights();
    overflow_resync();
    interrupt_resume();
    expiry_partial_stale();
    cancel_withdraws();
    bounds_and_teardown();
    streamed_output();
    retention_holds();
}
