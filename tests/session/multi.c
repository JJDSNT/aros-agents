/* SE1 A4.4: two cognitive contexts, with different models, in one D2
 * context, one session and one run, on native hosted AROS.
 *
 * SYS:gen.model is the qualified SmolLM2 GGUF fixture, SYS:snn.model the
 * E2 synthetic LIF (1 input, 3 outputs). With the argument "fault" (fault
 * stage library) the generation context is driven into R1 quarantine
 * exhaustion while the temporal one keeps working.
 */
#include <exec/memory.h>
#include <libraries/agents_session.h>
#include <libraries/inference.h>
#include <proto/agents.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { printf("FAIL line %d: %s\n", __LINE__, #expr); \
    fflush(stdout); return 20; } } while (0)

struct Library *AgentsBase;

static const char prompt[] = "The capital of France is";
static const ULONG tokens[] = {
    7042, 30, 7042, 314, 260, 3995, 2240, 281, 4649, 284, 260, 1796, 29, 30489, 2240, 281
};
static const char *const pieces[] = {
    " Paris", ".", " Paris", " is", " the", " largest", " city", " in",
    " France", " and", " the", " second", "-", "largest", " city", " in"
};
enum { COUNT = sizeof(tokens) / sizeof(tokens[0]), R1_EXHAUST = 7 };

static struct AgentAsync *context;
static struct AgentSession *session;
static struct AgentCognitive *gen, *snn;
static struct AgentCognitiveBinding *ga, *gb, *sa;
static ULONG text_source, vector_source;
static unsigned transitions;

static LONG count_text(APTR data, ULONG operation, ULONG *count)
{
    struct AgentCognitiveResult r = {0};
    LONG status = AgentCogRead((struct AgentCognitive *)data, operation, &r);
    if (status == AGENT_OK)
        *count = r.available_pieces;
    return status;
}

static LONG consume_text(APTR data, ULONG operation, ULONG position)
{
    return AgentCogConsume((struct AgentCognitive *)data, operation, position);
}

static LONG count_vector(APTR data, ULONG operation, ULONG *count)
{
    struct AgentCognitiveResult r = {0};
    LONG status = AgentCogRead((struct AgentCognitive *)data, operation, &r);
    if (status == AGENT_OK)
        *count = r.terminal && r.native_status == INF_OK;
    return status;
}

static enum AgentDecision decide(APTR data, const struct AgentObservation *o, struct AgentAction *a)
{
    (void)data;
    *a = (struct AgentAction){1, o->value};
    return AGENT_PROPOSE;
}

static BOOL permit(APTR data, const struct AgentAction *a)
{
    (void)data;
    return a->capability == 1 && a->argument == 1;
}

static struct AgentCognitivePolicy policy(ULONG flags)
{
    return (struct AgentCognitivePolicy){.agent = {.objective = AGENT_MAINTENANCE,
        .decide = decide, .capability = 1, .validate = permit, .authorize = permit, .flags = flags}};
}

static LONG pump(void)
{
    LONG status;
    do {
        status = AgentAsyncPump(context, 4);
        if (status == AGENT_FAILED_UNKNOWN_EFFECT) {
            transitions++; /* R1 reports a disable once */
            status = AGENT_MORE;
        }
    } while (status == AGENT_MORE);
    if (status == AGENT_OK && session)
        status = AgentSessionPump(session);
    return status;
}

static int read_result(struct AgentCognitive *cog, ULONG id, struct AgentCognitiveResult *r)
{
    memset(r, 0, sizeof(*r));
    CHECK(AgentCogRead(cog, id, r) == AGENT_OK);
    return 0;
}

static int wait_terminal(struct AgentCognitive *cog, ULONG id, struct AgentCognitiveResult *r)
{
    for (;;) {
        CHECK(pump() == AGENT_OK && !read_result(cog, id, r));
        if (r->terminal)
            return 0;
        Wait(AgentAsyncSignal(context));
    }
}

