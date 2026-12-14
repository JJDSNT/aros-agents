#include <devices/timer.h>
#include <exec/memory.h>
#include <proto/agents.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/inference.h>
#include <proto/timer.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cognitive_window.h"

#define CHECK(expr) do { if (!(expr)) { printf("FAIL line %d: %s\n", __LINE__, #expr); \
    fflush(stdout); return 20; } } while (0)

struct Library *AgentsBase, *InferenceBase;
struct Device *TimerBase;

static const char prefix[] = "The capital of ";
static const char suffix[] = "France is";
static const char prompt[] = "The capital of France is";
static const char other_prompt[] = "One plus one equals";
static const ULONG tokens[] = {
    7042, 30, 7042, 314, 260, 3995, 2240, 281, 4649, 284, 260, 1796, 29, 30489, 2240, 281
};
static const char *const pieces[] = {
    " Paris", ".", " Paris", " is", " the", " largest", " city", " in",
    " France", " and", " the", " second", "-", "largest", " city", " in"
};
enum { GENERATION_COUNT = sizeof(tokens) / sizeof(tokens[0]), SNN_STEPS = 4 };

static void *artifact(ULONG *size)
{
    FILE *file = fopen("SYS:d3.model", "rb");
    if (!file)
        return NULL;
    unsigned char *bytes = malloc(65536);
    *size = bytes ? fread(bytes, 1, 65536, file) : 0;
    const int complete = feof(file) && !ferror(file);
    fclose(file);
    if (!complete || !*size) {
        free(bytes);
        return NULL;
    }
    return bytes;
}

static unsigned long long clock_ticks(void)
{
    struct EClockVal clock;
    ReadEClock(&clock);
    return ((unsigned long long)clock.ev_hi << 32) | clock.ev_lo;
}

static BOOL listed(CONST_STRPTR name)
{
    Forbid();
    BOOL present = FindName(&SysBase->LibList, name) != NULL;
    Permit();
    return present;
}

struct Policy {
    BOOL permitted, reward;
    ULONG effects;
    LONG actual;
};

static enum AgentDecision decide(APTR data, const struct AgentObservation *obs,
                                 struct AgentAction *action)
{
    (void)data;
    if (obs->kind != 1)
        return AGENT_BAD_OBSERVATION;
    *action = (struct AgentAction){1, obs->value};
    return AGENT_PROPOSE;
}

static BOOL valid(APTR data, const struct AgentAction *action)
{
    (void)data;
    return action->argument == 1;
}

static BOOL allow(APTR data, const struct AgentAction *action)
{
    (void)action;
    return ((struct Policy *)data)->permitted;
}

static BOOL reward_allowed(APTR data, double reward, double rate)
{
    return ((struct Policy *)data)->reward && reward == 1 && rate == 1;
}

static enum AgentEffect act(APTR data, const struct AgentAction *action)
{
    struct Policy *policy = data;
    policy->effects++;
    policy->actual = action->argument;
    return AGENT_EFFECT_APPLIED;
}

static struct AgentCognitivePolicy make_policy(struct Policy *policy)
{
    return (struct AgentCognitivePolicy){.agent = {.objective = AGENT_MAINTENANCE,
        .decide = decide, .capability = 1, .validate = valid, .authorize = allow,
        .invoke = act, .capability_context = policy}, .authorize_reward = reward_allowed};
}

static int effect_cycle(LONG interpreted)
{
    struct Policy policy = {0};
    struct AgentCognitivePolicy binding = make_policy(&policy);
    struct Agent *agent;
    struct AgentObservation proposal = {1, interpreted};
    CHECK(AgentCreate(&binding.agent, &agent) == AGENT_OK);
    CHECK(AgentStep(agent, &proposal) == AGENT_DENIED && !policy.effects);
    policy.permitted = TRUE;
    CHECK(AgentStep(agent, &proposal) == AGENT_APPLIED && policy.effects == 1 && policy.actual == 1);
    CHECK(AgentDestroy(agent) == AGENT_OK);
    puts("PASS result interpreted into local proposal, denied without effect, then authorized effect");
    return 0;
}

static int absent(void)
{
    struct AgentAsyncLimits limits = {2, 2, 1, 0, 0, 0, 0};
    struct AgentAsync *agents;
    CHECK(!listed((CONST_STRPTR)"inference.library"));
    CHECK(AgentAsyncOpen(&limits, &agents) == AGENT_OK);
    struct AgentCognitive *cog;
    struct AgentCognitiveModel model = {.mode = AGENT_COG_GENERATION, .path = (CONST_STRPTR)"SYS:missing"};
    CHECK(AgentCogOpen(agents, &model, &cog) == AGENT_COG_UNAVAILABLE && !cog);
    CHECK(!effect_cycle(1));
    CHECK(AgentAsyncClose(agents) == AGENT_OK && !listed((CONST_STRPTR)"inference.library"));
    /* A split UTF-8 character across the end of the production window. */
    UBYTE ring[5];
    struct CogIndex index[3];
    struct CogWindow w;
    const UBYTE euro[] = {0xe2, 0x82, 0xac}, pad[] = "abcd";
    UBYTE joined[3];
    cog_window_init(&w, ring, index, sizeof(ring), 3);
    cog_window_put(&w, pad, 4, 1);
    CHECK(cog_window_drop(&w) && w.floor == 2 && !w.used);
    CHECK(cog_window_room(&w, 2));
    cog_window_put(&w, euro, 2, 10);
    cog_window_put(&w, euro + 2, 1, 11);
    const struct CogIndex *a = cog_window_find(&w, 2), *b = cog_window_find(&w, 3);
    CHECK(a && b && a->offset == 4 && a->bytes == 2 && b->token == 11 && !cog_window_find(&w, 1));
    cog_window_copy(&w, a, joined);
    cog_window_copy(&w, b, joined + 2);
    CHECK(!memcmp(joined, euro, 3));
    puts("PASS synthetic split UTF-8 across the end of the production output window");
    puts("PASS actual unified library uses no inference for deterministic work");
    return 0;
}

static int deterministic_heap(void)
{
    enum { COUNT = 32 };
    struct Agent *agents[COUNT];
    struct Policy policy = {.permitted = TRUE};
    struct AgentCognitivePolicy config = make_policy(&policy);
    ULONG before = AvailMem(MEMF_ANY), previous = before;
    ULONG nominal = 0;
    for (ULONG i = 0; i < COUNT; ++i) {
        CHECK(AgentCreate(&config.agent, &agents[i]) == AGENT_OK);
        ULONG current = AvailMem(MEMF_ANY);
        nominal += previous - current == 112;
        previous = current;
    }
    for (ULONG i = COUNT; i > 0; --i)
        CHECK(AgentDestroy(agents[i - 1]) == AGENT_OK);
    ULONG after = AvailMem(MEMF_ANY);
    CHECK(nominal && after == before);
    printf("METRIC deterministic_112=%lu/%u aggregate=%lu reclaimed=%lu\n",
           (unsigned long)nominal, COUNT, (unsigned long)(before - previous),
           (unsigned long)(after - previous));
    return 0;
}

