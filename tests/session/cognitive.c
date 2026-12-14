/* SE1 A4.3: streamed D3 generation through the session layer on native
 * hosted AROS. Requires agents.library v3, inference.library v4 and the
 * qualified SmolLM2 fixture at SYS:d3.model. The application owns the
 * cognitive binding; the session observes the D3 operation through
 * AgentSessionTrackOutput and an AgentCogRead counter, and an attached
 * observer reads pieces only when told by session events. */
#include <devices/timer.h>
#include <exec/memory.h>
#include <libraries/agents_session.h>
#include <libraries/inference.h>
#include <proto/agents.h>
#include <proto/exec.h>
#include <proto/timer.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { printf("FAIL line %d: %s\n", __LINE__, #expr); \
    fflush(stdout); return 20; } } while (0)

struct Library *AgentsBase;
struct Device *TimerBase;

/* Same fixture, prompt and expected stream as the accepted D3 client. */
static const char prefix[] = "The capital of ";
static const char suffix[] = "France is";
static const ULONG tokens[] = {
    7042, 30, 7042, 314, 260, 3995, 2240, 281, 4649, 284, 260, 1796, 29, 30489, 2240, 281
};
static const char *const pieces[] = {
    " Paris", ".", " Paris", " is", " the", " largest", " city", " in",
    " France", " and", " the", " second", "-", "largest", " city", " in"
};
enum { COUNT = sizeof(tokens) / sizeof(tokens[0]) };

static struct AgentAsync *context;
static struct AgentCognitive *cog;
static struct AgentSession *session;
static struct AgentAttachment *ui;
static ULONG text_source;
static unsigned counter_calls;

static unsigned long long ticks(void)
{
    struct EClockVal clock;
    ReadEClock(&clock);
    return ((unsigned long long)clock.ev_hi << 32) | clock.ev_lo;
}

/* The adapter: D3 piece count of one operation, read without copying. */
static LONG cog_count(APTR data, ULONG operation, ULONG *count)
{
    struct AgentCognitiveResult result = {0};
    counter_calls++;
    LONG status = AgentCogRead((struct AgentCognitive *)data, operation, &result);
    if (status == AGENT_OK)
        *count = result.available_pieces;
    return status;
}

static enum AgentDecision decide(APTR data, const struct AgentObservation *o, struct AgentAction *a)
{
    (void)data;
    if (o->kind != 1)
        return AGENT_BAD_OBSERVATION;
    *a = (struct AgentAction){1, o->value};
    return AGENT_PROPOSE;
}

static BOOL permit(APTR data, const struct AgentAction *a)
{
    (void)data;
    return a->capability == 1 && a->argument == 1;
}

struct Seen {
    ULONG outputs, pieces, finished_outcome, finished_flags;
    LONG last_value;
    BOOL operation_final, finished;
    unsigned long long first_output, finish;
};

/* Observer side: read only the pieces announced by session events. */
static int observe(ULONG run, ULONG id, struct Seen *seen)
{
    struct AgentSessionEvent e;
    LONG status;
    while ((status = AgentSessionNext(ui, &e)) == AGENT_OK) {
        if (e.run != run)
            continue;
        if (e.kind == AGENT_SE_OUTPUT) {
            CHECK(e.detail == id && e.value > seen->last_value && !seen->operation_final &&
                  !seen->finished && e.value <= COUNT && e.flags == AGENT_OUTPUT_TEXT_BYTES &&
                  (ULONG)e.outcome == text_source);
            if (!seen->outputs++)
                seen->first_output = ticks();
            for (ULONG n = (ULONG)seen->last_value + 1; n <= (ULONG)e.value; n++) {
                unsigned char bytes[256];
                struct AgentCognitiveResult piece = {.sequence = n, .data = bytes,
                                                     .capacity = sizeof(bytes)};
                CHECK(AgentCogRead(cog, id, &piece) == AGENT_OK);
                CHECK(piece.token == tokens[n - 1] && piece.bytes == strlen(pieces[n - 1]) &&
                      !memcmp(bytes, pieces[n - 1], piece.bytes));
                seen->pieces++;
            }
            seen->last_value = e.value;
        } else if (e.kind == AGENT_SE_OPERATION && e.outcome != AGENT_PENDING) {
            CHECK(e.detail == id && !seen->finished);
            seen->operation_final = TRUE;
        } else if (e.kind == AGENT_SE_RUN_FINISHED) {
            CHECK(seen->operation_final);
            seen->finished = TRUE;
            seen->finished_outcome = e.outcome;
            seen->finished_flags = e.flags;
            seen->finish = ticks();
        }
    }
    CHECK(status == AGENT_EMPTY);
    return 0;
}

