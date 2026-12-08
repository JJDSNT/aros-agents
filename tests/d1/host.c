/* Targeted checks of the production C core with host allocator stubs. */
#include <assert.h>
#include <stdlib.h>
#include "direct.h"
#include <proto/exec.h>

struct Task { int unused; };
static struct Task owner;
static BOOL fail_allocate;
static unsigned live;
static unsigned calls;

struct Task *FindTask(const char *name)
{
    assert(!name);
    return &owner;
}

APTR AllocVec(size_t bytes, ULONG flags)
{
    (void)flags;
    if (fail_allocate)
        return NULL;
    APTR result = malloc(bytes);
    assert(result);
    live++;
    return result;
}

void FreeVec(APTR allocation)
{
    assert(allocation && live);
    live--;
    free(allocation);
}

static enum AgentDecision decide(APTR context, const struct AgentObservation *obs,
                                 struct AgentAction *action)
{
    (void)context;
    if (!obs->kind)
        return AGENT_SATISFIED;
    *action = (struct AgentAction){ obs->kind, obs->value };
    return AGENT_PROPOSE;
}

static BOOL allow(APTR context, const struct AgentAction *action)
{
    (void)context;
    return action->argument == 1;
}

static enum AgentEffect invoke(APTR context, const struct AgentAction *action)
{
    (void)context;
    (void)action;
    calls++;
    return AGENT_EFFECT_APPLIED;
}

int main(void)
{
    struct AgentConfig config = {
        .objective = AGENT_MAINTENANCE, .decide = decide, .capability = 1,
        .validate = allow, .authorize = allow, .invoke = invoke
    };
    struct Agent *agent = (struct Agent *)&config;
    fail_allocate = TRUE;
    assert(AgentCreate(&config, &agent) == AGENT_NO_MEMORY && !agent && !live);
    fail_allocate = FALSE;
    assert(AgentCreate(&config, &agent) == AGENT_OK && live == 1);
    config.capability = 2;
    const struct AgentObservation satisfied = {0, 0};
    const struct AgentObservation unknown = {2, 1};
    const struct AgentObservation permitted = {1, 1};
    assert(AgentStep(agent, &satisfied) == AGENT_IDLE && !calls);
    assert(AgentStep(agent, &unknown) == AGENT_INVALID && !calls);
    assert(AgentStep(agent, &permitted) == AGENT_APPLIED && calls == 1);
    assert(AgentDestroy(agent) == AGENT_OK && !live);
    config.objective = AGENT_ACHIEVEMENT;
    config.capability = 1;
    assert(AgentCreate(&config, &agent) == AGENT_OK && live == 1);
    assert(AgentStep(agent, &satisfied) == AGENT_ACHIEVED);
    assert(AgentStep(agent, &permitted) == AGENT_ACHIEVED && calls == 1);
    assert(AgentDestroy(agent) == AGENT_OK && !live);
    return 0;
}