static int submit_text(struct AgentCognitiveBinding *b, ULONG count, ULONG retention, ULONG *id)
{
    struct AgentCognitiveFragment fragment = {prompt, sizeof(prompt) - 1, 1, 1};
    struct AgentCognitiveRequest request = {.observation = {1, 1}, .fragments = &fragment,
        .fragment_count = 1, .tokens = count, .retention = retention};
    CHECK(AgentCogSubmit(b, &request, id) == AGENT_PENDING);
    return 0;
}

static int submit_vector(ULONG ticks, ULONG *id)
{
    static const double one = 1;
    struct AgentCognitiveRequest request = {.observation = {1, 1}, .inputs = &one,
                                            .input_count = 1, .ticks = ticks};
    LONG status = AgentCogSubmit(sa, &request, id);
    if (status != AGENT_PENDING)
        printf("submit_vector status=%ld\n", (long)status);
    CHECK(status == AGENT_PENDING);
    return 0;
}

static int piece(ULONG id, ULONG sequence)
{
    UBYTE bytes[256];
    struct AgentCognitiveResult r = {.sequence = sequence, .data = bytes, .capacity = sizeof(bytes)};
    CHECK(AgentCogRead(gen, id, &r) == AGENT_OK);
    CHECK(r.token == tokens[sequence - 1] && r.bytes == strlen(pieces[sequence - 1]) &&
          !memcmp(bytes, pieces[sequence - 1], r.bytes));
    return 0;
}

static int accounting(struct AgentCognitive *cog, struct AgentCognitiveAccounting *a)
{
    memset(a, 0, sizeof(*a));
    a->size = sizeof(*a);
    CHECK(AgentCogAccounting(cog, a) == AGENT_OK);
    return 0;
}

/* One D2 context hosts as many cognitive contexts as its limit allows. */
static int bounds(void)
{
    struct AgentAsyncLimits limits = {4, 2, 3, 0, 0, 0, 9};
    struct AgentAsync *one;
    CHECK(AgentAsyncOpen(&limits, &one) == AGENT_INVALID);
    limits.cognitive = 0; /* default: one */
    CHECK(AgentAsyncOpen(&limits, &one) == AGENT_OK);
    ULONG size;
    void *lif = NULL;
    FILE *file = fopen("SYS:snn.model", "rb");
    CHECK(file && (lif = malloc(65536)));
    size = fread(lif, 1, 65536, file);
    fclose(file);
    struct AgentCognitiveModel g = {.mode = AGENT_COG_GENERATION, .path = (CONST_STRPTR)"SYS:gen.model"};
    struct AgentCognitiveModel s = {.mode = AGENT_COG_TEMPORAL, .artifact = lif, .artifact_bytes = size};
    struct AgentCognitive *first, *second;
    CHECK(AgentCogOpen(one, &s, &first) == AGENT_OK);
    CHECK(AgentCogOpen(one, &g, &second) == AGENT_FULL && !second);
    CHECK(AgentAsyncClose(one) == AGENT_BUSY);
    CHECK(AgentCogClose(first) == AGENT_OK && AgentAsyncClose(one) == AGENT_OK);
    free(lif);
    puts("PASS cognitive contexts per D2 context: default one, ceiling eight, refusal without effect");
    return 0;
}

static int open_both(void **lif)
{
    struct AgentAsyncLimits limits = {8, 4, 4, 1, 8, 0, 2};
    CHECK(AgentAsyncOpen(&limits, &context) == AGENT_OK);
    ULONG size;
    FILE *file = fopen("SYS:snn.model", "rb");
    CHECK(file && (*lif = malloc(65536)));
    size = fread(*lif, 1, 65536, file);
    fclose(file);
    static const struct AgentCognitiveLimits small = {.window_pieces = 4};
    struct AgentCognitiveModel g = {.mode = AGENT_COG_GENERATION, .path = (CONST_STRPTR)"SYS:gen.model",
                                    .limits = &small};
    static const struct AgentCognitiveLimits four = {.slots = 4};
    struct AgentCognitiveModel s = {.mode = AGENT_COG_TEMPORAL, .artifact = *lif, .artifact_bytes = size,
                                    .limits = &four};
    CHECK(AgentCogOpen(context, &g, &gen) == AGENT_OK && AgentCogOpen(context, &s, &snn) == AGENT_OK);
    return 0;
}

