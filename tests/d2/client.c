#include "fixture.h"
#include <exec/memory.h>
#include <dos/dostags.h>
#include <proto/dos.h>
#include <proto/agents.h>
#include <string.h>

struct Library *AgentsBase;

static BOOL library_listed(void)
{
    Forbid();
    BOOL listed = FindName(&SysBase->LibList, (CONST_STRPTR)"agents.library") != NULL;
    Permit();
    return listed;
}

#ifndef AGENTS_TEST_ALLOCATOR
static struct AgentConfig config(BOOL *allowed, enum AgentObjective objective)
{
    return (struct AgentConfig){.objective = objective, .decide = decide, .capability = 1,
                                 .validate = valid, .authorize = allow, .capability_context = allowed};
}

static int expect(struct AgentAsync *context, ULONG id, LONG code, enum AgentEffect effect,
                  LONG value, BOOL quiescent)
{
    struct AgentAsyncResult result;
    return AgentAsyncInspect(context, id, &result) == AGENT_OK && result.outcome == code &&
           result.effect == effect && result.value == value && !!result.quiescent == !!quiescent;
}

static enum AgentEffect sync_effect(APTR context, const struct AgentAction *action)
{
    LONG *total = context;
    *total += action->argument;
    return AGENT_EFFECT_APPLIED;
}

static int consolidated(void)
{
    struct Library *legacy_open = OpenLibrary((CONST_STRPTR)"agents.library", 1);
    CHECK(legacy_open == AgentsBase);
    BOOL allowed = TRUE;
    LONG total = 0;
    struct AgentConfig setup = config(&allowed, AGENT_MAINTENANCE);
    setup.invoke = sync_effect;
    setup.capability_context = &total;
    /* Validation ignores its context. Use a synchronous policy that doesn't
     * alias the effect's counter as a BOOL.
     */
    struct Agent *sync;
    setup.authorize = valid;
    CHECK(AgentCreate(&setup, &sync) == AGENT_OK);

    struct AgentAsyncLimits limits = {1, 1, 1, 0, 0, 0, 0};
    struct AgentAsync *context;
    CHECK(AgentAsyncOpen(&limits, &context) == AGENT_OK);
    struct MsgPort *provider = CreateMsgPort();
    CHECK(provider && AgentAsyncBind(context, provider, 1) == AGENT_OK);
    struct Agent *deferred;
    setup = config(&allowed, AGENT_MAINTENANCE);
    CHECK(AgentAsyncCreate(context, provider, &setup, 1, &deferred) == AGENT_OK);
    const struct AgentObservation observation = {1, 4};
    ULONG id;
    CHECK(AgentAsyncSubmit(deferred, &observation, &id) == AGENT_PENDING);
    struct AgentPacket *work = receive(provider);
    CHECK(work && work->id == id);
    CHECK(AgentStep(sync, &observation) == AGENT_APPLIED && total == 4);
    CHECK(AgentStep(deferred, &observation) == AGENT_INVALID);
    CHECK(AgentDestroy(deferred) == AGENT_BUSY);
    CHECK(AgentAsyncClose(context) == AGENT_BUSY);

    RemLibrary(AgentsBase);
    CHECK((AgentsBase->lib_Flags & LIBF_DELEXP) && library_listed());
    CloseLibrary(legacy_open);
    CHECK(library_listed());
    CHECK(AgentStep(sync, &observation) == AGENT_APPLIED && total == 8);
    CHECK(AgentAsyncCancel(context, id) == AGENT_OK);
    struct AgentPacket *cancel = receive(provider);
    CHECK(cancel && cancel->id == id && cancel->kind == AGENT_CANCEL);
    ReplyMsg(&cancel->message);
    CHECK(AgentAsyncPump(context, 2) == AGENT_OK);
    CHECK(expect(context, id, AGENT_CANCELLED, AGENT_EFFECT_UNKNOWN, 0, FALSE));
    CHECK(AgentAsyncEnd(deferred, TRUE) == AGENT_BUSY);
    apply(work);
    CHECK(AgentAsyncPump(context, 2) == AGENT_OK);
    CHECK(expect(context, id, AGENT_CANCELLED, AGENT_EFFECT_APPLIED, 0, TRUE));
    CHECK(AgentAsyncRelease(context, id) == AGENT_OK);
    CHECK(AgentAsyncEnd(deferred, TRUE) == AGENT_OK);
    CHECK(AgentAsyncBind(context, provider, 0) == AGENT_OK);
    DeleteMsgPort(provider);
    CHECK(AgentAsyncClose(context) == AGENT_OK);
    CHECK(AgentStop(sync) == AGENT_OK && AgentDestroy(sync) == AGENT_OK);
    CloseLibrary(AgentsBase);
    CHECK(!library_listed());

    AgentsBase = OpenLibrary((CONST_STRPTR)"agents.library", 2);
    CHECK(AgentsBase && library_listed());
    CHECK(AgentAsyncOpen(&limits, &context) == AGENT_OK);
    CHECK(AgentAsyncClose(context) == AGENT_OK);
    puts("PASS shared open, interleaved D1/D2, deferred expunge, last-close removal and D2 reopen");
    return 0;
}

