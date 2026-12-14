/* SE1 A4.2 native client: the shared session scenarios against the real
 * agents.library on AROS, plus Exec-specific checks (provider task, signals,
 * late completion, observer lifecycle) and memory and stack measurements. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <exec/memory.h>
#include <exec/tasks.h>
#include <dos/dostags.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/agents.h>
#include <libraries/agents_session.h>

struct Library *AgentsBase;

/* ---- measurement ---- */

enum { PATTERN = 0xA5, GUARD = 256, MARGIN = 512 };
static UBYTE *paint_low;
static BOOL quiet;
static ULONG stack_peak;

static void paint(void)
{
    struct Task *t = FindTask(NULL);
    volatile UBYTE here;
    IPTR sp = (IPTR)&here;
    UBYTE *low = (UBYTE *)t->tc_SPLower + GUARD, *high = (UBYTE *)(sp - MARGIN);
    assert(sp > (IPTR)low + MARGIN && sp < (IPTR)t->tc_SPUpper);
    for (UBYTE *p = low; p < high; p++)
        *p = PATTERN;
    paint_low = low;
}

static ULONG stack_used(void)
{
    struct Task *t = FindTask(NULL);
    UBYTE *p = paint_low;
    while (*p == PATTERN)
        p++;
    return (ULONG)((UBYTE *)t->tc_SPUpper - p);
}

static int say(const char *line)
{
    return quiet ? 0 : puts(line);
}

/* ---- platform hooks for scenarios.inc ---- */

static void platform_balance(void)
{
}

struct OtherCall {
    struct Task *owner;
    ULONG ready;
    void (*fn)(void);
};

static LONG other_entry(void)
{
    struct OtherCall *call = FindTask(NULL)->tc_UserData;
    call->fn();
    Signal(call->owner, call->ready);
    return 0;
}

static void platform_other_task(void (*fn)(void))
{
    BYTE signal = AllocSignal(-1);
    assert(signal >= 0);
    struct OtherCall call = {FindTask(NULL), 1UL << signal, fn};
    struct Process *proc = CreateNewProcTags(NP_Entry, (IPTR)other_entry,
        NP_UserData, (IPTR)&call, NP_Name, (IPTR)"SE1 other task", NP_StackSize, 32768,
        NP_NotifyOnDeath, (IPTR)TRUE, NP_CloseInput, (IPTR)FALSE,
        NP_CloseOutput, (IPTR)FALSE, TAG_DONE);
    assert(proc);
    ULONG child = GetETaskID(&proc->pr_Task);
    Wait(call.ready);
    ChildWait(child);
    ChildFree(child);
    FreeSignal(signal);
}

static void platform_scenario(const char *name)
{
    ULONG used = stack_used();
    if (used > stack_peak)
        stack_peak = used;
    if (!quiet)
        printf("STACK %lu bytes: %s\n", (unsigned long)used, name);
    paint();
}

#define puts say
#include "scenarios.inc"
#undef puts

/* ---- provider on its own Exec task ---- */

struct Provider {
    struct Task *owner;
    struct Task *task;
    struct MsgPort *port;
    struct AgentPacket *held[4];
    ULONG held_count, works, cancels;
    enum AgentEffect effect; /* applied to held work on CTRL_E */
    BYTE ready;              /* owner signal: port created, work held, work replied */
};
static struct Provider provider;