static LONG pump(struct AgentAsync *agents)
{
    LONG status;
    do {
        status = AgentAsyncPump(agents, 4);
    } while (status == AGENT_MORE);
    return status;
}

static LONG wait_for(struct AgentAsync *agents, struct AgentCognitive *cog, ULONG id,
                     ULONG sequence, struct AgentCognitiveResult *result)
{
    result->sequence = sequence;
    for (;;) {
        LONG status = pump(agents);
        if (status != AGENT_OK)
            return status;
        status = AgentCogRead(cog, id, result);
        if (status == AGENT_OK && (sequence || result->terminal))
            return AGENT_OK;
        if (status != AGENT_OK && status != AGENT_EMPTY)
            return status;
        if (result->terminal)
            return status;
        Wait(AgentAsyncSignal(agents));
    }
}

static int gen_compare(const struct AgentCognitiveResult *result, const unsigned char *bytes, ULONG i)
{
    CHECK(result->token == tokens[i] && result->bytes == strlen(pieces[i]));
    CHECK(!memcmp(bytes, pieces[i], result->bytes));
    return 0;
}

static int generation(struct AgentAsync *agents, struct AgentCognitive *cog,
                      struct AgentCognitiveBinding *a, struct AgentCognitiveBinding *b)
{
    struct AgentCognitiveFragment fragments[] = {
        {prefix, sizeof(prefix) - 1, 10, 42}, {suffix, sizeof(suffix) - 1, 11, 42}
    };
    struct AgentCognitiveFragment other = {other_prompt, sizeof(other_prompt) - 1, 12, 43};
    struct AgentCognitiveRequest request = {.observation = {1, 1}, .fragments = fragments,
        .fragment_count = 2, .tokens = GENERATION_COUNT};
    struct AgentCognitiveRequest second = {.observation = {1, 1}, .fragments = &other,
        .fragment_count = 1, .tokens = 1};
    ULONG first, peer, id = 7;
    struct AgentCognitiveOrigin origins[4];
    request.tokens = 0;
    CHECK(AgentCogSubmit(a, &request, &id) == AGENT_INVALID && !id);
    request.retention = AGENT_COG_WINDOW + 1;
    CHECK(AgentCogSubmit(a, &request, &id) == AGENT_INVALID && !id);
    request.retention = AGENT_COG_HOLD;
    request.tokens = GENERATION_COUNT;
    CHECK(AgentCogSubmit(a, &request, &id) == AGENT_PENDING);
    CHECK(AgentAsyncCancel(agents, id) == AGENT_OK);
    CHECK(AgentAsyncRelease(agents, id) == AGENT_OK);
    struct AgentCognitiveResult result = {0};
    CHECK(wait_for(agents, cog, id, 0, &result) == AGENT_OK &&
          result.native_status == INF_CANCELED && result.effect == AGENT_EFFECT_ABSENT);
    CHECK(AgentCogRelease(cog, id) == AGENT_OK);
    unsigned long long start = clock_ticks();
    CHECK(AgentCogSubmit(a, &request, &first) == AGENT_PENDING);
    CHECK(AgentCogSubmit(a, &request, &id) == AGENT_FULL && !id);
    CHECK(AgentCogClose(cog) == AGENT_BUSY && AgentCogUnbind(a) == AGENT_BUSY);
    unsigned char bytes[256];
    result.data = bytes;
    result.capacity = sizeof(bytes);
    result.origins = origins;
    result.origin_capacity = 4;
    CHECK(wait_for(agents, cog, first, 1, &result) == AGENT_OK);
    struct AgentCognitiveResult early = result;
    unsigned long long first_piece = clock_ticks();
    CHECK(result.origin_count == 2 && result.origins[1].offset == sizeof(prefix) - 1 &&
          result.origins[0].source == 10 && result.origins[1].source == 11 &&
          result.origins[1].observation == 42);
    LONG interpreted = 0;
    for (ULONG i = 0; i < GENERATION_COUNT; i++) {
        CHECK(wait_for(agents, cog, first, i + 1, &result) == AGENT_OK);
        CHECK(!gen_compare(&result, bytes, i));
        if (!i && result.bytes == 6 && !memcmp(bytes, " Paris", 6))
            interpreted = 1;
    }
    CHECK(wait_for(agents, cog, first, 0, &result) == AGENT_OK && result.last_sequence == GENERATION_COUNT &&
          result.native_status == INF_OK);
    struct AgentCognitiveAccounting window = {.size = sizeof(window)};
    CHECK(AgentCogAccounting(cog, &window) == AGENT_OK);
    printf("METRIC gen first_ticks=%llu terminal_ticks=%llu window_bytes=%lu window_pieces=%lu "
           "reserved=%lu\n", first_piece - start, clock_ticks() - start,
           (unsigned long)window.limits.window_bytes, (unsigned long)window.limits.window_pieces,
           (unsigned long)window.reserved);
    CHECK(early.sequence == 1 && early.available_pieces >= 1);
    CHECK(AgentCogSubmit(b, &second, &peer) == AGENT_PENDING && first != peer);
    CHECK(wait_for(agents, cog, peer, 1, &result) == AGENT_OK && result.token != tokens[0] &&
          result.origins[0].source == 12);
    CHECK(wait_for(agents, cog, peer, 0, &result) == AGENT_OK && result.native_status == INF_OK);
    CHECK(AgentCogRelease(cog, first) == AGENT_OK && AgentCogRelease(cog, peer) == AGENT_OK);
    CHECK(AgentCogRead(cog, first, &result) == AGENT_INVALID);

    CHECK(AgentCogSubmit(a, &request, &id) == AGENT_PENDING);
    CHECK(wait_for(agents, cog, id, 1, &result) == AGENT_OK);
    CHECK(AgentAsyncCancel(agents, id) == AGENT_OK);
    struct AgentAsyncResult state;
    CHECK(AgentAsyncInspect(agents, id, &state) == AGENT_OK &&
          state.outcome == AGENT_CANCELLED && !state.quiescent);
    CHECK(AgentCogRelease(cog, id) == AGENT_BUSY);
    CHECK(wait_for(agents, cog, id, 0, &result) == AGENT_OK &&
          result.native_status == INF_CANCELED && result.effect == AGENT_EFFECT_APPLIED &&
          result.last_sequence >= 1 && (result.native_flags & INF_ASYNC_EFFECTS_COMMITTED));
    CHECK(AgentAsyncInspect(agents, id, &state) == AGENT_OK &&
          state.outcome == AGENT_CANCELLED && state.quiescent);
    CHECK(AgentCogRelease(cog, id) == AGENT_OK);
    CHECK(!effect_cycle(interpreted));
    puts("PASS generative byte parity, provenance, independent streams, quota, prefix cancellation and quiescence");
    return 0;
}