/* Scenario 1: one run, two models. The generation producer pauses on a
 * full HOLD window while the temporal context and a WINDOW generation keep
 * progressing; a holder and the owner bound the release; revocation and
 * owner acknowledgement let it finish. */
static int one_run(struct AgentAttachment *holder)
{
    ULONG run, held, windowed, vector = 0;
    struct AgentCognitiveResult r;
    CHECK(AgentSessionStart(session, NULL, (const UBYTE *)"two-models", 10, &run) == AGENT_OK);
    CHECK(!submit_text(ga, COUNT, AGENT_COG_HOLD, &held));
    CHECK(AgentSessionTrackOutput(session, run, held, text_source) == AGENT_OK);
    CHECK(AgentSessionHold(holder, run, held) == AGENT_OK);
    ULONG read = 0;
    for (;;) {
        CHECK(pump() == AGENT_OK && !read_result(gen, held, &r));
        while (read < r.available_pieces)
            CHECK(!piece(held, ++read));
        if (r.paused)
            break;
        CHECK(!r.terminal);
        Wait(AgentAsyncSignal(context));
    }
    CHECK(r.available_pieces == 4 && read == 4);

    /* The other context progresses while generation is paused: three
     * temporal operations in turn (one credit per binding), the last one
     * tracked as the run's vector output. */
    for (int i = 0; i < 3; ++i) {
        if (vector)
            CHECK(AgentCogRelease(snn, vector) == AGENT_OK);
        CHECK(!submit_vector(40, &vector));
        CHECK(!wait_terminal(snn, vector, &r) && r.native_status == INF_OK);
        CHECK(!read_result(gen, held, &r) && r.paused && r.available_pieces == 4);
    }
    CHECK(AgentSessionTrackOutput(session, run, vector, vector_source) == AGENT_OK);
    /* So does a WINDOW generation on the same context: it never pauses. */
    CHECK(!submit_text(gb, COUNT, AGENT_COG_WINDOW, &windowed));
    CHECK(AgentSessionTrackOutput(session, run, windowed, text_source) == AGENT_OK);
    CHECK(!wait_terminal(gen, windowed, &r) && r.native_status == INF_OK && !r.paused &&
          r.evicted == COUNT - 4 && r.first_sequence == COUNT - 3);
    CHECK(!read_result(gen, held, &r) && r.paused && r.available_pieces == 4 && !r.terminal);
    struct AgentCognitiveAccounting ga_acc, sn_acc;
    CHECK(!accounting(gen, &ga_acc) && ga_acc.paused == 1 && ga_acc.evicted == COUNT - 4);
    CHECK(!accounting(snn, &sn_acc) && !sn_acc.paused && sn_acc.state == AGENT_COG_NORMAL);

    /* Owner has read 4; the holder bounds release at 2, then is revoked. */
    CHECK(AgentSessionAck(session, NULL, run, held, 4) == AGENT_OK);
    CHECK(pump() == AGENT_OK && !read_result(gen, held, &r) && r.paused && r.first_sequence == 1);
    CHECK(AgentSessionAck(session, holder, run, held, 2) == AGENT_OK);
    CHECK(!read_result(gen, held, &r) && r.first_sequence == 3);
    for (;;) {
        CHECK(pump() == AGENT_OK && !read_result(gen, held, &r));
        if (r.paused || r.terminal)
            break;
        Wait(AgentAsyncSignal(context));
    }
    CHECK(r.available_pieces == 6);
    CHECK(AgentSessionRevoke(session, holder) == AGENT_OK);
    CHECK(!read_result(gen, held, &r) && r.first_sequence == 5);
    /* The owner reads and acknowledges to the end. */
    for (;;) {
        CHECK(pump() == AGENT_OK && !read_result(gen, held, &r));
        while (read < r.available_pieces)
            CHECK(!piece(held, ++read));
        CHECK(AgentSessionAck(session, NULL, run, held, read) == AGENT_OK);
        if (r.terminal)
            break;
        if (!r.paused)
            Wait(AgentAsyncSignal(context));
    }
    CHECK(read == COUNT && r.native_status == INF_OK && !r.discarded && !r.evicted);
    CHECK(AgentSessionComplete(session, run, AGENT_RUN_SUCCESS, 0) == AGENT_OK);
    struct AgentRunInfo info;
    CHECK(pump() == AGENT_OK && AgentSessionRunInfo(session, run, &info) == AGENT_OK &&
          info.state == AGENT_RUN_FINISHED && info.operations == 3);
    struct AgentSessionSnapshot snap;
    struct AgentOperationInfo op;
    CHECK(AgentSessionSnapshot(session, &snap) == AGENT_OK &&
          AgentSessionOperationAt(session, snap.sequence, run, 0, &op) == AGENT_OK &&
          op.output == COUNT && op.released == COUNT && !op.holders && op.quiescent);
    CHECK(AgentSessionOperationAt(session, snap.sequence, run, 1, &op) == AGENT_OK &&
          op.output == 1 && op.kind == AGENT_OUTPUT_VECTOR && op.source == vector_source);
    CHECK(AgentCogRelease(gen, held) == AGENT_OK && AgentCogRelease(gen, windowed) == AGENT_OK &&
          AgentCogRelease(snn, vector) == AGENT_OK);
    CHECK(AgentSessionRelease(session, run) == AGENT_OK);
    puts("PASS one run, two models: HOLD backpressure in the generation context while the temporal "
         "context and a WINDOW stream progressed; holder and owner bounded release; revocation "
         "resumed; byte and token parity");
    return 0;
}