static LONG provider_entry(void)
{
    struct Provider *pv = FindTask(NULL)->tc_UserData;
    pv->task = FindTask(NULL);
    pv->port = CreateMsgPort();
    Signal(pv->owner, 1UL << pv->ready);
    if (!pv->port)
        return 0;
    for (;;) {
        ULONG got = Wait((1UL << pv->port->mp_SigBit) | SIGBREAKF_CTRL_C | SIGBREAKF_CTRL_E);
        struct AgentPacket *p;
        while ((p = (struct AgentPacket *)GetMsg(pv->port))) {
            if (p->kind == AGENT_WORK) {
                pv->works++;
                pv->held[pv->held_count++] = p;
            } else {
                pv->cancels++;
                ReplyMsg(&p->message);
            }
            Signal(pv->owner, 1UL << pv->ready);
        }
        if (got & SIGBREAKF_CTRL_E) {
            while (pv->held_count) {
                p = pv->held[--pv->held_count];
                p->effect = pv->effect;
                p->value = 7;
                ReplyMsg(&p->message);
            }
            Signal(pv->owner, 1UL << pv->ready);
        }
        if (got & SIGBREAKF_CTRL_C)
            break;
    }
    DeleteMsgPort(pv->port);
    return 0;
}

/* Wait for the context's signal and drive D2 and the session. */
static void drive(struct AgentAsync *context, struct AgentSession *session)
{
    while (AgentAsyncPump(context, 8) == AGENT_MORE)
        ;
    assert(AgentSessionPump(session) == AGENT_OK);
}

static void await_run(struct AgentAsync *context, struct AgentSession *session, ULONG run,
                      ULONG state, ULONG pending)
{
    struct AgentRunInfo info;
    for (;;) {
        drive(context, session);
        assert(AgentSessionRunInfo(session, run, &info) == AGENT_OK);
        if (info.state == state && info.pending == pending)
            return;
        Wait(AgentAsyncSignal(context) | (1UL << provider.ready));
    }
}

static void expect_event(struct AgentAttachment *a, ULONG kind, LONG outcome,
                         enum AgentEffect effect, ULONG flags)
{
    struct AgentSessionEvent e;
    assert(AgentSessionNext(a, &e) == AGENT_OK);
    assert(e.kind == kind && e.outcome == outcome && e.effect == effect && e.flags == flags);
}

static enum AgentDecision native_decide(APTR data, const struct AgentObservation *o,
                                        struct AgentAction *a)
{
    (void)data;
    *a = (struct AgentAction){1, o->value};
    return AGENT_PROPOSE;
}

static BOOL native_allow(APTR data, const struct AgentAction *a)
{
    (void)data;
    return a->capability == 1;
}