struct Worker {
    struct Task *parent;
    struct MsgPort *port;
    ULONG ready;
    struct AgentAsync *context;
    LONG foreign;
};

/* The test process owns the provider port and handles one operation.
 * It remains alive until the owner unbinds the endpoint.
 */
static LONG worker_main(void)
{
    struct Worker *worker = FindTask(NULL)->tc_UserData;
    struct AgentAsyncStats stats;
    worker->foreign = AgentAsyncAccounting(worker->context, &stats);
    struct MsgPort *port = CreateMsgPort();
    worker->port = port;
    Signal(worker->parent, worker->ready);
    if (port) {
        Wait(1UL << port->mp_SigBit);
        struct AgentPacket *packet = receive(port);
        if (packet)
            apply(packet);
    }
    Wait(SIGBREAKF_CTRL_C);
    if (port)
        DeleteMsgPort(port);
    return 0;
}

static int oracles(void)
{
    struct AgentAsyncLimits limits = {4, 3, 2, 2, 4, 0, 0};
    struct AgentAsync *context;
    CHECK(AgentAsyncOpen(&limits, &context) == AGENT_OK);
    struct MsgPort *local = CreateMsgPort();
    CHECK(local && AgentAsyncBind(context, local, 3) == AGENT_OK);
    CHECK(AgentAsyncBind(context, local, 3) == AGENT_INVALID);
    BYTE signal = AllocSignal(-1);
    CHECK(signal >= 0);
    struct Worker worker = {.parent = FindTask(NULL), .ready = 1UL << signal, .context = context};
    struct Process *process = CreateNewProcTags(NP_Entry, (IPTR)worker_main,
        NP_UserData, (IPTR)&worker, NP_NotifyOnDeath, (IPTR)TRUE, NP_Name, (IPTR)"D2 provider probe",
        NP_CloseInput, (IPTR)FALSE, NP_CloseOutput, (IPTR)FALSE, TAG_DONE);
    CHECK(process);
    ULONG child = GetETaskID(&process->pr_Task);
    Wait(worker.ready);
    CHECK(worker.foreign == AGENT_WRONG_TASK && worker.port);
    CHECK(AgentAsyncBind(context, worker.port, 1) == AGENT_OK);
    BOOL allowed_a = TRUE, allowed_b = FALSE;
    struct AgentConfig ca = config(&allowed_a, AGENT_MAINTENANCE);
    struct AgentConfig cb = config(&allowed_b, AGENT_ACHIEVEMENT);
    struct Agent *a, *b, *peer;
    CHECK(AgentAsyncCreate(context, local, &ca, 3, &a) == AGENT_OK);
    CHECK(AgentAsyncCreate(context, worker.port, &cb, 1, &b) == AGENT_OK);
    CHECK(AgentAsyncCreate(context, local, &ca, 1, &peer) == AGENT_OK);
    CHECK(AgentDestroy(a) == AGENT_BUSY && AgentAsyncBind(context, local, 0) == AGENT_BUSY);
    const struct AgentObservation first = {1, 4}, second = {1, 7}, satisfied = {1, 0};
    const struct AgentObservation bad = {1, -1};
    ULONG id1, id2, id3, id4, id;
    CHECK(AgentStep(a, &first) == AGENT_INVALID);
    CHECK(AgentAsyncSubmit(b, &first, &id) == AGENT_DENIED && !id);
    CHECK(AgentAsyncSubmit(a, &bad, &id) == AGENT_INVALID && !id && !receive(local));
    allowed_b = TRUE;

    struct AgentSubscription *tiny, *filtered;
    CHECK(AgentAsyncSubscribe(a, AGENT_OBSERVATION_EVENT | AGENT_TERMINAL_EVENT, 1, &tiny) == AGENT_OK);
    CHECK(AgentAsyncSubscribe(b, AGENT_TERMINAL_EVENT, 2, &filtered) == AGENT_OK);
    CHECK(AgentAsyncSubmit(a, &first, &id1) == AGENT_PENDING);
    CHECK(AgentAsyncSubmit(a, &second, &id2) == AGENT_PENDING);
    CHECK(AgentAsyncSubmit(a, &first, &id3) == AGENT_PENDING);
    CHECK(id1 < id2 && id2 < id3);
    CHECK(AgentAsyncSubmit(a, &first, &id) == AGENT_FULL && !id);
    CHECK(AgentAsyncSubmit(peer, &first, &id) == AGENT_FULL && !id);
    struct AgentPacket *p1 = receive(local), *p2 = receive(local), *p3 = receive(local);
    CHECK(p1 && p2 && p3 && p1->id == id1 && p2->id == id2 && p3->id == id3);
    CHECK(AgentAsyncRelease(context, id1) == AGENT_BUSY);
    apply(p2);
    CHECK(AgentAsyncPump(context, 1) == AGENT_MORE);
    CHECK(expect(context, id2, AGENT_APPLIED, AGENT_EFFECT_APPLIED, 14, TRUE));
    CHECK(AgentAsyncCancel(context, id2) == AGENT_TOO_LATE);
    CHECK(AgentAsyncSubmit(peer, &first, &id) == AGENT_FULL && !id);
    CHECK(AgentAsyncRelease(context, id2) == AGENT_OK);
    CHECK(AgentAsyncCancel(context, id1) == AGENT_OK);
    CHECK(AgentAsyncCancel(context, id1) == AGENT_TOO_LATE);
    struct AgentPacket *cancel = receive(local);
    CHECK(cancel && cancel->kind == AGENT_CANCEL && cancel->id == id1);
    ReplyMsg(&cancel->message);
    CHECK(AgentAsyncPump(context, 4) == AGENT_OK);
    CHECK(expect(context, id1, AGENT_CANCELLED, AGENT_EFFECT_UNKNOWN, 0, FALSE));
    CHECK(AgentAsyncCancel(context, id1) == AGENT_TOO_LATE);
    CHECK(AgentAsyncEnd(a, TRUE) == AGENT_BUSY && AgentAsyncClose(context) == AGENT_BUSY);
    apply(p1);
    CHECK(AgentAsyncPump(context, 4) == AGENT_OK);
    CHECK(expect(context, id1, AGENT_CANCELLED, AGENT_EFFECT_APPLIED, 0, TRUE));
    CHECK(AgentAsyncRelease(context, id1) == AGENT_OK);

    /* Treat p3 as stalled. Queue its cancel and leave both references
     * outstanding while another endpoint progresses and then detaches.
     */
    CHECK(AgentAsyncCancel(context, id3) == AGENT_OK);
    CHECK(AgentAsyncRelease(context, id3) == AGENT_OK);
    CHECK(AgentAsyncSubmit(a, &first, &id1) == AGENT_PENDING);
    CHECK(AgentAsyncSubmit(a, &first, &id2) == AGENT_PENDING);
    CHECK(AgentAsyncSubmit(peer, &first, &id) == AGENT_FULL);
    CHECK(AgentAsyncSubmit(b, &first, &id4) == AGENT_PENDING);
    CHECK(id4 > id3);
    struct AgentAsyncResult threaded;
    do {
        CHECK(AgentAsyncPump(context, 4) == AGENT_OK);
        CHECK(AgentAsyncInspect(context, id4, &threaded) == AGENT_OK);
        if (threaded.outcome == AGENT_PENDING)
            Wait(AgentAsyncSignal(context));
    } while (threaded.outcome == AGENT_PENDING);
    CHECK(expect(context, id4, AGENT_APPLIED, AGENT_EFFECT_APPLIED, 8, TRUE));
    CHECK(AgentAsyncRelease(context, id4) == AGENT_OK);
    CHECK(AgentAsyncSubmit(b, &satisfied, &id) == AGENT_ACHIEVED && !id);
    CHECK(AgentAsyncSubmit(b, &first, &id) == AGENT_ACHIEVED && !id);
    struct AgentAsyncStats stats;
    CHECK(AgentAsyncAccounting(context, &stats) == AGENT_OK &&
          stats.charged == 3 && stats.provider_held == 3 && !stats.terminal_retained);

    struct AgentEvent event;
    struct AgentEventCursor cursor;
    CHECK(AgentAsyncEvents(filtered, &event, &cursor) == AGENT_OK &&
          event.kind == AGENT_TERMINAL_EVENT && event.operation == id4 && !cursor.lost);
    CHECK(AgentAsyncEvents(filtered, &event, &cursor) == AGENT_EMPTY);
    CHECK(AgentAsyncEvents(tiny, &event, &cursor) == AGENT_OK &&
          event.kind == AGENT_OBSERVATION_EVENT && event.sequence == 1 && cursor.lost);
    CHECK(AgentAsyncEvents(tiny, &event, &cursor) == AGENT_LOST);
    CHECK(expect(context, id2, AGENT_PENDING, AGENT_EFFECT_UNKNOWN, 0, FALSE));
    struct AgentEventCursor old = cursor;
    old.watermark--;
    CHECK(AgentAsyncResync(tiny, &old) == AGENT_INVALID);
    CHECK(AgentAsyncResync(tiny, &cursor) == AGENT_OK);
    CHECK(AgentAsyncEvents(tiny, &event, &cursor) == AGENT_EMPTY && !cursor.lost);
    CHECK(AgentAsyncUnsubscribe(filtered) == AGENT_OK);
    CHECK(AgentAsyncEnd(b, TRUE) == AGENT_OK && AgentAsyncBind(context, worker.port, 0) == AGENT_OK);
    Signal(&process->pr_Task, SIGBREAKF_CTRL_C);
    ChildWait(child);
    ChildFree(child);
    FreeSignal(signal);
    CHECK(AgentAsyncEnd(a, TRUE) == AGENT_BUSY);
    CHECK(AgentAsyncBind(context, local, 0) == AGENT_BUSY);

    /* Work reply wins physical return but loses the owner commit race. */
    cancel = receive(local);
    p1 = receive(local);
    p2 = receive(local);
    CHECK(cancel && cancel->id == id3 && p1 && p1->id == id1 && p2 && p2->id == id2);
    apply(p1);
    CHECK(AgentAsyncCancel(context, id1) == AGENT_OK);
    CHECK(AgentAsyncPump(context, 4) == AGENT_OK);
    CHECK(expect(context, id1, AGENT_CANCELLED, AGENT_EFFECT_APPLIED, 0, FALSE));
    struct AgentPacket *cancel1 = receive(local);
    CHECK(cancel1 && cancel1->id == id1 && cancel1->kind == AGENT_CANCEL);
    ReplyMsg(&cancel1->message);
    CHECK(AgentAsyncPump(context, 4) == AGENT_OK);
    CHECK(expect(context, id1, AGENT_CANCELLED, AGENT_EFFECT_APPLIED, 0, TRUE));
    CHECK(AgentAsyncEvents(tiny, &event, &cursor) == AGENT_OK &&
          event.kind == AGENT_TERMINAL_EVENT && event.operation == id1 && !cursor.lost);
    CHECK(AgentAsyncEvents(tiny, &event, &cursor) == AGENT_EMPTY);
    CHECK(AgentAsyncRelease(context, id1) == AGENT_OK);

    /* A legitimate returned work node with stale logical metadata
     * frees transport ownership through identity, but its result is ignored.
     */
    p2->id = id3;
    apply(p2);
    apply(p3);
    ReplyMsg(&cancel->message);
    CHECK(AgentAsyncPump(context, 4) == AGENT_OK);
    CHECK(expect(context, id2, AGENT_FAILED_UNKNOWN_EFFECT, AGENT_EFFECT_UNKNOWN, 0, TRUE));
    CHECK(AgentAsyncInspect(context, id3, &(struct AgentAsyncResult){0}) == AGENT_INVALID);
    CHECK(AgentAsyncRelease(context, id2) == AGENT_OK);
    CHECK(AgentAsyncAccounting(context, &stats) == AGENT_OK && !stats.charged &&
          !stats.provider_held && !stats.terminal_retained && stats.invalid_replies == 1);

    CHECK(AgentAsyncUnsubscribe(tiny) == AGENT_OK);
    const struct AgentObservation fail = {1, 99};
    CHECK(AgentAsyncSubmit(a, &fail, &id) == AGENT_PENDING);
    CHECK(AgentAsyncEnd(a, FALSE) == AGENT_OK);
    ULONG refused;
    CHECK(AgentAsyncSubmit(a, &first, &refused) == AGENT_STOPPED && !refused);
    struct AgentPacket *failure = receive(local);
    CHECK(failure && failure->id == id);
    apply(failure);
    CHECK(AgentAsyncPump(context, 4) == AGENT_OK);
    CHECK(expect(context, id, AGENT_FAILED_NO_EFFECT, AGENT_EFFECT_ABSENT, 0, TRUE));
    CHECK(AgentAsyncRelease(context, id) == AGENT_OK);
    CHECK(AgentAsyncEnd(a, TRUE) == AGENT_OK && AgentAsyncEnd(peer, TRUE) == AGENT_OK);
    CHECK(AgentAsyncBind(context, local, 0) == AGENT_OK);
    DeleteMsgPort(local);
    CHECK(AgentAsyncClose(context) == AGENT_OK);
    puts("PASS native deferred authority, two providers, out-of-order work, cancellation races, "
         "stale metadata, overflow, resync, independent progress and teardown");
    return 0;
}