static int held_generation(struct AgentAsync *agents, struct AgentCognitive *cog,
                           struct AgentCognitiveBinding *a, struct AgentCognitiveBinding *b)
{
    struct AgentCognitiveFragment fragment = {prompt, sizeof(prompt) - 1, 10, 42};
    struct AgentCognitiveFragment other = {other_prompt, sizeof(other_prompt) - 1, 12, 43};
    struct AgentCognitiveRequest first = {.observation = {1, 1}, .fragments = &fragment,
                                         .fragment_count = 1, .tokens = GENERATION_COUNT};
    struct AgentCognitiveRequest second = {.observation = {1, 1}, .fragments = &other,
                                          .fragment_count = 1, .tokens = 1};
    ULONG first_id, second_id;
    struct AgentCognitiveResult result = {0};
    CHECK(AgentCogSubmit(a, &first, &first_id) == AGENT_PENDING);
    CHECK(wait_for(agents, cog, first_id, 1, &result) == AGENT_OK && result.token == tokens[0]);
    CHECK(AgentCogSubmit(b, &second, &second_id) == AGENT_PENDING);
    CHECK(wait_for(agents, cog, second_id, 0, &result) == AGENT_OK && result.native_status == INF_OK);
    struct MsgPort *local_port = CreateMsgPort();
    CHECK(local_port && AgentAsyncBind(agents, local_port, 1) == AGENT_OK);
    struct Policy local_policy = {.permitted = TRUE};
    struct AgentCognitivePolicy local_setup = make_policy(&local_policy);
    struct Agent *local;
    CHECK(AgentAsyncCreate(agents, local_port, &local_setup.agent, 1, &local) == AGENT_OK);
    struct AgentObservation observation = {1, 1};
    ULONG local_id;
    CHECK(AgentAsyncSubmit(local, &observation, &local_id) == AGENT_PENDING);
    struct AgentPacket *local_work = (struct AgentPacket *)GetMsg(local_port);
    CHECK(local_work && local_work->id == local_id);
    local_work->effect = AGENT_EFFECT_APPLIED;
    ReplyMsg(&local_work->message);
    struct AgentAsyncResult local_result;
    CHECK(pump(agents) == AGENT_OK && AgentAsyncInspect(agents, local_id, &local_result) == AGENT_OK &&
          local_result.outcome == AGENT_APPLIED && local_result.quiescent);
    CHECK(AgentAsyncRelease(agents, local_id) == AGENT_OK && AgentAsyncEnd(local, TRUE) == AGENT_OK);
    CHECK(AgentAsyncBind(agents, local_port, 0) == AGENT_OK);
    DeleteMsgPort(local_port);
    result.sequence = 0;
    CHECK(AgentCogRead(cog, first_id, &result) == AGENT_OK && result.available_pieces == 1 &&
          !result.terminal && AgentCogRelease(cog, first_id) == AGENT_BUSY);
    CHECK(AgentAsyncCancel(agents, first_id) == AGENT_OK);
    CHECK(wait_for(agents, cog, first_id, 0, &result) == AGENT_OK &&
          result.native_status == INF_CANCELED && result.last_sequence == 1 &&
          result.effect == AGENT_EFFECT_APPLIED);
    CHECK(AgentCogRelease(cog, first_id) == AGENT_OK && AgentCogRelease(cog, second_id) == AGENT_OK);
    puts("PASS held native partial did not block either peer, including pure D2; cancel retained one piece");
    return 0;
}

static int submit_fault(struct AgentAsync *agents, struct AgentCognitive *cog,
                        struct AgentCognitiveBinding *binding)
{
    struct AgentCognitiveFragment fragment = {prompt, sizeof(prompt) - 1, 1, 1};
    struct AgentCognitiveRequest request = {.observation = {1, 1}, .fragments = &fragment,
                                           .fragment_count = 1, .tokens = 1};
    struct AgentCognitiveResult result = {0};
    ULONG id;
    CHECK(AgentCogSubmit(binding, &request, &id) == AGENT_PENDING);
    CHECK(wait_for(agents, cog, id, 0, &result) == AGENT_OK &&
          result.native_status == INF_NO_MEMORY && result.effect == AGENT_EFFECT_ABSENT);
    CHECK(AgentCogRelease(cog, id) == AGENT_OK);
    CHECK(AgentCogSubmit(binding, &request, &id) == AGENT_PENDING);
    CHECK(wait_for(agents, cog, id, 0, &result) == AGENT_OK && result.native_status == INF_OK);
    CHECK(AgentCogRelease(cog, id) == AGENT_OK);
    puts("PASS native submit allocation failure propagated, retained record released and retry succeeded");
    return 0;
}

static int unsupported_backend(void)
{
    struct AgentAsyncLimits limits = {2, 2, 1, 0, 0, 0, 0};
    struct AgentAsync *agents;
    CHECK(AgentAsyncOpen(&limits, &agents) == AGENT_OK);
    struct AgentCognitiveModel model = {.mode = AGENT_COG_GENERATION,
                                        .path = (CONST_STRPTR)"SYS:d3.model"};
    struct AgentCognitive *cog;
    CHECK(AgentCogOpen(agents, &model, &cog) == AGENT_COG_UNSUPPORTED && !cog);
    CHECK(AgentAsyncClose(agents) == AGENT_OK && !effect_cycle(1));
    puts("PASS v4 without generation backend refused explicitly; deterministic path still worked");
    return 0;
}

#ifdef AGENTS_D4_MCP
#include "../d4/roundtrip.inc"
#endif

static const ULONG steps[SNN_STEPS] = {4, 400, 400, 400};
static const double intensities[SNN_STEPS] = {1, 1, 0.5, 1};

static void rates_log(unsigned session, unsigned step, const double *rates)
{
    printf("SNN session=%u step=%u %.17g %.17g %.17g\n", session, step, rates[0], rates[1], rates[2]);
}

