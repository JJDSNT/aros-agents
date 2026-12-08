#include <stdio.h>
#include <string.h>
#include <exec/memory.h>
#include <devices/timer.h>
#include <dos/dostags.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/timer.h>

#ifdef D1_DIRECT
#include "direct.h"
#define D1_MODE "direct"
#else
#include <proto/agents.h>
struct Library *AgentsBase;
#ifdef AGENTS_TEST_ALLOCATOR
#define D1_MODE "fault"
#else
#define D1_MODE "library"
#endif
#endif

struct Device *TimerBase;

enum { RESOURCE = 1, MIDI, MEM_QUERY };
enum { EFFECT = 1, MEMORY = 2 };

struct Fixture {
    struct Agent *agent;
    LONG target;
    LONG attempts;
    LONG effects;
    LONG last;
    BOOL allowed;
    BOOL reenter;
    LONG nested[3];
    enum AgentEffect effect;
    APTR buffer;
    ULONG memory_type;
};

static enum AgentDecision resource(APTR context, const struct AgentObservation *obs,
                                   struct AgentAction *action)
{
    struct Fixture *fixture = context;
    if (obs->kind != RESOURCE || obs->value < 0)
        return AGENT_BAD_OBSERVATION;
    if (obs->value >= fixture->target)
        return AGENT_SATISFIED;
    *action = (struct AgentAction){ EFFECT, 1 };
    return AGENT_PROPOSE;
}

#ifndef AGENTS_TEST_ALLOCATOR
static enum AgentDecision midi(APTR context, const struct AgentObservation *obs,
                               struct AgentAction *action)
{
    (void)context;
    if (obs->kind != MIDI)
        return AGENT_BAD_OBSERVATION;
    switch (obs->value) {
    case 0:
        return AGENT_NO_ACTION;
    case 1:
        *action = (struct AgentAction){ EFFECT, 2 };
        break;
    case 2:
        *action = (struct AgentAction){ EFFECT, 3 };
        break;
    case 3:
        *action = (struct AgentAction){ EFFECT, -1 };
        break;
    case 4:
        *action = (struct AgentAction){ 99, 1 };
        break;
    default:
        return AGENT_BAD_OBSERVATION;
    }
    return AGENT_PROPOSE;
}

static enum AgentDecision query(APTR context, const struct AgentObservation *obs,
                                struct AgentAction *action)
{
    (void)context;
    if (obs->kind != MEM_QUERY)
        return AGENT_BAD_OBSERVATION;
    *action = (struct AgentAction){ MEMORY, obs->value };
    return AGENT_PROPOSE;
}
#endif

static BOOL validate(APTR context, const struct AgentAction *action)
{
    (void)context;
    return action->argument > 0 && action->argument <= 3;
}

static BOOL authorize(APTR context, const struct AgentAction *action)
{
    (void)action;
    return ((struct Fixture *)context)->allowed;
}

static enum AgentEffect invoke(APTR context, const struct AgentAction *action)
{
    struct Fixture *fixture = context;
    fixture->attempts++;
    if (fixture->reenter) {
        const struct AgentObservation nested = { RESOURCE, 0 };
        fixture->nested[0] = AgentStep(fixture->agent, &nested);
        fixture->nested[1] = AgentStop(fixture->agent);
        fixture->nested[2] = AgentDestroy(fixture->agent);
    }
    if (fixture->effect == AGENT_EFFECT_APPLIED) {
        fixture->effects++;
        fixture->last = action->argument;
    }
    return fixture->effect;
}

#ifndef AGENTS_TEST_ALLOCATOR
static enum AgentEffect read_memory_type(APTR context, const struct AgentAction *action)
{
    (void)action;
    struct Fixture *fixture = context;
    fixture->attempts++;
    fixture->memory_type = TypeOfMem(fixture->buffer);
    return fixture->memory_type ? AGENT_EFFECT_APPLIED : AGENT_EFFECT_ABSENT;
}
#endif

static struct AgentConfig resource_config(struct Fixture *fixture)
{
    return (struct AgentConfig){
        .objective = AGENT_MAINTENANCE,
        .decide = resource, .strategy_context = fixture, .capability = EFFECT,
        .validate = validate, .authorize = authorize, .invoke = invoke,
        .capability_context = fixture
    };
}

#define CHECK(condition) do { \
    if (!(condition)) { \
        printf("FAIL line %d: %s\n", __LINE__, #condition); \
        return 0; \
    } \
} while (0)