static int benchmark(void)
{
    struct MsgPort *provider = CreateMsgPort(), *timer_port = CreateMsgPort();
    CHECK(provider && timer_port);
    struct IORequest *io = CreateIORequest(timer_port, sizeof(struct timerequest));
    CHECK(io && !OpenDevice((CONST_STRPTR)"timer.device", UNIT_ECLOCK, io, 0));
    TimerBase = io->io_Device;
    struct AgentAsyncLimits limits = {4, 2, 2, 2, 4, 0, 0};
    struct AgentAsync *context;
    ULONG before = AvailMem(MEMF_ANY);
    CHECK(AgentAsyncOpen(&limits, &context) == AGENT_OK);
    ULONG after_open = AvailMem(MEMF_ANY);
    CHECK(AgentAsyncBind(context, provider, 4) == AGENT_OK);
    ULONG after_bind = AvailMem(MEMF_ANY);
    BOOL allowed = TRUE;
    struct AgentConfig setup = config(&allowed, AGENT_MAINTENANCE);
    struct Agent *agent;
    CHECK(AgentAsyncCreate(context, provider, &setup, 4, &agent) == AGENT_OK);
    ULONG after_agent = AvailMem(MEMF_ANY);
    struct AgentSubscription *sub;
    CHECK(AgentAsyncSubscribe(agent, AGENT_TERMINAL_EVENT, 4, &sub) == AGENT_OK);
    ULONG after_sub = AvailMem(MEMF_ANY);
    struct AgentAsyncStats stats;
    CHECK(AgentAsyncAccounting(context, &stats) == AGENT_OK);
    printf("METRIC context=%lu endpoint=%lu agent=%lu sub=%lu library_allocated=%lu\n",
           (unsigned long)(before - after_open), (unsigned long)(after_open - after_bind),
           (unsigned long)(after_bind - after_agent), (unsigned long)(after_agent - after_sub),
           (unsigned long)stats.allocated_bytes);
    CHECK(AgentAsyncUnsubscribe(sub) == AGENT_OK);
    const struct AgentObservation observation = {1, 4};
    ULONG hz;
    unsigned long long start = clock_ticks(&hz);
    printf("METRIC hz=%lu pair=%llu operations=%u\n", (unsigned long)hz, clock_ticks(&hz) - start, TRIALS);
    for (int sample = 0; sample < SAMPLES; sample++) {
        start = clock_ticks(&hz);
        for (int i = 0; i < TRIALS; i += 4) {
            ULONG ids[4];
            for (unsigned j = 0; j < 4; j++)
                CHECK(AgentAsyncSubmit(agent, &observation, &ids[j]) == AGENT_PENDING);
            struct AgentPacket *packets[4];
            for (unsigned j = 0; j < 4; j++) {
                packets[j] = receive(provider);
                CHECK(packets[j] && packets[j]->id == ids[j]);
            }
            for (int j = 3; j >= 0; j--)
                apply(packets[j]);
            CHECK(AgentAsyncPump(context, 5) == AGENT_OK);
            for (unsigned j = 0; j < 4; j++) {
                CHECK(expect(context, ids[j], AGENT_APPLIED, AGENT_EFFECT_APPLIED, 8, TRUE));
                CHECK(AgentAsyncRelease(context, ids[j]) == AGENT_OK);
            }
        }
        printf("METRIC sample=%d ticks=%llu\n", sample, clock_ticks(&hz) - start);
    }
    CHECK(AgentAsyncEnd(agent, TRUE) == AGENT_OK && AgentAsyncBind(context, provider, 0) == AGENT_OK);
    CHECK(AgentAsyncClose(context) == AGENT_OK);
    printf("METRIC available_before=%lu available_after=%lu\n",
           (unsigned long)before, (unsigned long)AvailMem(MEMF_ANY));
    CloseDevice(io);
    DeleteIORequest(io);
    DeleteMsgPort(timer_port);
    DeleteMsgPort(provider);
    return 0;
}