static int drive(ULONG run, ULONG id, BOOL cancel, struct Seen *seen, unsigned *pumps)
{
    BOOL cancelled = FALSE;
    while (!seen->finished) {
        LONG status;
        while ((status = AgentAsyncPump(context, 4)) == AGENT_MORE)
            ;
        CHECK(status == AGENT_OK);
        CHECK(AgentSessionPump(session) == AGENT_OK);
        ++*pumps;
        CHECK(!observe(run, id, seen));
        if (cancel && !cancelled && seen->pieces) {
            /* The observer cancels its own run mid-stream. */
            CHECK(AgentSessionCancel(session, ui, run) == AGENT_OK);
            cancelled = TRUE;
            continue;
        }
        if (!seen->finished)
            Wait(AgentAsyncSignal(context));
    }
    return 0;
}

static int submit_run(const char *name, struct AgentCognitiveBinding *binding, ULONG *run, ULONG *id)
{
    struct AgentCognitiveFragment fragments[] = {
        {prefix, sizeof(prefix) - 1, 10, 42}, {suffix, sizeof(suffix) - 1, 11, 42}
    };
    struct AgentCognitiveRequest request = {.observation = {1, 1}, .fragments = fragments,
        .fragment_count = 2, .tokens = COUNT};
    CHECK(AgentSessionStart(session, ui, (const UBYTE *)name, strlen(name), run) == AGENT_OK);
    CHECK(AgentCogSubmit(binding, &request, id) == AGENT_PENDING);
    CHECK(AgentSessionTrackOutput(session, *run, *id, text_source) == AGENT_OK);
    return 0;
}

static int stream(struct AgentCognitiveBinding *binding)
{
    ULONG run, id;
    struct Seen seen = {0};
    struct AgentRunInfo info;
    unsigned pumps = 0;
    unsigned long long start = ticks();
    CHECK(!submit_run("stream", binding, &run, &id));
    CHECK(AgentSessionComplete(session, run, AGENT_RUN_SUCCESS, 0) == AGENT_OK);
    CHECK(AgentCogRelease(cog, id) == AGENT_BUSY);
    CHECK(!drive(run, id, FALSE, &seen, &pumps));
    CHECK(seen.pieces == COUNT && seen.last_value == COUNT);
    CHECK(seen.finished_outcome == AGENT_RUN_SUCCESS &&
          seen.finished_flags == AGENT_RUN_APPLIED_EFFECT);
    struct AgentSessionSnapshot snap;
    struct AgentOperationInfo op;
    CHECK(AgentSessionRunInfo(session, run, &info) == AGENT_OK &&
          info.state == AGENT_RUN_FINISHED && info.pending == 0);
    CHECK(AgentSessionSnapshot(session, &snap) == AGENT_OK &&
          AgentSessionOperationAt(session, snap.sequence, run, 0, &op) == AGENT_OK &&
          op.output == COUNT && op.kind == AGENT_OUTPUT_TEXT_BYTES && op.quiescent);
    struct AgentCognitiveResult result = {0};
    CHECK(AgentCogRead(cog, id, &result) == AGENT_OK && result.terminal &&
          result.native_status == INF_OK && result.last_sequence == COUNT);
    unsigned calls = counter_calls;
    CHECK(AgentCogRelease(cog, id) == AGENT_OK);   /* owner releases after the session saw it */
    CHECK(AgentSessionPump(session) == AGENT_OK && counter_calls == calls);
    CHECK(AgentSessionRelease(session, run) == AGENT_OK);
    printf("METRIC stream pieces=%lu output_events=%lu session_pumps=%u counter_calls=%u "
           "first_output_ticks=%llu finish_ticks=%llu\n",
           (unsigned long)seen.pieces, (unsigned long)seen.outputs, pumps, counter_calls,
           seen.first_output - start, seen.finish - start);
    puts("PASS D3 generation streamed through session events: 16 pieces, byte and token parity, "
         "output before the operation's final event and the run's finish");
    return 0;
}