static int adaptive(struct AgentAsync *agents, struct AgentCognitive *cog,
                    struct AgentCognitiveBinding *a, struct AgentCognitiveBinding *b,
                    struct Policy *permitted)
{
    struct AgentCognitiveRequest req = {.observation = {1, 1}, .inputs = intensities,
        .input_count = 1, .ticks = 4, .reward = TRUE, .reward_value = 1, .learning_rate = 1};
    ULONG id;
    permitted->reward = FALSE;
    CHECK(AgentCogSubmit(a, &req, &id) == AGENT_DENIED && !id);
    permitted->reward = TRUE;
    CHECK(AgentCogSubmit(a, &req, &id) == AGENT_PENDING && AgentAsyncCancel(agents, id) == AGENT_OK);
    struct AgentCognitiveResult outcome = {0};
    CHECK(wait_for(agents, cog, id, 0, &outcome) == AGENT_OK &&
          outcome.native_status == INF_CANCELED && outcome.effect == AGENT_EFFECT_ABSENT);
    CHECK(AgentCogRelease(cog, id) == AGENT_OK);
    struct AgentCognitiveBinding *bindings[] = {a, b};
    BOOL diverged = FALSE;
    LONG interpreted = 0;
    unsigned long long start = clock_ticks();
    for (unsigned step = 0; step < SNN_STEPS; ++step) {
        ULONG ids[2];
        double rates[2][3];
        req.inputs = &intensities[step];
        req.ticks = steps[step];
        for (unsigned side = 0; side < 2; ++side) {
            req.reward = side == 0 && step < 2;
            CHECK(AgentCogSubmit(bindings[side], &req, &ids[side]) == AGENT_PENDING);
        }
        for (unsigned side = 0; side < 2; ++side) {
            outcome.data = rates[side];
            outcome.capacity = sizeof(rates[side]);
            CHECK(wait_for(agents, cog, ids[side], 0, &outcome) == AGENT_OK &&
                  outcome.native_status == INF_OK && outcome.bytes == sizeof(rates[side]) &&
                  (outcome.native_flags & INF_ASYNC_EFFECTS_COMMITTED));
            rates_log(side, step, rates[side]);
            CHECK(AgentCogRelease(cog, ids[side]) == AGENT_OK);
        }
        if (!step) {
            CHECK(!memcmp(rates[0], rates[1], sizeof(rates[0])));
            interpreted = rates[0][2] > 0;
        } else {
            diverged |= memcmp(rates[0], rates[1], sizeof(rates[0])) != 0;
        }
    }
    printf("METRIC snn requests=%u ticks=%llu\n", 2 * SNN_STEPS, clock_ticks() - start);
    CHECK(diverged && !effect_cycle(interpreted));
#ifdef AGENTS_D4_MCP
    CHECK(!d4_roundtrip(interpreted));
#endif
    req.reward = TRUE;
    CHECK(AgentCogSubmit(a, &req, &id) == AGENT_PENDING && pump(agents) == AGENT_OK);
    Delay(15);
    CHECK(AgentAsyncCancel(agents, id) == AGENT_OK);
    outcome.data = NULL;
    CHECK(wait_for(agents, cog, id, 0, &outcome) == AGENT_OK && outcome.native_status == INF_OK &&
          outcome.effect == AGENT_EFFECT_APPLIED && (outcome.native_flags & INF_ASYNC_EFFECTS_COMMITTED));
    struct AgentAsyncResult state;
    CHECK(AgentAsyncInspect(agents, id, &state) == AGENT_OK &&
          state.outcome == AGENT_CANCELLED && state.effect == AGENT_EFFECT_APPLIED && state.quiescent);
    CHECK(AgentCogRelease(cog, id) == AGENT_OK);
    puts("PASS adaptive typed rates, isolation, queued cancellation and a committed late batch");
    return 0;
}

static int integrated(const char *mode)
{
    BOOL generate = strcmp(mode, "adaptive") != 0;
    struct AgentAsyncLimits limits = {2, 2, 1, 0, 0, 0, 0};
    if (!strcmp(mode, "held-gen"))
        limits = (struct AgentAsyncLimits){3, 3, 2, 0, 0, 0, 0};
    struct AgentAsync *agents;
    CHECK(AgentAsyncOpen(&limits, &agents) == AGENT_OK);
    CHECK(!listed((CONST_STRPTR)"inference.library"));
    struct AgentCognitiveModel model = {.mode = generate ? AGENT_COG_GENERATION : AGENT_COG_TEMPORAL,
                                        .path = (CONST_STRPTR)"SYS:d3.model"};
    if (!generate)
        CHECK((model.artifact = artifact(&model.artifact_bytes)));
    struct AgentCognitive *cog;
    ULONG before = AvailMem(MEMF_ANY);
    CHECK(AgentCogOpen(agents, &model, &cog) == AGENT_OK);
    ULONG opened = AvailMem(MEMF_ANY);
    free((void *)model.artifact);
    struct Policy permissions = {.permitted = TRUE, .reward = TRUE};
    struct AgentCognitivePolicy policy = make_policy(&permissions);
    struct AgentCognitiveBinding *a, *b;
    /* Fault stage: the first binding keeps its first piece unacknowledged. */
    policy.agent.flags = !strcmp(mode, "held-gen") ? 10 : 0;
    CHECK(AgentCogBind(cog, &policy, &a) == AGENT_OK);
    policy.agent.flags = 0;
    CHECK(AgentCogBind(cog, &policy, &b) == AGENT_OK);
    printf("METRIC guest_before=%lu after_open=%lu after_two_bindings=%lu\n",
           (unsigned long)before, (unsigned long)opened, (unsigned long)AvailMem(MEMF_ANY));
    fflush(stdout);
    if (!strcmp(mode, "held-gen")) {
        CHECK(!held_generation(agents, cog, a, b));
    } else if (!strcmp(mode, "submit-fault")) {
        CHECK(!submit_fault(agents, cog, a));
    } else {
        CHECK(!(generate ? generation(agents, cog, a, b) : adaptive(agents, cog, a, b, &permissions)));
    }
    struct AgentCognitiveAccounting audit = {.size = sizeof(audit)};
    CHECK(AgentCogAccounting(cog, &audit) == AGENT_OK && audit.size == sizeof(audit));
    printf("R1 audit state=%lu stray=%lu orphan=%lu duplicate=%lu mismatched=%lu recovered=%lu "
           "unconfirmed=%lu residue=%lu untracked=%lu acknowledged=%lu refused=%lu checks_failed=%lu\n",
           (unsigned long)audit.state, (unsigned long)audit.stray, (unsigned long)audit.orphan,
           (unsigned long)audit.duplicate, (unsigned long)audit.mismatched,
           (unsigned long)audit.recovered, (unsigned long)audit.unconfirmed,
           (unsigned long)audit.residue, (unsigned long)audit.untracked,
           (unsigned long)audit.acknowledged, (unsigned long)audit.refused,
           (unsigned long)audit.checks_failed);
    CHECK(audit.state == AGENT_COG_NORMAL && !audit.stray && !audit.orphan && !audit.duplicate &&
          !audit.mismatched && !audit.recovered && !audit.unconfirmed && !audit.residue &&
          !audit.untracked && !audit.refused && !audit.checks_failed && audit.acknowledged);
    struct AgentCognitiveAccounting prefix = {.size = 3 * sizeof(ULONG)};
    CHECK(AgentCogAccounting(cog, &prefix) == AGENT_OK && prefix.size == 3 * sizeof(ULONG) &&
          !prefix.stray);
    prefix.size = 2 * sizeof(ULONG);
    CHECK(AgentCogAccounting(cog, &prefix) == AGENT_INVALID);
    CHECK(AgentCogUnbind(a) == AGENT_OK && AgentCogUnbind(b) == AGENT_OK);
    CHECK(AgentCogClose(cog) == AGENT_OK && AgentAsyncClose(agents) == AGENT_OK);
    puts("PASS owned sessions, model, context and module references released; no completion anomaly");
    return 0;
}

static LONG direct_completion(struct InfContext *context, const struct InfRequestID *id)
{
    struct InfAsyncStatus status;
    for (;;) {
        LONG code = InfGetCompletion(context, &status);
        if (code == INF_EMPTY) {
            Wait(InfCompletionSignal(context));
            continue;
        }
        if (code != INF_OK || id->slot != status.id.slot || id->generation != status.id.generation)
            return INF_INVALID;
        return status.status;
    }
}