/* Terminal process for this disposable guest only. The stalled provider
 * never returns either of its packets. No close/open or reclamation is
 * attempted after this oracle, and the boot runner shuts down the guest.
 */
static int permanent_stall(void)
{
    struct AgentAsyncLimits limits = {2, 2, 2, 0, 0, 0, 0};
    struct AgentAsync *context;
    CHECK(AgentAsyncOpen(&limits, &context) == AGENT_OK);
    struct MsgPort *dead_end = CreateMsgPort(), *healthy = CreateMsgPort();
    CHECK(dead_end && healthy);
    CHECK(AgentAsyncBind(context, dead_end, 1) == AGENT_OK);
    CHECK(AgentAsyncBind(context, healthy, 1) == AGENT_OK);
    BOOL allowed = TRUE;
    struct AgentConfig cfg = config(&allowed, AGENT_MAINTENANCE);
    struct Agent *a, *b;
    CHECK(AgentAsyncCreate(context, dead_end, &cfg, 1, &a) == AGENT_OK);
    CHECK(AgentAsyncCreate(context, healthy, &cfg, 1, &b) == AGENT_OK);
    const struct AgentObservation obs = {1, 4};
    ULONG stalled, id;
    CHECK(AgentAsyncSubmit(a, &obs, &stalled) == AGENT_PENDING && receive(dead_end));
    CHECK(AgentAsyncSubmit(b, &obs, &id) == AGENT_PENDING);
    struct AgentAsyncStats stats;
    CHECK(AgentAsyncAccounting(context, &stats) == AGENT_OK && stats.charged == limits.operations);
    CHECK(AgentAsyncCancel(context, stalled) == AGENT_OK && receive(dead_end));
    CHECK(AgentAsyncRelease(context, stalled) == AGENT_OK);
    for (unsigned i = 0; i < 4; i++) {
        Delay(2);
        ULONG refused;
        CHECK(AgentAsyncSubmit(a, &obs, &refused) == AGENT_FULL && !refused);
        CHECK(AgentAsyncEnd(a, TRUE) == AGENT_BUSY && AgentAsyncClose(context) == AGENT_BUSY &&
              AgentAsyncBind(context, dead_end, 0) == AGENT_BUSY);
        if (i)
            CHECK(AgentAsyncSubmit(b, &obs, &id) == AGENT_PENDING);
        struct AgentPacket *work = receive(healthy);
        CHECK(work && work->id == id);
        apply(work);
        CHECK(AgentAsyncPump(context, 4) == AGENT_OK);
        CHECK(expect(context, id, AGENT_APPLIED, AGENT_EFFECT_APPLIED, 8, TRUE));
        CHECK(AgentAsyncRelease(context, id) == AGENT_OK);
        CHECK(AgentAsyncAccounting(context, &stats) == AGENT_OK && stats.charged == 1 &&
              stats.provider_held == 1 && stats.terminal_retained == 0);
    }
    CHECK(AgentAsyncEnd(b, TRUE) == AGENT_OK && AgentAsyncBind(context, healthy, 0) == AGENT_OK);
    DeleteMsgPort(healthy);
    printf("PASS cancel at full capacity and no reply through guest shutdown: "
           "charged=%lu provider_held=%lu client_retained=%lu\n",
           (unsigned long)stats.charged, (unsigned long)stats.provider_held,
           (unsigned long)stats.terminal_retained);
    return 0;
}
#else
static int fault(void)
{
    struct AgentAsyncLimits limits = {4, 2, 2, 2, 4, 1, 0};
    struct AgentAsync *context = (struct AgentAsync *)&limits;
    ULONG before = AvailMem(MEMF_ANY);
    CHECK(AgentAsyncOpen(&limits, &context) == AGENT_NO_MEMORY && !context);
    limits.flags = 2;
    CHECK(AgentAsyncOpen(&limits, &context) == AGENT_NO_MEMORY && !context);
    CHECK(before == AvailMem(MEMF_ANY));
    limits.flags = 0;
    CHECK(AgentAsyncOpen(&limits, &context) == AGENT_OK);
    CHECK(AgentAsyncClose(context) == AGENT_OK && before == AvailMem(MEMF_ANY));
    puts("PASS injected storage and port failure, no retained allocation, successful retry");
    return 0;
}
#endif