/* N1: provider task, Exec signals, late completion and unknown effect. */
static void provider_task_late_completion(void)
{
    ULONG before = AvailMem(MEMF_ANY);
    provider = (struct Provider){.owner = FindTask(NULL), .ready = AllocSignal(-1)};
    assert(provider.ready >= 0);
    struct Process *proc = CreateNewProcTags(NP_Entry, (IPTR)provider_entry,
        NP_UserData, (IPTR)&provider, NP_Name, (IPTR)"SE1 provider", NP_StackSize, 32768,
        NP_NotifyOnDeath, (IPTR)TRUE, NP_CloseInput, (IPTR)FALSE,
        NP_CloseOutput, (IPTR)FALSE, TAG_DONE);
    assert(proc);
    ULONG child = GetETaskID(&proc->pr_Task);
    Wait(1UL << provider.ready);
    assert(provider.port && provider.task != FindTask(NULL));

    struct AgentAsyncLimits al = {8, 1, 1, 1, 1, 0, 0};
    struct AgentAsync *context;
    struct Agent *member;
    struct AgentSession *session;
    struct AgentAttachment *observer;
    assert(AgentAsyncOpen(&al, &context) == AGENT_OK);
    assert(AgentAsyncBind(context, provider.port, 4) == AGENT_OK);
    struct AgentConfig config = {.objective = AGENT_MAINTENANCE, .decide = native_decide,
        .capability = 1, .validate = native_allow, .authorize = native_allow};
    assert(AgentAsyncCreate(context, provider.port, &config, 4, &member) == AGENT_OK);
    struct AgentSessionLimits limits = {4, 4, 2, 32, 2, 16, 16, 0, 0, 0};
    assert(AgentSessionOpen(context, member, &limits, &session) == AGENT_OK);
    assert(AgentSessionAttach(session, 0, &observer) == AGENT_OK);
    assert(AgentAsyncSignal(context) && !(AgentAsyncSignal(context) & (1UL << provider.ready)));

    /* Cancel while the provider task holds the work; the late reply
     * clarifies an applied effect without turning the run into success. */
    struct AgentObservation o = {1, 1};
    ULONG cancelled, op;
    assert(AgentSessionStart(session, NULL, (const UBYTE *)"late", 4, &cancelled) == AGENT_OK);
    assert(AgentSessionSubmit(session, cancelled, &o, &op) == AGENT_PENDING);
    while (provider.works < 1)
        Wait(1UL << provider.ready);
    assert(AgentSessionCancel(session, NULL, cancelled) == AGENT_OK);
    while (provider.cancels < 1)
        Wait(1UL << provider.ready);
    await_run(context, session, cancelled, AGENT_RUN_CLOSING, 1);
    struct AgentAsyncResult d2;
    assert(AgentAsyncInspect(context, op, &d2) == AGENT_OK && d2.outcome == AGENT_CANCELLED &&
           !d2.quiescent);
    provider.effect = AGENT_EFFECT_APPLIED;
    Signal(provider.task, SIGBREAKF_CTRL_E);
    await_run(context, session, cancelled, AGENT_RUN_FINISHED, 0);
    struct AgentRunInfo info;
    assert(AgentSessionRunInfo(session, cancelled, &info) == AGENT_OK &&
           info.outcome == AGENT_RUN_CANCELLED && info.flags == AGENT_RUN_APPLIED_EFFECT);
    assert(AgentAsyncInspect(context, op, &d2) == AGENT_INVALID); /* released by the layer */

    /* Unknown effect from another task stays unknown. */
    ULONG unknown;
    assert(AgentSessionStart(session, NULL, NULL, 0, &unknown) == AGENT_OK);
    assert(AgentSessionSubmit(session, unknown, &o, &op) == AGENT_PENDING);
    while (provider.works < 2)
        Wait(1UL << provider.ready);
    provider.effect = AGENT_EFFECT_UNKNOWN;
    Signal(provider.task, SIGBREAKF_CTRL_E);
    await_run(context, session, unknown, AGENT_RUN_ACTIVE, 0);
    assert(AgentSessionComplete(session, unknown, AGENT_RUN_SUCCESS, 0) == AGENT_OK);
    assert(AgentSessionRunInfo(session, unknown, &info) == AGENT_OK &&
           info.state == AGENT_RUN_FINISHED && info.flags == AGENT_RUN_UNKNOWN_EFFECT);

    /* The observer saw the native order. */
    expect_event(observer, AGENT_SE_RUN_STARTED, 0, AGENT_EFFECT_UNKNOWN, 0);
    expect_event(observer, AGENT_SE_OPERATION, AGENT_PENDING, AGENT_EFFECT_UNKNOWN, 0);
    expect_event(observer, AGENT_SE_RUN_CLOSING, AGENT_RUN_CANCELLED, AGENT_EFFECT_UNKNOWN, 0);
    expect_event(observer, AGENT_SE_OPERATION, AGENT_CANCELLED, AGENT_EFFECT_APPLIED, 0);
    expect_event(observer, AGENT_SE_RUN_FINISHED, AGENT_RUN_CANCELLED, AGENT_EFFECT_UNKNOWN,
                 AGENT_RUN_APPLIED_EFFECT);
    expect_event(observer, AGENT_SE_RUN_STARTED, 0, AGENT_EFFECT_UNKNOWN, 0);
    expect_event(observer, AGENT_SE_OPERATION, AGENT_PENDING, AGENT_EFFECT_UNKNOWN, 0);
    expect_event(observer, AGENT_SE_OPERATION, AGENT_FAILED_UNKNOWN_EFFECT,
                 AGENT_EFFECT_UNKNOWN, 0);

    /* Teardown in contract order; the provider task ends after unbind. */
    assert(AgentSessionDetach(observer) == AGENT_OK);
    assert(AgentSessionRelease(session, cancelled) == AGENT_OK);
    assert(AgentSessionRelease(session, unknown) == AGENT_OK);
    assert(AgentSessionClose(session) == AGENT_OK);
    assert(AgentAsyncEnd(member, TRUE) == AGENT_OK);
    assert(AgentAsyncBind(context, provider.port, 0) == AGENT_OK);
    struct AgentAsyncStats stats;
    assert(AgentAsyncAccounting(context, &stats) == AGENT_OK && stats.charged == 0 &&
           stats.invalid_replies == 0);
    assert(AgentAsyncClose(context) == AGENT_OK);
    Signal(provider.task, SIGBREAKF_CTRL_C);
    ChildWait(child);
    ChildFree(child);
    FreeSignal(provider.ready);
    if (!quiet)
        printf("MEMORY provider scenario residual %ld bytes\n", (long)(before - AvailMem(MEMF_ANY)));
    say("PASS provider task, Exec signals, late completion and unknown effect");
    platform_scenario("provider task, late completion");
}