static int direct(BOOL generate)
{
    InferenceBase = OpenLibrary((CONST_STRPTR)"inference.library", INF_E4_VERSION);
    CHECK(InferenceBase);
    struct InfModel *model;
    struct InfTensorInfo in, out;
    ULONG before = AvailMem(MEMF_ANY);
    if (generate) {
        CHECK(InfLoadModelFile(INF_BACKEND_LLAMA_CPU, INF_FORMAT_GGUF_V3,
                              (CONST_STRPTR)"SYS:d3.model", &model) == INF_OK);
    } else {
        ULONG size;
        APTR bytes = artifact(&size);
        CHECK(bytes && InfLoadModel(INF_BACKEND_SNN_CPU, INF_FORMAT_LIF_BINARY64,
                                    bytes, size, &model, NULL) == INF_OK);
        free(bytes);
        CHECK(InfGetTensorInfo(model, INF_INPUT, &in) == INF_OK &&
              InfGetTensorInfo(model, INF_OUTPUT, &out) == INF_OK && out.bytes == 3 * sizeof(double));
    }
    struct InfContext *context;
    CHECK(InfCreateContext(&context) == INF_OK);
    ULONG opened = AvailMem(MEMF_ANY);
    struct InfSession *sessions[2];
    CHECK(InfCreateSession(model, &sessions[0], NULL) == INF_OK &&
          InfCreateSession(model, &sessions[1], NULL) == INF_OK);
    printf("METRIC guest_before=%lu after_open=%lu after_two_bindings=%lu\n",
           (unsigned long)before, (unsigned long)opened, (unsigned long)AvailMem(MEMF_ANY));
    unsigned long long start = clock_ticks();
    if (generate) {
        struct InfGeneration options = {sizeof(options), prompt, sizeof(prompt) - 1, GENERATION_COUNT};
        struct InfRequestID id;
        CHECK(InfSubmitGenerationA(context, sessions[0], &options, &id) == INF_OK);
        unsigned long long first = 0;
        for (ULONG i = 0; i < GENERATION_COUNT; ++i) {
            struct InfPartial part;
            unsigned char bytes[256];
            LONG status;
            while ((status = InfGetPartial(context, &id, &part, bytes, sizeof(bytes))) == INF_EMPTY)
                Wait(InfCompletionSignal(context));
            CHECK(status == INF_OK && part.sequence == i + 1 && part.element_id == tokens[i] &&
                  part.bytes == strlen(pieces[i]) && !memcmp(bytes, pieces[i], part.bytes));
            if (!i)
                first = clock_ticks();
            CHECK(InfAckPartial(context, &id, part.sequence) == INF_OK);
        }
        CHECK(direct_completion(context, &id) == INF_OK);
        CHECK(InfAckCompletion(context, &id) == INF_OK && InfReleaseRequest(context, &id) == INF_OK);
        printf("METRIC gen first_ticks=%llu terminal_ticks=%llu\n", first - start, clock_ticks() - start);
    } else {
        for (unsigned step = 0; step < SNN_STEPS; ++step) {
            struct InfRequestID ids[2];
            double value = intensities[step];
            struct InfTensor tensor = {in, &value, sizeof(value)};
            for (unsigned side = 0; side < 2; ++side) {
                struct InfRequest request = {.size = sizeof(request), .ticks = steps[step],
                    .input = &tensor, .flags = side == 0 && step < 2 ? INF_REQUEST_REWARD : 0,
                    .reward = 1, .learning_rate = 1};
                CHECK(InfSubmitA(context, sessions[side], INF_ASYNC_ADVANCE, &request, &ids[side]) == INF_OK);
            }
            for (unsigned side = 0; side < 2; ++side) {
                /* Runtime may complete independent requests in either order. */
                struct InfAsyncStatus done;
                LONG status;
                while ((status = InfGetCompletion(context, &done)) == INF_EMPTY)
                    Wait(InfCompletionSignal(context));
                CHECK(status == INF_OK && done.status == INF_OK);
                unsigned session = done.id.slot == ids[0].slot &&
                    done.id.generation == ids[0].generation ? 0 : 1;
                CHECK(done.id.slot == ids[session].slot && done.id.generation == ids[session].generation);
                double rates[3];
                CHECK(InfCopyResult(context, &done.id, rates, sizeof(rates)) == INF_OK);
                rates_log(session, step, rates);
                CHECK(InfAckCompletion(context, &done.id) == INF_OK &&
                      InfReleaseRequest(context, &done.id) == INF_OK);
            }
        }
        printf("METRIC snn requests=%u ticks=%llu\n", 2 * SNN_STEPS, clock_ticks() - start);
    }
    CHECK(InfCloseContext(context) == INF_OK && InfReleaseSession(sessions[0]) == INF_OK &&
          InfReleaseSession(sessions[1]) == INF_OK && InfReleaseModel(model) == INF_OK);
    RemLibrary(InferenceBase);
    CloseLibrary(InferenceBase);
    CHECK(!listed((CONST_STRPTR)"inference.library"));
    puts("PASS direct v4 comparison");
    return 0;
}

/* SE1 R1: fault-stage scripts (cognition.c R1_*), selected by the first
 * binding's policy flags. Records are real v4 records, altered by D3's
 * fault-stage wrappers.
 */
enum { R1_STRAY = 1, R1_DUPLICATE, R1_PHASE, R1_MISROUTE, R1_DROP, R1_HOLD, R1_EXHAUST,
       R1_ORPHAN, R1_VANISH };

struct R1 {
    struct AgentAsync *agents;
    struct AgentCognitive *cog;
    struct AgentCognitiveBinding *a, *b;
    struct Policy permissions;
    ULONG transitions;
    BOOL generate;
};

static LONG r1_pump(struct R1 *t)
{
    LONG status;
    do {
        status = AgentAsyncPump(t->agents, 4);
        if (status == AGENT_FAILED_UNKNOWN_EFFECT) {
            t->transitions++; /* reported once, when the component is disabled */
            status = AGENT_MORE;
        }
    } while (status == AGENT_MORE);
    return status;
}

static int r1_accounting(struct R1 *t, struct AgentCognitiveAccounting *a)
{
    memset(a, 0, sizeof(*a));
    a->size = sizeof(*a);
    CHECK(AgentCogAccounting(t->cog, a) == AGENT_OK && a->size == sizeof(*a));
    return 0;
}

static void r1_log(const char *name, const struct AgentCognitiveAccounting *a)
{
    printf("R1 %s state=%lu reason=%lu stray=%lu orphan=%lu duplicate=%lu mismatched=%lu "
           "recovered=%lu unconfirmed=%lu residue=%lu healed=%lu untracked=%lu pending=%lu/%lu "
           "acknowledged=%lu refused=%lu checks_failed=%lu\n", name,
           (unsigned long)a->state, (unsigned long)a->reason, (unsigned long)a->stray,
           (unsigned long)a->orphan, (unsigned long)a->duplicate, (unsigned long)a->mismatched,
           (unsigned long)a->recovered, (unsigned long)a->unconfirmed, (unsigned long)a->residue,
           (unsigned long)a->healed, (unsigned long)a->untracked, (unsigned long)a->pending,
           (unsigned long)a->capacity, (unsigned long)a->acknowledged, (unsigned long)a->refused,
           (unsigned long)a->checks_failed);
    fflush(stdout);
}