#ifndef AGENTS_TEST_ALLOCATOR
static int trace(struct Fixture *fixture, ULONG kind, LONG value, LONG expected,
                 LONG attempts, LONG effects, LONG last)
{
    const struct AgentObservation observation = { kind, value };
    LONG result = AgentStep(fixture->agent, &observation);
    if (result != expected || fixture->attempts != attempts ||
        fixture->effects != effects || fixture->last != last) {
        printf("FAIL trace %lu/%ld result=%ld/%ld attempts=%ld/%ld effects=%ld/%ld last=%ld/%ld\n",
               (unsigned long)kind, (long)value, (long)result, (long)expected,
               (long)fixture->attempts, (long)attempts, (long)fixture->effects,
               (long)effects, (long)fixture->last, (long)last);
        return 0;
    }
    return 1;
}

struct ForeignCall {
    struct Task *owner;
    ULONG ready;
    struct Agent *agent;
    LONG result[3];
};

static LONG foreign_entry(void)
{
    struct ForeignCall *call = FindTask(NULL)->tc_UserData;
    const struct AgentObservation obs = { RESOURCE, 0 };
    call->result[0] = AgentStep(call->agent, &obs);
    call->result[1] = AgentStop(call->agent);
    call->result[2] = AgentDestroy(call->agent);
    Signal(call->owner, call->ready);
    Wait(SIGBREAKF_CTRL_C);
    return 0;
}

static int foreign_refused(struct Agent *agent)
{
    BYTE signal = AllocSignal(-1);
    CHECK(signal >= 0);
    struct ForeignCall call = { .owner = FindTask(NULL), .ready = 1UL << signal,
                                .agent = agent };
    struct Process *proc = CreateNewProcTags(NP_Entry, (IPTR)foreign_entry,
        NP_UserData, (IPTR)&call, NP_Name, (IPTR)"D1 ownership probe",
        NP_NotifyOnDeath, (IPTR)TRUE, NP_CloseInput, (IPTR)FALSE,
        NP_CloseOutput, (IPTR)FALSE, TAG_DONE);
    if (proc) {
        ULONG child = GetETaskID(&proc->pr_Task);
        Wait(call.ready);
        Signal(&proc->pr_Task, SIGBREAKF_CTRL_C);
        ChildWait(child);
        ChildFree(child);
    }
    FreeSignal(signal);
    CHECK(proc && call.result[0] == AGENT_WRONG_TASK &&
          call.result[1] == AGENT_WRONG_TASK && call.result[2] == AGENT_WRONG_TASK);
    return 1;
}

static int oracles(void)
{
    struct Fixture goal = {.target = 3, .allowed = TRUE, .effect = AGENT_EFFECT_APPLIED};
    struct Fixture maintain = {.target = 3, .effect = AGENT_EFFECT_APPLIED};
    struct AgentConfig cfg = resource_config(&goal);
    cfg.objective = AGENT_ACHIEVEMENT;
    CHECK(AgentCreate(&cfg, &goal.agent) == AGENT_OK);
    cfg = resource_config(&maintain);
    CHECK(AgentCreate(&cfg, &maintain.agent) == AGENT_OK);
    CHECK(goal.agent != maintain.agent);
    CHECK(foreign_refused(maintain.agent));
    CHECK(trace(&goal, RESOURCE, 2, AGENT_APPLIED, 1, 1, 1));
    CHECK(trace(&maintain, RESOURCE, 0, AGENT_DENIED, 0, 0, 0));
    CHECK(trace(&goal, RESOURCE, 3, AGENT_ACHIEVED, 1, 1, 1));
    CHECK(trace(&goal, RESOURCE, 0, AGENT_ACHIEVED, 1, 1, 1));
    CHECK(trace(&maintain, RESOURCE, 3, AGENT_IDLE, 0, 0, 0));
    CHECK(trace(&maintain, RESOURCE, -1, AGENT_INVALID, 0, 0, 0));
    CHECK(AgentStep(maintain.agent, NULL) == AGENT_INVALID);
    maintain.allowed = TRUE;
    maintain.reenter = TRUE;
    CHECK(trace(&maintain, RESOURCE, 1, AGENT_APPLIED, 1, 1, 1));
    CHECK(maintain.nested[0] == AGENT_BUSY && maintain.nested[1] == AGENT_BUSY &&
          maintain.nested[2] == AGENT_BUSY);
    maintain.reenter = FALSE;
    maintain.effect = AGENT_EFFECT_ABSENT;
    CHECK(trace(&maintain, RESOURCE, 1, AGENT_FAILED_NO_EFFECT, 2, 1, 1));
    maintain.effect = AGENT_EFFECT_UNKNOWN;
    CHECK(trace(&maintain, RESOURCE, 1, AGENT_FAILED_UNKNOWN_EFFECT, 3, 1, 1));
    maintain.effect = AGENT_EFFECT_APPLIED;
    CHECK(trace(&maintain, RESOURCE, 1, AGENT_APPLIED, 4, 2, 1));
    maintain.allowed = FALSE;
    CHECK(trace(&maintain, RESOURCE, 1, AGENT_DENIED, 4, 2, 1));
    CHECK(AgentStop(maintain.agent) == AGENT_OK);
    CHECK(AgentStop(maintain.agent) == AGENT_OK);
    CHECK(trace(&maintain, RESOURCE, 0, AGENT_STOPPED, 4, 2, 1));
    CHECK(AgentDestroy(maintain.agent) == AGENT_OK);
    CHECK(AgentDestroy(goal.agent) == AGENT_OK);

    CHECK(AgentCreate(&cfg, &goal.agent) == AGENT_OK);
    CHECK(trace(&goal, RESOURCE, 3, AGENT_IDLE, 1, 1, 1));
    CHECK(AgentDestroy(goal.agent) == AGENT_OK);

    struct Fixture other = {.allowed = TRUE, .effect = AGENT_EFFECT_APPLIED};
    cfg = resource_config(&other);
    cfg.decide = midi;
    CHECK(AgentCreate(&cfg, &other.agent) == AGENT_OK);
    CHECK(trace(&other, MIDI, 0, AGENT_IDLE, 0, 0, 0));
    CHECK(trace(&other, MIDI, 1, AGENT_APPLIED, 1, 1, 2));
    CHECK(trace(&other, MIDI, 2, AGENT_APPLIED, 2, 2, 3));
    CHECK(trace(&other, MIDI, 3, AGENT_INVALID, 2, 2, 3));
    CHECK(trace(&other, MIDI, 4, AGENT_INVALID, 2, 2, 3));
    CHECK(AgentDestroy(other.agent) == AGENT_OK);
    puts("PASS objective traces, isolation, refusal, reentry, wrong task, stop, failure and reuse");

    struct Fixture native = {.allowed = TRUE, .buffer = AllocVec(16, MEMF_PUBLIC)};
    CHECK(native.buffer);
    cfg = resource_config(&native);
    cfg.capability = MEMORY;
    cfg.decide = query;
    cfg.invoke = read_memory_type;
    CHECK(AgentCreate(&cfg, &native.agent) == AGENT_OK);
    CHECK(trace(&native, MEM_QUERY, 1, AGENT_APPLIED, 1, 0, 0));
    CHECK(native.memory_type == TypeOfMem(native.buffer) && native.memory_type != 0);
    native.allowed = FALSE;
    CHECK(trace(&native, MEM_QUERY, 1, AGENT_DENIED, 1, 0, 0));
    CHECK(AgentDestroy(native.agent) == AGENT_OK);
    FreeVec(native.buffer);
    printf("PASS TypeOfMem mediated flags=%lu\n", (unsigned long)native.memory_type);
    return 1;
}
#endif