int main(int argc, char **argv)
{
    puts("D2 mode=library");
    ULONG before = AvailMem(MEMF_ANY);
    AgentsBase = OpenLibrary((CONST_STRPTR)"agents.library", 2);
    CHECK(AgentsBase);
    ULONG opened = AvailMem(MEMF_ANY);
    printf("METRIC module_free_before=%lu module_free_open=%lu\n",
           (unsigned long)before, (unsigned long)opened);
#ifdef AGENTS_TEST_ALLOCATOR
    (void)argc;
    (void)argv;
    CHECK(!fault());
#else
    if (argc == 2 && !strcmp(argv[1], "--stall")) {
        CHECK(!permanent_stall());
        puts("D2 COMPLETE");
        fflush(stdout);
        /* Keep the owner alive through shutdown, with both packets
         * still held by the provider and no attempt to reclaim them.
         */
        SystemTags((CONST_STRPTR)"C:Shutdown", TAG_DONE);
        puts("FAIL scratch guest shutdown returned");
        return 20;
    }
    const char *mode = argc == 2 ? argv[1] : "";
    if (!strcmp(mode, "--consolidation"))
        CHECK(!consolidated());
    if (!*mode || !strcmp(mode, "--oracles"))
        CHECK(!oracles());
    if (!*mode || !strcmp(mode, "--metrics"))
        CHECK(!benchmark());
#endif
    RemLibrary(AgentsBase);
    CHECK(AgentsBase->lib_Flags & LIBF_DELEXP);
    CloseLibrary(AgentsBase);
    CHECK(!library_listed());
    printf("METRIC module_free_after=%lu\n", (unsigned long)AvailMem(MEMF_ANY));
    puts("D2 COMPLETE");
    return 0;
}