static LONG r1_submit(struct R1 *t, struct AgentCognitiveBinding *binding, ULONG size, ULONG *id)
{
    static const double one = 1;
    struct AgentCognitiveFragment fragment = {prompt, sizeof(prompt) - 1, 1, 1};
    struct AgentCognitiveRequest request = {.observation = {1, 1}};
    if (t->generate) {
        request.fragments = &fragment;
        request.fragment_count = 1;
        request.tokens = size;
    } else {
        request.inputs = &one;
        request.input_count = 1;
        request.ticks = size;
    }
    return AgentCogSubmit(binding, &request, id);
}

/* Wait until D3 reports the operation terminal; the D2 outcome must be
 * quiescent with the same effect before the D3 record is released.
 */
static int r1_wait(struct R1 *t, ULONG id, struct AgentCognitiveResult *result)
{
    for (;;) {
        CHECK(r1_pump(t) == AGENT_OK);
        result->sequence = 0;
        result->data = NULL;
        CHECK(AgentCogRead(t->cog, id, result) == AGENT_OK);
        if (result->terminal)
            break;
        Wait(AgentAsyncSignal(t->agents));
    }
    struct AgentAsyncResult state;
    CHECK(AgentAsyncInspect(t->agents, id, &state) == AGENT_OK && state.quiescent &&
          state.effect == result->effect);
    return 0;
}

static int r1_release(struct R1 *t, ULONG id)
{
    CHECK(AgentCogRelease(t->cog, id) == AGENT_OK);
    return 0;
}

/* One complete operation; returns its D3 flags through *flags. */
static int r1_run(struct R1 *t, struct AgentCognitiveBinding *binding, ULONG size, ULONG *flags)
{
    ULONG id;
    struct AgentCognitiveResult result = {0};
    CHECK(r1_submit(t, binding, size, &id) == AGENT_PENDING);
    CHECK(!r1_wait(t, id, &result));
    CHECK(result.native_status == INF_OK && result.effect == AGENT_EFFECT_APPLIED);
    if (t->generate) {
        CHECK(result.last_sequence == size && result.available_pieces == size);
        unsigned char bytes[256];
        for (ULONG i = 0; i < size; ++i) {
            result.sequence = i + 1;
            result.data = bytes;
            result.capacity = sizeof(bytes);
            CHECK(AgentCogRead(t->cog, id, &result) == AGENT_OK && !gen_compare(&result, bytes, i));
        }
    } else {
        CHECK(result.bytes == 3 * sizeof(double));
    }
    *flags = result.native_flags & (AGENT_COG_FLAG_RECOVERED | AGENT_COG_FLAG_UNCONFIRMED);
    return r1_release(t, id);
}

/* Pump without waiting until the accounting satisfies a condition. */
static int r1_settle(struct R1 *t, struct AgentCognitiveAccounting *a, ULONG rounds)
{
    for (ULONG i = 0; i < rounds; ++i) {
        CHECK(r1_pump(t) == AGENT_OK);
        Delay(1);
    }
    return r1_accounting(t, a);
}

static int r1_open(struct R1 *t, ULONG script, BOOL generate)
{
    memset(t, 0, sizeof(*t));
    t->generate = generate;
    struct AgentAsyncLimits limits = {2, 2, 1, 0, 0, 0, 0};
    CHECK(AgentAsyncOpen(&limits, &t->agents) == AGENT_OK);
    struct AgentCognitiveModel model = {.mode = generate ? AGENT_COG_GENERATION : AGENT_COG_TEMPORAL,
                                        .path = (CONST_STRPTR)"SYS:d3.model"};
    if (!generate)
        CHECK((model.artifact = artifact(&model.artifact_bytes)));
    LONG opened = AgentCogOpen(t->agents, &model, &t->cog);
    free((void *)model.artifact);
    CHECK(opened == AGENT_OK);
    t->permissions = (struct Policy){.permitted = TRUE};
    struct AgentCognitivePolicy policy = make_policy(&t->permissions);
    policy.agent.flags = script;
    CHECK(AgentCogBind(t->cog, &policy, &t->a) == AGENT_OK);
    policy.agent.flags = 0;
    CHECK(AgentCogBind(t->cog, &policy, &t->b) == AGENT_OK);
    return 0;
}

static int r1_close(struct R1 *t)
{
    struct AgentAsyncStats stats;
    CHECK(AgentAsyncAccounting(t->agents, &stats) == AGENT_OK && !stats.charged &&
          !stats.provider_held && !stats.invalid_replies);
    CHECK(AgentCogUnbind(t->a) == AGENT_OK && AgentCogUnbind(t->b) == AGENT_OK);
    CHECK(AgentCogClose(t->cog) == AGENT_OK && AgentAsyncClose(t->agents) == AGENT_OK);
    return 0;
}

#define R1_EXPECT(a, field, value) CHECK((a).field == (value))

static int r1_common(const struct AgentCognitiveAccounting *a)
{
    CHECK(a->capacity == 4 && !a->checks_failed && !a->residue && !a->pending);
    return 0;
}