/* N2: observer and run lifecycle churn with ring wrap. */
static void lifecycle_churn(void)
{
    struct AgentAsyncLimits al = {4, 1, 1, 1, 1, 0, 0};
    struct AgentAsync *context;
    struct Agent *member;
    struct AgentSession *session;
    struct MsgPort *port = CreateMsgPort();
    assert(port && AgentAsyncOpen(&al, &context) == AGENT_OK);
    assert(AgentAsyncBind(context, port, 1) == AGENT_OK);
    struct AgentConfig config = {.objective = AGENT_MAINTENANCE, .decide = native_decide,
        .capability = 1, .validate = native_allow, .authorize = native_allow};
    assert(AgentAsyncCreate(context, port, &config, 1, &member) == AGENT_OK);
    struct AgentSessionLimits limits = {2, 1, 4, 8, 1, 16, 16, 0, 0, 0};
    assert(AgentSessionOpen(context, member, &limits, &session) == AGENT_OK);
    ULONG settled = 0;
    for (int round = 0; round < 1000; round++) {
        struct AgentAttachment *a, *b;
        ULONG run;
        assert(AgentSessionAttach(session, AGENT_RIGHT_START | AGENT_RIGHT_CANCEL_OWN, &a) ==
               AGENT_OK);
        assert(AgentSessionAttach(session, 0, &b) == AGENT_OK);
        assert(AgentSessionStart(session, a, NULL, 0, &run) == AGENT_OK);
        assert(AgentSessionDetach(a) == AGENT_OK); /* observer gone, run unaffected */
        assert(AgentSessionComplete(session, run, AGENT_RUN_SUCCESS, 0) == AGENT_OK);
        struct AgentSessionEvent e;
        LONG got;
        while ((got = AgentSessionNext(b, &e)) == AGENT_OK)
            settled++;
        assert(got == AGENT_EMPTY);
        assert(AgentSessionRelease(session, run) == AGENT_OK);
        assert(AgentSessionDetach(b) == AGENT_OK);
        if (round == 0)
            paint();
    }
    assert(settled == 3000); /* started, closing, finished per round */
    assert(AgentSessionClose(session) == AGENT_OK);
    assert(AgentAsyncEnd(member, TRUE) == AGENT_OK);
    assert(AgentAsyncBind(context, port, 0) == AGENT_OK);
    assert(AgentAsyncClose(context) == AGENT_OK);
    DeleteMsgPort(port);
    say("PASS observer and run churn: 1000 rounds, ring wrap, no cancel on detach");
    platform_scenario("observer and run churn");
}