static int cancel_midstream(struct AgentCognitiveBinding *binding)
{
    ULONG run, id;
    struct Seen seen = {0};
    struct AgentRunInfo info;
    unsigned pumps = 0;
    CHECK(!submit_run("cancel", binding, &run, &id));
    CHECK(!drive(run, id, TRUE, &seen, &pumps));
    struct AgentCognitiveResult result = {0};
    CHECK(AgentCogRead(cog, id, &result) == AGENT_OK && result.terminal);
    struct AgentAsyncResult state;
    CHECK(AgentAsyncInspect(context, id, &state) == AGENT_OK && state.quiescent &&
          state.outcome == AGENT_CANCELLED);
    CHECK(seen.finished_outcome == AGENT_RUN_CANCELLED);
    struct AgentSessionSnapshot snap;
    struct AgentOperationInfo op;
    CHECK(AgentSessionRunInfo(session, run, &info) == AGENT_OK &&
          info.state == AGENT_RUN_FINISHED);
    CHECK(AgentSessionSnapshot(session, &snap) == AGENT_OK &&
          AgentSessionOperationAt(session, snap.sequence, run, 0, &op) == AGENT_OK &&
          op.output == (ULONG)seen.last_value && op.output == seen.pieces);
    if (result.last_sequence < COUNT) {
        /* Cancelled with a committed prefix: the effect is applied, and the
         * session reports exactly the pieces the backend committed. */
        CHECK(result.native_status == INF_CANCELED && result.effect == AGENT_EFFECT_APPLIED &&
              (result.native_flags & INF_ASYNC_EFFECTS_COMMITTED) &&
              seen.pieces == result.last_sequence &&
              seen.finished_flags == AGENT_RUN_APPLIED_EFFECT);
    } else {
        /* The backend finished before the cancel reached it. */
        CHECK(result.native_status == INF_OK && seen.pieces == COUNT);
    }
    printf("METRIC cancel committed_pieces=%lu native_status=%ld output_events=%lu\n",
           (unsigned long)result.last_sequence, (long)result.native_status,
           (unsigned long)seen.outputs);
    CHECK(AgentCogRelease(cog, id) == AGENT_OK);
    CHECK(AgentSessionRelease(session, run) == AGENT_OK);
    puts("PASS mid-stream cancel by the observer: cancelled run, committed prefix reported "
         "as output with applied effect, quiescence before release");
    return 0;
}

/* One generation outside any session, so first-use allocations of D3,
 * inference.library and the backend are not attributed to the session. */
static int warm_up(struct AgentCognitiveBinding *binding)
{
    struct AgentCognitiveFragment fragment = {prefix, sizeof(prefix) - 1, 10, 42};
    struct AgentCognitiveRequest request = {.observation = {1, 1}, .fragments = &fragment,
        .fragment_count = 1, .tokens = 2};
    struct AgentCognitiveResult result = {0};
    ULONG id;
    CHECK(AgentCogSubmit(binding, &request, &id) == AGENT_PENDING);
    for (;;) {
        LONG status;
        while ((status = AgentAsyncPump(context, 4)) == AGENT_MORE)
            ;
        CHECK(status == AGENT_OK && AgentCogRead(cog, id, &result) == AGENT_OK);
        if (result.terminal)
            break;
        Wait(AgentAsyncSignal(context));
    }
    CHECK(AgentCogRelease(cog, id) == AGENT_OK);
    return 0;
}