static int r1_temporal_case(ULONG script)
{
    struct R1 t;
    struct AgentCognitiveAccounting a;
    ULONG flags, other;
    ULONG before = AvailMem(MEMF_ANY);
    CHECK(!r1_open(&t, script, FALSE));
    switch (script) {
    case 0:
        CHECK(!r1_run(&t, t.a, 4, &flags) && !flags);
        CHECK(!r1_accounting(&t, &a));
        r1_log("control", &a);
        CHECK(!a.stray && !a.recovered && a.acknowledged == 1 && !a.refused);
        puts("PASS control without a script: one record accepted and acknowledged");
        break;
    case R1_STRAY:
        CHECK(!r1_run(&t, t.a, 4, &flags) && !flags);
        CHECK(!r1_run(&t, t.a, 4, &flags) && !flags);
        CHECK(!r1_accounting(&t, &a));
        r1_log("stray", &a);
        R1_EXPECT(a, stray, 1);
        CHECK(a.refused == 1 && a.acknowledged == 2 && !a.recovered && !a.mismatched);
        puts("PASS F1 stale generation in a live slot refused by key; the live record unaffected");
        break;
    case R1_DUPLICATE:
        CHECK(!r1_run(&t, t.a, 4, &flags) && !flags);
        CHECK(!r1_accounting(&t, &a));
        r1_log("duplicate", &a);
        CHECK(a.duplicate == 1 && a.acknowledged == 1 && !a.refused && !a.recovered);
        puts("PASS F3 duplicate never acknowledged; operation finished once");
        break;
    case R1_PHASE:
        CHECK(!r1_run(&t, t.a, 4, &flags) && flags == AGENT_COG_FLAG_RECOVERED);
        CHECK(!r1_accounting(&t, &a));
        r1_log("phase", &a);
        CHECK(a.mismatched == 1 && a.recovered == 1 && a.acknowledged == 1 && !a.refused);
        puts("PASS F4 non-terminal record refused; finished from the poll at the boundary, receipt returned");
        break;
    case R1_MISROUTE: {
        ULONG first, second;
        struct AgentCognitiveResult r1 = {0}, r2 = {0};
        CHECK(r1_submit(&t, t.a, 4, &first) == AGENT_PENDING &&
              r1_submit(&t, t.b, 4, &second) == AGENT_PENDING);
        CHECK(!r1_wait(&t, first, &r1) && !r1_wait(&t, second, &r2));
        CHECK(r1.native_status == INF_OK && r2.native_status == INF_OK &&
              r1.effect == AGENT_EFFECT_APPLIED && r2.effect == AGENT_EFFECT_APPLIED);
        flags = r1.native_flags & AGENT_COG_FLAG_RECOVERED;
        other = r2.native_flags & AGENT_COG_FLAG_RECOVERED;
        CHECK((flags != 0) != (other != 0));
        CHECK(!r1_release(&t, first) && !r1_release(&t, second));
        CHECK(!r1_accounting(&t, &a));
        r1_log("misroute", &a);
        CHECK(a.mismatched == 1 && a.recovered == 1 && a.acknowledged == 2 && !a.refused);
        puts("PASS F5 record under another live key refused; its owner recovered, the other finished normally");
        break;
    }
    case R1_DROP:
        CHECK(!r1_run(&t, t.a, 4, &flags) && flags == AGENT_COG_FLAG_RECOVERED);
        CHECK(!r1_accounting(&t, &a));
        r1_log("drop", &a);
        CHECK(a.recovered == 1 && a.acknowledged == 1 && !a.refused);
        puts("PASS F8 lost record: finished from the poll; the consumed receipt was returned, no residue");
        break;
    case R1_HOLD: {
        CHECK(!r1_run(&t, t.a, 4, &flags) && flags == AGENT_COG_FLAG_RECOVERED);
        CHECK(!r1_accounting(&t, &a));
        r1_log("hold-residue", &a);
        CHECK(a.recovered == 1 && a.residue == 1 && a.pending == 1 && !a.state && !a.checks_failed);
        /* R-2a: residue keeps the session and the context; service continues. */
        CHECK(!r1_run(&t, t.b, 4, &flags) && !flags);
        CHECK(!r1_run(&t, t.a, 4, &flags) && !flags);
        CHECK(AgentCogUnbind(t.b) == AGENT_OK && AgentCogUnbind(t.a) == AGENT_BUSY);
        CHECK(AgentCogClose(t.cog) == AGENT_BUSY && AgentAsyncClose(t.agents) == AGENT_BUSY);
        CHECK(!r1_accounting(&t, &a) && a.residue == 1 && !a.state);
        CHECK(AgentCogAccounting(t.cog, NULL) == AGENT_OK); /* late delivery */
        CHECK(!r1_settle(&t, &a, 1));
        r1_log("hold-late", &a);
        CHECK(a.healed == 1 && !a.residue && !a.pending && !a.stray);
        CHECK(AgentCogUnbind(t.a) == AGENT_OK);
        struct AgentCognitivePolicy policy = make_policy(&t.permissions);
        CHECK(AgentCogBind(t.cog, &policy, &t.a) == AGENT_OK &&
              AgentCogBind(t.cog, &policy, &t.b) == AGENT_OK);
        CHECK(!r1_run(&t, t.a, 4, &flags) && !flags);
        puts("PASS F8 residue: retained without disabling, refused close kept ownership, late record healed it");
        break;
    }
    case R1_ORPHAN:
        CHECK(!r1_run(&t, t.a, 4, &flags) && !flags);
        for (ULONG i = 0; i < 400; ++i) {
            CHECK(!r1_accounting(&t, &a));
            if (a.orphan == 2 && a.residue == 1 && a.pending == 1)
                break;
            CHECK(r1_pump(&t) == AGENT_OK);
            Delay(1);
        }
        r1_log("orphan", &a);
        CHECK(a.orphan == 2 && a.residue == 1 && !a.state && !a.checks_failed);
        CHECK(AgentCogAccounting(t.cog, NULL) == AGENT_OK);
        CHECK(!r1_settle(&t, &a, 1));
        r1_log("orphan-late", &a);
        CHECK(a.healed == 1 && !a.residue && !a.pending);
        puts("PASS F2 requests no operation tracks: released when terminal, quarantined while live, residue healed");
        break;
    case R1_VANISH: {
        ULONG id;
        struct AgentCognitiveResult result = {0};
        CHECK(r1_submit(&t, t.a, 4, &id) == AGENT_PENDING && !r1_wait(&t, id, &result));
        printf("R1 vanish result: status=%ld effect=%d flags=0x%lx\n", (long)result.native_status,
               (int)result.effect, (unsigned long)result.native_flags);
        CHECK(result.native_status == INF_INVALID && result.effect == AGENT_EFFECT_UNKNOWN &&
              (result.native_flags & AGENT_COG_FLAG_UNCONFIRMED));
        CHECK(!r1_release(&t, id));
        CHECK(!r1_accounting(&t, &a));
        r1_log("vanish", &a);
        CHECK(a.unconfirmed == 1 && a.pending == 1 && !a.residue);
        CHECK(!r1_settle(&t, &a, 3) && a.pending == 1); /* still unconfirmed: key kept */
        CHECK(AgentCogAccounting(t.cog, NULL) == AGENT_OK); /* the library confirms again */
        CHECK(!r1_settle(&t, &a, 1));
        r1_log("vanish-reconciled", &a);
        CHECK(!a.pending && a.acknowledged == 1 && !a.refused);
        puts("PASS unconfirmed request: effect unknown, key kept until a terminal poll, then released");
        break;
    }
    }
    CHECK(!r1_accounting(&t, &a) && !r1_common(&a) && !a.state && !t.transitions);
    CHECK(!r1_close(&t));
    printf("METRIC r1 script=%lu heap_delta=%ld\n", (unsigned long)script,
           (long)before - (long)AvailMem(MEMF_ANY));
    return 0;
}