/* Session allocation for a configuration, measured from Exec. */
static void footprint(const char *name, const struct AgentSessionLimits *limits)
{
    struct AgentAsyncLimits al = {4, 1, 1, 1, 1, 0, 0};
    struct AgentAsync *context;
    struct Agent *member;
    struct AgentSession *session;
    struct MsgPort *port = CreateMsgPort();
    assert(port && AgentAsyncOpen(&al, &context) == AGENT_OK);
    assert(AgentAsyncBind(context, port, 1) == AGENT_OK);
    struct AgentConfig config = {.objective = AGENT_MAINTENANCE, .decide = native_decide,
        .capability = 1, .validate = native_allow, .authorize = native_allow};
    assert(AgentAsyncCreate(context, port, &config, 1, &member) == AGENT_OK);
    struct AgentAsyncStats s0, s1;
    assert(AgentAsyncAccounting(context, &s0) == AGENT_OK);
    ULONG before = AvailMem(MEMF_ANY);
    assert(AgentSessionOpen(context, member, limits, &session) == AGENT_OK);
    ULONG after = AvailMem(MEMF_ANY);
    assert(AgentAsyncAccounting(context, &s1) == AGENT_OK);
    assert(AgentSessionClose(session) == AGENT_OK);
    ULONG closed = AvailMem(MEMF_ANY);
    printf("MEMORY session %s: %lu bytes (D2 subscription accounting %lu bytes), "
           "returned on close: %s\n", name, (unsigned long)(before - after),
           (unsigned long)(s1.allocated_bytes - s0.allocated_bytes),
           closed == before ? "yes" : "NO");
    assert(closed == before);
    assert(AgentAsyncEnd(member, TRUE) == AGENT_OK);
    assert(AgentAsyncBind(context, port, 0) == AGENT_OK);
    assert(AgentAsyncClose(context) == AGENT_OK);
    DeleteMsgPort(port);
}

static void noop(void)
{
}

/* Control: a child process with no session work at all. */
static void control_process(void)
{
    platform_other_task(noop);
}

static LONG plain_entry(void)
{
    struct OtherCall *call = FindTask(NULL)->tc_UserData;
    Forbid(); /* signal and exit before the owner runs again */
    Signal(call->owner, call->ready);
    return 0;
}

/* Control without NP_NotifyOnDeath/ChildWait: the child signals and exits. */
static void control_plain(void)
{
    BYTE signal = AllocSignal(-1);
    assert(signal >= 0);
    struct OtherCall call = {FindTask(NULL), 1UL << signal, noop};
    struct Process *proc = CreateNewProcTags(NP_Entry, (IPTR)plain_entry,
        NP_UserData, (IPTR)&call, NP_Name, (IPTR)"SE1 plain child", NP_StackSize, 32768,
        NP_CloseInput, (IPTR)FALSE, NP_CloseOutput, (IPTR)FALSE, TAG_DONE);
    assert(proc);
    Wait(call.ready);
    Delay(2);
    FreeSignal(signal);
}

static LONG attribute(const char *name, void (*fn)(void))
{
    fn(); /* warm any first-use allocation */
    ULONG before = AvailMem(MEMF_ANY);
    for (int i = 0; i < 30; i++)
        fn();
    ULONG after = AvailMem(MEMF_ANY);
    quiet = FALSE;
    printf("MEMORY 30x %s: delta %ld bytes\n", name, (long)(before - after));
    quiet = TRUE;
    return (LONG)(before - after);
}

static int check(BOOL ok, const char *what)
{
    if (!ok)
        printf("FAIL %s\n", what);
    return ok;
}