static int creation(void)
{
    struct Fixture fixture = {0};
    struct AgentConfig config = resource_config(&fixture);
    struct Agent *agent = (struct Agent *)&fixture;
    struct AgentConfig invalid = config;
    invalid.authorize = NULL;
    CHECK(AgentCreate(&invalid, &agent) == AGENT_INVALID && !agent);
    CHECK(AgentCreate(&config, NULL) == AGENT_INVALID);
    CHECK(AgentCreate(NULL, &agent) == AGENT_INVALID && !agent);
    config.flags = 1;
    agent = (struct Agent *)&fixture;
    ULONG before = AvailMem(MEMF_ANY);
#ifdef AGENTS_TEST_ALLOCATOR
    CHECK(AgentCreate(&config, &agent) == AGENT_NO_MEMORY && !agent);
#else
    CHECK(AgentCreate(&config, &agent) == AGENT_INVALID && !agent);
#endif
    ULONG after = AvailMem(MEMF_ANY);
    config.flags = 0;
    CHECK(AgentCreate(&config, &agent) == AGENT_OK);
    CHECK(AgentDestroy(agent) == AGENT_OK);
    printf("PASS construction refusal and retry free_before=%lu free_after=%lu\n",
           (unsigned long)before, (unsigned long)after);
    return 1;
}

#ifndef AGENTS_TEST_ALLOCATOR
static unsigned long long ticks(ULONG *hz)
{
    struct EClockVal clock;
    *hz = ReadEClock(&clock);
    return ((unsigned long long)clock.ev_hi << 32) | clock.ev_lo;
}