int main(void)
{
    puts("SE1 A4.3 streamed D3 generation through the session layer");
    struct MsgPort *timer_port = CreateMsgPort();
    CHECK(timer_port);
    struct IORequest *io = CreateIORequest(timer_port, sizeof(struct timerequest));
    CHECK(io && !OpenDevice((CONST_STRPTR)"timer.device", UNIT_ECLOCK, io, 0));
    TimerBase = io->io_Device;
    struct EClockVal hz;
    printf("METRIC eclock_hz=%lu\n", (unsigned long)ReadEClock(&hz));
    AgentsBase = OpenLibrary((CONST_STRPTR)"agents.library", 3);
    CHECK(AgentsBase);

    struct AgentAsyncLimits limits = {4, 3, 2, 1, 2, 0, 0};
    CHECK(AgentAsyncOpen(&limits, &context) == AGENT_OK);
    struct MsgPort *port = CreateMsgPort();
    CHECK(port && AgentAsyncBind(context, port, 1) == AGENT_OK);
    struct AgentConfig config = {.objective = AGENT_MAINTENANCE, .decide = decide,
        .capability = 1, .validate = permit, .authorize = permit};
    struct Agent *member;
    CHECK(AgentAsyncCreate(context, port, &config, 1, &member) == AGENT_OK);
    struct AgentCognitiveModel model = {.mode = AGENT_COG_GENERATION,
                                        .path = (CONST_STRPTR)"SYS:d3.model"};
    CHECK(AgentCogOpen(context, &model, &cog) == AGENT_OK);
    struct AgentCognitivePolicy policy = {.agent = {.objective = AGENT_MAINTENANCE,
        .decide = decide, .capability = 1, .validate = permit, .authorize = permit}};
    struct AgentCognitiveBinding *binding;
    CHECK(AgentCogBind(cog, &policy, &binding) == AGENT_OK);

    CHECK(!warm_up(binding));
    ULONG before = AvailMem(MEMF_ANY);
    struct AgentSessionLimits sl = {4, 2, 2, 64, 2, 16, 16, 0, 1, 0};
    CHECK(AgentSessionOpen(context, member, &sl, &session) == AGENT_OK);
    CHECK(AgentSessionAddSource(session, AGENT_OUTPUT_TEXT_BYTES, cog_count, cog, &text_source) ==
          AGENT_OK);
    CHECK(AgentSessionAttach(session, AGENT_RIGHT_START | AGENT_RIGHT_CANCEL_OWN, &ui) == AGENT_OK);
    CHECK(!stream(binding));
    CHECK(!cancel_midstream(binding));
    CHECK(AgentSessionDetach(ui) == AGENT_OK && AgentSessionClose(session) == AGENT_OK);
    ULONG after = AvailMem(MEMF_ANY);
    printf("MEMORY session with two D3 runs after a warm-up generation: delta %ld bytes\n",
           (long)(before - after));
    CHECK(before == after);

    CHECK(AgentCogUnbind(binding) == AGENT_OK && AgentCogClose(cog) == AGENT_OK);
    CHECK(AgentAsyncEnd(member, TRUE) == AGENT_OK && AgentAsyncBind(context, port, 0) == AGENT_OK);
    CHECK(AgentAsyncClose(context) == AGENT_OK);
    DeleteMsgPort(port);
    CloseLibrary(AgentsBase);
    CloseDevice(io);
    DeleteIORequest(io);
    DeleteMsgPort(timer_port);
    puts("SE1 COMPLETE");
    return 0;
}