/* Scenario 2: cancelling the generation operation leaves the temporal one
 * in the same run to finish normally. */
static int cancel_one(void)
{
    ULONG run, text, vector;
    struct AgentCognitiveResult r;
    CHECK(AgentSessionStart(session, NULL, NULL, 0, &run) == AGENT_OK);
    CHECK(!submit_text(ga, COUNT, AGENT_COG_HOLD, &text) && !submit_vector(400, &vector));
    CHECK(AgentSessionTrackOutput(session, run, text, text_source) == AGENT_OK &&
          AgentSessionTrackOutput(session, run, vector, vector_source) == AGENT_OK);
    for (;;) {
        CHECK(pump() == AGENT_OK && !read_result(gen, text, &r));
        if (r.available_pieces)
            break;
        Wait(AgentAsyncSignal(context));
    }
    CHECK(AgentAsyncCancel(context, text) == AGENT_OK);
    CHECK(!wait_terminal(gen, text, &r) && r.native_status == INF_CANCELED);
    CHECK(!wait_terminal(snn, vector, &r) && r.native_status == INF_OK);
    struct AgentCognitiveAccounting a;
    CHECK(!accounting(snn, &a) && a.state == AGENT_COG_NORMAL && !a.paused);
    CHECK(AgentSessionComplete(session, run, AGENT_RUN_SUCCESS, 0) == AGENT_OK && pump() == AGENT_OK);
    CHECK(AgentCogRelease(gen, text) == AGENT_OK && AgentCogRelease(snn, vector) == AGENT_OK);
    CHECK(AgentSessionRelease(session, run) == AGENT_OK);
    puts("PASS cancellation in the generation context; the temporal operation in the same run finished");
    return 0;
}

/* Scenario 3 (fault stage): R1 disables the generation context; the
 * temporal context keeps admitting and finishing work. */
