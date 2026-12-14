#include <dos/dostags.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/d3probe.h>
#include <proto/agents.h>
#include <libraries/inference.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { printf("FAIL line %d: %s\n", __LINE__, #expr); return 20; } } while (0)

struct Library *AgentsBase, *D3ProbeBase;
struct Foreign {
    struct D3Probe *probe;
    struct Task *owner;
    ULONG ready;
    LONG status;
};

static LONG foreign_entry(void)
{
    struct Foreign *foreign = FindTask(NULL)->tc_UserData;
    foreign->status = D3ProbeWrongTask(foreign->probe);
    Signal(foreign->owner, foreign->ready);
    Wait(SIGBREAKF_CTRL_C);
    return 0;
}

static BOOL listed(CONST_STRPTR name)
{
    Forbid();
    BOOL present = FindName(&SysBase->LibList, name) != NULL;
    Permit();
    return present;
}

static enum AgentDecision decide(APTR data, const struct AgentObservation *obs,
                                 struct AgentAction *action)
{
    (void)data;
    *action = (struct AgentAction){1, obs->value};
    return AGENT_PROPOSE;
}

static BOOL allow(APTR data, const struct AgentAction *action)
{
    (void)data;
    return action->argument == 7;
}

static enum AgentEffect invoke(APTR data, const struct AgentAction *action)
{
    *(LONG *)data = action->argument;
    return AGENT_EFFECT_APPLIED;
}

static int deterministic(void)
{
    LONG actual = 0;
    struct AgentConfig config = {.objective = AGENT_MAINTENANCE, .decide = decide,
        .capability = 1, .validate = allow, .authorize = allow, .invoke = invoke,
        .capability_context = &actual};
    struct Agent *agent;
    struct AgentAsync *context;
    struct AgentAsyncLimits limits = {1, 1, 1, 0, 0, 0, 0};
    CHECK(AgentCreate(&config, &agent) == AGENT_OK);
    CHECK(AgentStep(agent, &((struct AgentObservation){1, 7})) == AGENT_APPLIED && actual == 7);
    CHECK(AgentStep(agent, &((struct AgentObservation){1, 8})) == AGENT_INVALID && actual == 7);
    CHECK(AgentDestroy(agent) == AGENT_OK);
    CHECK(AgentAsyncOpen(&limits, &context) == AGENT_OK && AgentAsyncSignal(context));
    CHECK(AgentAsyncClose(context) == AGENT_OK);
    return 0;
}

int main(int argc, char **argv)
{
    BOOL absent = argc == 2 && !strcmp(argv[1], "absent");
    AgentsBase = OpenLibrary((CONST_STRPTR)"agents.library", 2);
    CHECK(AgentsBase && !deterministic() && !listed((CONST_STRPTR)"inference.library"));
    D3ProbeBase = OpenLibrary((CONST_STRPTR)"d3probe.library", 1);
    CHECK(D3ProbeBase && !listed((CONST_STRPTR)"inference.library"));
    struct D3Probe *probe;
    LONG status = D3ProbeOpen(&probe);
    if (absent) {
        CHECK(status == INF_UNSUPPORTED && !probe && !deterministic());
        puts("PASS absent inference refusal and deterministic D1/D2");
    } else {
        CHECK(status == INF_OK && probe);
        BYTE signal = AllocSignal(-1);
        CHECK(signal >= 0);
        struct Foreign foreign = {.probe = probe, .owner = FindTask(NULL), .ready = 1UL << signal};
        struct Process *process = CreateNewProcTags(NP_Entry, (IPTR)foreign_entry,
            NP_UserData, (IPTR)&foreign, NP_NotifyOnDeath, (IPTR)TRUE, NP_Name, (IPTR)"D3 foreign",
            NP_CloseInput, (IPTR)FALSE, NP_CloseOutput, (IPTR)FALSE, TAG_DONE);
        CHECK(process);
        ULONG child = GetETaskID(&process->pr_Task);
        Wait(foreign.ready);
        CHECK(foreign.status == INF_OK);
        Signal(&process->pr_Task, SIGBREAKF_CTRL_C);
        ChildWait(child);
        ChildFree(child);
        FreeSignal(signal);
        struct Library *inference = OpenLibrary((CONST_STRPTR)"inference.library", INF_E4_VERSION);
        CHECK(inference);
        RemLibrary(inference);
        CHECK(inference->lib_Flags & LIBF_DELEXP);
        CloseLibrary(inference);
        CHECK(D3ProbeClose(probe) == INF_OK && !listed((CONST_STRPTR)"inference.library"));
        CHECK(D3ProbeOpen(&probe) == INF_OK && D3ProbeClose(probe) == INF_OK);
        puts("PASS library-to-library load, discovery refusal, foreign task refusal, join, expunge and reopen");
    }
    RemLibrary(D3ProbeBase);
    CloseLibrary(D3ProbeBase);
    CHECK(!listed((CONST_STRPTR)"d3probe.library"));
    RemLibrary(AgentsBase);
    CloseLibrary(AgentsBase);
    CHECK(!listed((CONST_STRPTR)"agents.library"));
    puts("D3 COMPLETE");
    return 0;
}