int main(void)
{
    puts("SE1 A4.2 native session client");
    AgentsBase = OpenLibrary((CONST_STRPTR)"agents.library", 2);
    if (!AgentsBase) {
        puts("FAIL open agents.library 2");
        return 20;
    }
    printf("LIBRARY agents.library %u.%u\n", AgentsBase->lib_Version, AgentsBase->lib_Revision);
    struct Task *self = FindTask(NULL);
    printf("STACK task stack %lu bytes\n",
           (unsigned long)((UBYTE *)self->tc_SPUpper - (UBYTE *)self->tc_SPLower));

    static const struct AgentSessionLimits small = {8, 4, 3, 64, 8, 16, 16, 0, 2, 2};
    static const struct AgentSessionLimits unsourced = {8, 4, 3, 64, 8, 16, 16, 0, 0, 0};
    static const struct AgentSessionLimits one = {8, 4, 3, 64, 8, 16, 16, 0, 1, 0};
    static const struct AgentSessionLimits ceilings = {64, 64, 16, 1024, 16, 128, 4096, 0, 8, 16};
    footprint("test limits {8,4,3,64,8,16,16,sources 2,cursors 2}", &small);
    footprint("test limits without sources {8,4,3,64,8,16,16,sources 0}", &unsourced);
    footprint("test limits with one source {8,4,3,64,8,16,16,sources 1}", &one);
    footprint("ceilings {64,64,16,1024,16,128,4096,sources 8,cursors 16}", &ceilings);
    printf("MEMORY public struct sizes: AgentOperationInfo %lu, "
           "AgentSessionEvent %lu\n", (unsigned long)sizeof(struct AgentOperationInfo),
           (unsigned long)sizeof(struct AgentSessionEvent));

    /* First pass reports; later passes must leave memory unchanged. */
    paint();
    run_scenarios();
    provider_task_late_completion();
    lifecycle_churn();
    quiet = TRUE;
    ULONG steady = AvailMem(MEMF_ANY);
    for (int pass = 0; pass < 20; pass++) {
        run_scenarios();
        provider_task_late_completion();
        lifecycle_churn();
    }
    ULONG final = AvailMem(MEMF_ANY);
    /* Attribution: session-only work must return every byte; work that
     * creates one child process must cost what a bare process costs. */
    LONG control = attribute("control: child without NotifyOnDeath/ChildWait", control_plain);
    LONG notify = attribute("control: child process only, no session", control_process);
    int ok = 1;
    ok &= check(attribute("attach_observe_detach", attach_observe_detach) == 0, "attach memory");
    ok &= check(attribute("cancel_rights", cancel_rights) == 0, "cancel memory");
    ok &= check(attribute("overflow_resync", overflow_resync) == 0, "overflow memory");
    ok &= check(attribute("interrupt_resume", interrupt_resume) == 0, "interrupt memory");
    ok &= check(attribute("expiry_partial_stale", expiry_partial_stale) == 0, "expiry memory");
    ok &= check(attribute("cancel_withdraws", cancel_withdraws) == 0, "withdraw memory");
    ok &= check(attribute("lifecycle_churn", lifecycle_churn) == 0, "churn memory");
    ok &= check(attribute("streamed_output", streamed_output) == 0, "output memory");
    ok &= check(attribute("retention_holds", retention_holds) == 0, "retention memory");
    LONG bounds = attribute("bounds_and_teardown (one child process)", bounds_and_teardown);
    LONG late = attribute("provider_task_late_completion (one child process)",
                          provider_task_late_completion);
    ok &= check(bounds - notify <= 32 && notify - bounds <= 32, "bounds beyond process cost");
    ok &= check(late - notify <= 32 && notify - late <= 32, "provider beyond process cost");
    quiet = FALSE;
    LONG per_process = (control + 15) / 30;
    LONG expected = 20 * 2 * per_process, delta = (LONG)(steady - final);
    printf("MEMORY per child process (platform, no session): %ld bytes\n", (long)per_process);
    printf("MEMORY 20 further passes: delta %ld bytes, expected from 40 child processes %ld\n",
           (long)delta, (long)expected);
    printf("STACK peak across scenarios %lu bytes\n", (unsigned long)stack_peak);
    ok &= check(delta - expected <= 256 && expected - delta <= 256, "passes beyond process cost");
    if (!ok) {
        CloseLibrary(AgentsBase);
        return 20;
    }
    CloseLibrary(AgentsBase);
    puts("SE1 COMPLETE");
    return 0;
}