static int measure(void)
{
    enum { DORMANT = 64, STEPS = 10000000, CYCLES = 2000000, SAMPLES = 9 };
    struct Fixture fixture = {.target = 3, .allowed = TRUE, .effect = AGENT_EFFECT_APPLIED};
    struct AgentConfig config = resource_config(&fixture);
    struct Agent *dormant[DORMANT];
    struct MsgPort *port = CreateMsgPort();
    CHECK(port);
    struct IORequest *io = CreateIORequest(port, sizeof(struct timerequest));
    CHECK(io && OpenDevice((CONST_STRPTR)"timer.device", UNIT_ECLOCK, io, 0) == 0);
    TimerBase = io->io_Device;
    ULONG zero = AvailMem(MEMF_ANY);
    CHECK(AgentCreate(&config, &dormant[0]) == AGENT_OK);
    ULONG one = AvailMem(MEMF_ANY);
    for (int i = 1; i < DORMANT; i++)
        CHECK(AgentCreate(&config, &dormant[i]) == AGENT_OK);
    ULONG full = AvailMem(MEMF_ANY);
    Delay(10);
    CHECK(fixture.attempts == 0);
    for (int i = 1; i < DORMANT; i++)
        CHECK(AgentDestroy(dormant[i]) == AGENT_OK);
    struct Agent *agent = dormant[0];
    const struct AgentObservation obs = { RESOURCE, 1 };
    ULONG hz;
    unsigned long long start = ticks(&hz);
    unsigned long long pair = ticks(&hz) - start;
    CHECK(hz);
    printf("METRIC hz=%lu timer_pair_ticks=%llu steps=%d cycles=%d\n",
           (unsigned long)hz, pair, STEPS, CYCLES);
    for (int sample = 0; sample < SAMPLES; sample++) {
        unsigned long long start = ticks(&hz);
        for (int i = 0; i < STEPS; i++)
            CHECK(AgentStep(agent, &obs) == AGENT_APPLIED);
        unsigned long long steps = ticks(&hz) - start;
        start = ticks(&hz);
        for (int i = 0; i < CYCLES; i++) {
            struct Agent *temp;
            CHECK(AgentCreate(&config, &temp) == AGENT_OK);
            CHECK(AgentDestroy(temp) == AGENT_OK);
        }
        unsigned long long lifecycle = ticks(&hz) - start;
        printf("METRIC sample=%d step_ticks=%llu lifecycle_ticks=%llu\n",
               sample, steps, lifecycle);
    }
    CHECK(fixture.attempts == SAMPLES * STEPS && fixture.effects == fixture.attempts);
    CHECK(AgentDestroy(agent) == AGENT_OK);
    ULONG released = AvailMem(MEMF_ANY);
    printf("METRIC free_zero=%lu free_one=%lu free_64=%lu free_released=%lu\n",
           (unsigned long)zero, (unsigned long)one, (unsigned long)full,
           (unsigned long)released);
    CloseDevice(io);
    DeleteIORequest(io);
    DeleteMsgPort(port);
    puts("PASS timed dispatch, dormant instances and repeated create/destroy");
    return 1;
}
#endif

#ifndef D1_DIRECT
static BOOL listed(void)
{
    Forbid();
    BOOL present = FindName(&SysBase->LibList, (CONST_STRPTR)"agents.library") != NULL;
    Permit();
    return present;
}

static int close_and_reopen(void)
{
    RemLibrary(AgentsBase);
    CHECK(listed() && (AgentsBase->lib_Flags & LIBF_DELEXP));
    CloseLibrary(AgentsBase);
    CHECK(!listed());
    ULONG first_close = AvailMem(MEMF_ANY);
    AgentsBase = OpenLibrary((CONST_STRPTR)"agents.library", 1);
    CHECK(AgentsBase && listed());
    ULONG warm_open = AvailMem(MEMF_ANY);
    RemLibrary(AgentsBase);
    CloseLibrary(AgentsBase);
    CHECK(!listed());
    ULONG second_close = AvailMem(MEMF_ANY);
    printf("METRIC module_free_first_close=%lu module_free_warm_open=%lu module_free_second_close=%lu\n",
           (unsigned long)first_close, (unsigned long)warm_open, (unsigned long)second_close);
    puts("PASS deferred expunge, close, disk reopen and second expunge");
    return 1;
}
#endif

int main(int argc, char **argv)
{
#ifndef AGENTS_TEST_ALLOCATOR
    BOOL metrics_only = argc == 2 && strcmp(argv[1], "--metrics") == 0;
#else
    (void)argc;
    (void)argv;
#endif
    printf("D1 mode=%s\n", D1_MODE);
#ifndef D1_DIRECT
    ULONG before = AvailMem(MEMF_ANY);
    AgentsBase = OpenLibrary((CONST_STRPTR)"agents.library", 1);
    if (!AgentsBase) {
        puts("FAIL open agents.library");
        return 20;
    }
    printf("METRIC module_free_before=%lu module_free_open=%lu\n",
           (unsigned long)before, (unsigned long)AvailMem(MEMF_ANY));
#endif
#ifdef AGENTS_TEST_ALLOCATOR
    if (!creation())
        return 20;
#else
    if ((!metrics_only && (!creation() || !oracles())) || !measure())
        return 20;
#endif
#ifndef D1_DIRECT
    if (!close_and_reopen())
        return 20;
#endif
    puts("D1 COMPLETE");
    return 0;
}