static int fault_one(void)
{
    struct AgentCognitivePolicy p = policy(R1_EXHAUST);
    struct AgentCognitiveBinding *faulty;
    struct AgentCognitiveResult r;
    struct AgentCognitiveAccounting a;
    ULONG id, vector;
    CHECK(AgentCogUnbind(gb) == AGENT_OK);
    gb = NULL;
    CHECK(AgentCogBind(gen, &p, &faulty) == AGENT_OK);
    for (int i = 0; i < 4; ++i) {
        CHECK(!submit_text(faulty, 1, AGENT_COG_HOLD, &id) && !wait_terminal(gen, id, &r));
        CHECK(r.native_status == INF_OK && AgentCogRelease(gen, id) == AGENT_OK);
    }
    ULONG short_id, long_id;
    CHECK(!submit_text(faulty, 1, AGENT_COG_HOLD, &short_id) &&
          !submit_text(ga, COUNT, AGENT_COG_HOLD, &long_id));
    CHECK(!submit_vector(40, &vector));
    CHECK(!wait_terminal(gen, short_id, &r) && !wait_terminal(gen, long_id, &r));
    CHECK(!accounting(gen, &a) && a.state == AGENT_COG_DISABLED && a.reason == AGENT_COG_REASON_TABLE);
    CHECK(transitions == 1);
    CHECK(!wait_terminal(snn, vector, &r) && r.native_status == INF_OK);
    CHECK(!accounting(snn, &a) && a.state == AGENT_COG_NORMAL);
    CHECK(AgentCogRelease(snn, vector) == AGENT_OK);
    struct AgentCognitiveFragment fragment = {prompt, sizeof(prompt) - 1, 1, 1};
    struct AgentCognitiveRequest request = {.observation = {1, 1}, .fragments = &fragment,
                                            .fragment_count = 1, .tokens = 1};
    id = 9;
    CHECK(AgentCogSubmit(ga, &request, &id) == AGENT_COG_UNAVAILABLE && !id);
    CHECK(!submit_vector(40, &vector) && !wait_terminal(snn, vector, &r) && r.native_status == INF_OK);
    CHECK(AgentCogRelease(snn, vector) == AGENT_OK);
    CHECK(AgentCogRelease(gen, short_id) == AGENT_OK && AgentCogRelease(gen, long_id) == AGENT_OK);
    CHECK(AgentCogAccounting(gen, NULL) == AGENT_OK); /* deliver the held records late */
    for (int i = 0; i < 3; ++i) {
        CHECK(pump() == AGENT_OK);
        Delay(1);
    }
    CHECK(!accounting(gen, &a) && !a.residue && !a.pending);
    CHECK(AgentCogUnbind(faulty) == AGENT_OK);
    puts("PASS fault containment: generation context disabled by R1 quarantine exhaustion; the "
         "temporal context stayed normal and kept finishing work");
    return 0;
}