static int r1_exhaust(void)
{
    struct R1 t;
    struct AgentCognitiveAccounting a;
    ULONG flags;
    CHECK(!r1_open(&t, R1_EXHAUST, TRUE));
    for (ULONG i = 0; i < 4; ++i)
        CHECK(!r1_run(&t, t.a, 1, &flags) && flags == AGENT_COG_FLAG_RECOVERED);
    CHECK(!r1_accounting(&t, &a));
    r1_log("exhaust-full", &a);
    CHECK(a.residue == 4 && a.pending == 4 && !a.state && !t.transitions);
    /* Table full: the next residue disables the component. */
    ULONG short_id, long_id;
    struct AgentCognitiveResult short_result = {0}, long_result = {0};
    CHECK(r1_submit(&t, t.a, 1, &short_id) == AGENT_PENDING &&
          r1_submit(&t, t.b, GENERATION_COUNT, &long_id) == AGENT_PENDING);
    CHECK(!r1_wait(&t, short_id, &short_result) && !r1_wait(&t, long_id, &long_result));
    CHECK(short_result.native_status == INF_OK && short_result.effect == AGENT_EFFECT_APPLIED);
    CHECK(long_result.native_status == INF_CANCELED &&
          (long_result.native_flags & AGENT_COG_FLAG_RECOVERED) &&
          long_result.effect == ((long_result.native_flags & INF_ASYNC_EFFECTS_COMMITTED) ?
                                 AGENT_EFFECT_APPLIED : AGENT_EFFECT_ABSENT));
    printf("R1 exhaust outstanding: status=%ld pieces=%lu effect=%d\n",
           (long)long_result.native_status, (unsigned long)long_result.available_pieces,
           (int)long_result.effect);
    CHECK(!r1_accounting(&t, &a));
    r1_log("exhaust-disabled", &a);
    CHECK(a.state == AGENT_COG_DISABLED && a.reason == AGENT_COG_REASON_TABLE &&
          a.untracked == 2 && a.residue == 4 && t.transitions == 1 && !a.checks_failed);
    ULONG id = 9;
    CHECK(r1_submit(&t, t.a, 1, &id) == AGENT_COG_UNAVAILABLE && !id);
    struct AgentCognitivePolicy policy = make_policy(&t.permissions);
    struct AgentCognitiveBinding *extra = NULL;
    CHECK(AgentCogBind(t.cog, &policy, &extra) == AGENT_COG_UNAVAILABLE && !extra);
    CHECK(AgentCogRead(t.cog, short_id, &short_result) == AGENT_OK);
    CHECK(!r1_release(&t, short_id) && !r1_release(&t, long_id));
    CHECK(AgentCogUnbind(t.a) == AGENT_BUSY && AgentCogUnbind(t.b) == AGENT_BUSY);
    CHECK(AgentCogClose(t.cog) == AGENT_BUSY && AgentAsyncClose(t.agents) == AGENT_BUSY);
    CHECK(AgentCogAccounting(t.cog, NULL) == AGENT_OK);
    CHECK(!r1_settle(&t, &a, 1));
    r1_log("exhaust-late", &a);
    CHECK(a.healed == 4 && a.stray == 2 && !a.residue && !a.pending && a.state == AGENT_COG_DISABLED);
    CHECK(AgentCogUnbind(t.a) == AGENT_OK && AgentCogUnbind(t.b) == AGENT_OK);
    CHECK(AgentCogClose(t.cog) == AGENT_OK && AgentAsyncClose(t.agents) == AGENT_OK);
    puts("PASS quarantine exhaustion: disabled, outstanding request cancelled and finished, "
         "admission refused, ownership kept until late records, then closed");
    return 0;
}

static int r1_generation_drop(void)
{
    struct R1 t;
    struct AgentCognitiveAccounting a;
    ULONG flags;
    CHECK(!r1_open(&t, R1_DROP, TRUE));
    CHECK(!r1_run(&t, t.a, 4, &flags) && flags == AGENT_COG_FLAG_RECOVERED);
    CHECK(!r1_run(&t, t.b, 4, &flags) && !flags);
    CHECK(!r1_accounting(&t, &a));
    r1_log("gen-drop", &a);
    CHECK(a.recovered == 1 && a.acknowledged == 2 && !r1_common(&a));
    CHECK(!r1_close(&t));
    puts("PASS generation lost record: byte parity of every piece, partials returned, finished from the poll");
    return 0;
}

static int r1(const char *mode)
{
    if (!strcmp(mode, "r1-gen"))
        return r1_generation_drop() || r1_exhaust();
    static const ULONG scripts[] = {0, R1_STRAY, R1_DUPLICATE, R1_PHASE, R1_MISROUTE, R1_DROP,
                                    R1_HOLD, R1_ORPHAN, R1_VANISH, R1_DROP, 0};
    for (ULONG i = 0; i < sizeof(scripts) / sizeof(scripts[0]); ++i)
        CHECK(!r1_temporal_case(scripts[i]));
    /* Control without agents.library: a v4 context per iteration. */
    InferenceBase = OpenLibrary((CONST_STRPTR)"inference.library", INF_E4_VERSION);
    CHECK(InferenceBase);
    for (ULONG i = 0; i < 3; ++i) {
        ULONG before = AvailMem(MEMF_ANY);
        struct InfContext *context;
        CHECK(InfCreateContext(&context) == INF_OK && InfCloseContext(context) == INF_OK);
        printf("METRIC r1 direct-context heap_delta=%ld\n", (long)before - (long)AvailMem(MEMF_ANY));
    }
    CloseLibrary(InferenceBase);
    return 0;
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    puts("D3 hosted client");
    if (!strcmp(argv[1], "integrated-absent")) {
        ULONG before = AvailMem(MEMF_ANY);
        AgentsBase = OpenLibrary((CONST_STRPTR)"agents.library", 3);
        CHECK(AgentsBase);
        ULONG opened = AvailMem(MEMF_ANY);
        CHECK(!deterministic_heap() && !absent());
        RemLibrary(AgentsBase);
        CloseLibrary(AgentsBase);
        CHECK(!listed((CONST_STRPTR)"agents.library"));
        printf("METRIC module_free_before=%lu module_free_open=%lu module_free_final=%lu\n",
               (unsigned long)before, (unsigned long)opened,
               (unsigned long)AvailMem(MEMF_ANY));
        puts("D3 COMPLETE");
        return 0;
    }
    struct MsgPort *timer_port = CreateMsgPort();
    CHECK(timer_port);
    struct IORequest *io = CreateIORequest(timer_port, sizeof(struct timerequest));
    CHECK(io && !OpenDevice((CONST_STRPTR)"timer.device", UNIT_ECLOCK, io, 0));
    TimerBase = io->io_Device;
    struct EClockVal ignored;
    printf("METRIC eclock_hz=%lu\n", (unsigned long)ReadEClock(&ignored));
    if (!strncmp(argv[1], "direct-", 7)) {
        CHECK(!direct(!strcmp(argv[1], "direct-gen")));
    } else {
        AgentsBase = OpenLibrary((CONST_STRPTR)"agents.library", 3);
        CHECK(AgentsBase);
        if (!strcmp(argv[1], "no-language"))
            CHECK(!unsupported_backend());
        else if (!strncmp(argv[1], "r1-", 3))
            CHECK(!r1(argv[1]));
        else
            CHECK(!integrated(argv[1]));
        struct Library *inference = OpenLibrary((CONST_STRPTR)"inference.library", INF_E4_VERSION);
        CHECK(inference);
        RemLibrary(inference);
        CloseLibrary(inference);
        CHECK(!listed((CONST_STRPTR)"inference.library"));
        RemLibrary(AgentsBase);
        CloseLibrary(AgentsBase);
        CHECK(!listed((CONST_STRPTR)"agents.library"));
    }
    CloseDevice(io);
    DeleteIORequest(io);
    DeleteMsgPort(timer_port);
    puts("D3 COMPLETE");
    return 0;
}