int main(int argc, char **argv)
{
    const BOOL fault = argc == 2 && !strcmp(argv[1], "fault");
    puts("SE1 A4.4 two cognitive contexts in one session");
    AgentsBase = OpenLibrary((CONST_STRPTR)"agents.library", 3);
    CHECK(AgentsBase);
    printf("LIBRARY agents.library %u.%u\n", AgentsBase->lib_Version, AgentsBase->lib_Revision);
    CHECK(!bounds());

    /* Warm-up cycles: first-use allocations of both backends, then a measured
     * control cycle. Each inference context starts a worker process; an exited
     * process leaves a fixed residual on this host (docs/se1-proposal.md). */
    void *lif;
    ULONG id;
    struct AgentCognitiveResult r;
    struct AgentCognitivePolicy p = policy(0);
    ULONG baseline = 0;
    LONG control = 0;
    for (int cycle = 0; cycle < 2; ++cycle) {
    if (cycle)
        baseline = AvailMem(MEMF_ANY);
    CHECK(!open_both(&lif));
    CHECK(AgentCogBind(gen, &p, &ga) == AGENT_OK && AgentCogBind(snn, &p, &sa) == AGENT_OK);
    CHECK(!submit_text(ga, 2, AGENT_COG_HOLD, &id) && !wait_terminal(gen, id, &r));
    CHECK(AgentCogRelease(gen, id) == AGENT_OK);
    CHECK(!submit_vector(4, &id) && !wait_terminal(snn, id, &r) && AgentCogRelease(snn, id) == AGENT_OK);
    CHECK(AgentCogUnbind(ga) == AGENT_OK && AgentCogUnbind(sa) == AGENT_OK);
    CHECK(AgentCogClose(gen) == AGENT_OK && AgentCogClose(snn) == AGENT_OK);
    CHECK(AgentAsyncClose(context) == AGENT_OK);
    free(lif);
    if (cycle)
        control = (LONG)(baseline - AvailMem(MEMF_ANY));
    }
    printf("MEMORY control open/use/close cycle of both contexts: delta %ld bytes\n", (long)control);
    baseline = AvailMem(MEMF_ANY);

    CHECK(!open_both(&lif));
    const ULONG opened = AvailMem(MEMF_ANY);
    struct AgentCognitiveAccounting ag, as;
    CHECK(!accounting(gen, &ag) && !accounting(snn, &as));
    printf("MEMORY two contexts: generation reserved=%lu native=%lu; temporal reserved=%lu native=%lu; "
           "agents reserved total=%lu; free memory consumed by both opens=%lu\n",
           (unsigned long)ag.reserved, (unsigned long)ag.native, (unsigned long)as.reserved,
           (unsigned long)as.native, (unsigned long)(ag.reserved + as.reserved),
           (unsigned long)(baseline - opened));
    CHECK(ag.limits.window_pieces == 4 && as.input_elements == 1 && as.output_elements == 3);
    CHECK(AgentCogBind(gen, &p, &ga) == AGENT_OK && AgentCogBind(gen, &p, &gb) == AGENT_OK &&
          AgentCogBind(snn, &p, &sa) == AGENT_OK);

    struct MsgPort *port = CreateMsgPort();
    CHECK(port && AgentAsyncBind(context, port, 1) == AGENT_OK);
    struct Agent *member;
    CHECK(AgentAsyncCreate(context, port, &p.agent, 1, &member) == AGENT_OK);
    struct AgentSessionLimits sl = {4, 8, 2, 256, 2, 16, 16, 0, 2, 2};
    CHECK(AgentSessionOpen(context, member, &sl, &session) == AGENT_OK);
    CHECK(AgentSessionAddSource(session, AGENT_OUTPUT_TEXT_BYTES, count_text, gen, &text_source) ==
          AGENT_OK && AgentSessionSourceConsumer(session, text_source, consume_text) == AGENT_OK);
    CHECK(AgentSessionAddSource(session, AGENT_OUTPUT_VECTOR, count_vector, snn, &vector_source) ==
          AGENT_OK);
    struct AgentAttachment *holder;
    CHECK(AgentSessionAttach(session, AGENT_RIGHT_HOLD_OUTPUT, &holder) == AGENT_OK);
    CHECK(!one_run(holder));
    CHECK(!cancel_one());
    CHECK(AgentSessionDetach(holder) == AGENT_OK && AgentSessionClose(session) == AGENT_OK);
    session = NULL;
    CHECK(AgentAsyncEnd(member, TRUE) == AGENT_OK && AgentAsyncBind(context, port, 0) == AGENT_OK);
    DeleteMsgPort(port);
    if (fault)
        CHECK(!fault_one());

    /* Independent reclamation: close generation while temporal works on. */
    CHECK(AgentCogUnbind(ga) == AGENT_OK && (!gb || AgentCogUnbind(gb) == AGENT_OK));
    CHECK(AgentCogClose(gen) == AGENT_OK);
    CHECK(!submit_vector(40, &id) && !wait_terminal(snn, id, &r) && r.native_status == INF_OK);
    CHECK(AgentCogRelease(snn, id) == AGENT_OK);
    CHECK(AgentCogUnbind(sa) == AGENT_OK && AgentCogClose(snn) == AGENT_OK);
    CHECK(AgentAsyncClose(context) == AGENT_OK);
    free(lif);
    const ULONG final = AvailMem(MEMF_ANY);
    printf("MEMORY after both contexts closed: delta %ld bytes from the warmed baseline, control %ld\n",
           (long)(baseline - final), (long)control);
    CHECK((LONG)(baseline - final) == control);
    puts("PASS independent reclamation: generation closed while temporal kept working; memory returned "
         "to the warmed baseline less exactly the control cycle's residual");
    CloseLibrary(AgentsBase);
    puts("SE1 MULTI COMPLETE");
    return 0;
}
