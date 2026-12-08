#include <exec/memory.h>
#include <libraries/agents.h>
#include <proto/exec.h>

struct Agent {
    struct AgentConfig config;
    struct Task *owner;
    BOOL stopped;
    BOOL achieved;
    BOOL busy;
};

static struct Agent *allocate_agent(ULONG flags)
{
#ifdef AGENTS_TEST_ALLOCATOR
    if (flags == 1)
        return NULL;
#else
    (void)flags;
#endif
    return AllocVec(sizeof(struct Agent), MEMF_ANY);
}

LONG AgentCreate(const struct AgentConfig *config, struct Agent **result)
{
    if (!result)
        return AGENT_INVALID;

    *result = NULL;
    if (!config ||
        (config->objective != AGENT_ACHIEVEMENT && config->objective != AGENT_MAINTENANCE) ||
        !config->decide || !config->capability ||
        !config->validate || !config->authorize || !config->invoke)
        return AGENT_INVALID;

#ifdef AGENTS_TEST_ALLOCATOR
    if (config->flags > 1)
#else
    if (config->flags)
#endif
        return AGENT_INVALID;

    struct Agent *agent = allocate_agent(config->flags);
    if (!agent)
        return AGENT_NO_MEMORY;

    *agent = (struct Agent){ .config = *config, .owner = FindTask(NULL) };
    *result = agent;
    return AGENT_OK;
}

static LONG check_entry(const struct Agent *agent)
{
    if (!agent)
        return AGENT_INVALID;
    if (agent->owner != FindTask(NULL))
        return AGENT_WRONG_TASK;
    if (agent->busy)
        return AGENT_BUSY;
    return AGENT_OK;
}

static LONG dispatch(const struct AgentConfig *config, const struct AgentAction *action)
{
    APTR context = config->capability_context;
    if (action->capability != config->capability || !config->validate(context, action))
        return AGENT_INVALID;
    if (!config->authorize(context, action))
        return AGENT_DENIED;

    switch (config->invoke(context, action)) {
    case AGENT_EFFECT_APPLIED:
        return AGENT_APPLIED;
    case AGENT_EFFECT_ABSENT:
        return AGENT_FAILED_NO_EFFECT;
    default:
        return AGENT_FAILED_UNKNOWN_EFFECT;
    }
}

LONG AgentStep(struct Agent *agent, const struct AgentObservation *observation)
{
    LONG result = check_entry(agent);
    if (result != AGENT_OK)
        return result;
    if (agent->stopped)
        return AGENT_STOPPED;
    if (agent->achieved)
        return AGENT_ACHIEVED;
    if (!observation)
        return AGENT_INVALID;

    agent->busy = TRUE;
    const struct AgentConfig *config = &agent->config;
    struct AgentAction action = {0};
    switch (config->decide(config->strategy_context, observation, &action)) {
    case AGENT_SATISFIED:
        agent->achieved = config->objective == AGENT_ACHIEVEMENT;
        result = agent->achieved ? AGENT_ACHIEVED : AGENT_IDLE;
        break;
    case AGENT_NO_ACTION:
        result = AGENT_IDLE;
        break;
    case AGENT_PROPOSE:
        result = dispatch(config, &action);
        break;
    default:
        result = AGENT_INVALID;
        break;
    }
    agent->busy = FALSE;
    return result;
}

LONG AgentStop(struct Agent *agent)
{
    LONG result = check_entry(agent);
    if (result == AGENT_OK)
        agent->stopped = TRUE;
    return result;
}

LONG AgentDestroy(struct Agent *agent)
{
    LONG result = check_entry(agent);
    if (result == AGENT_OK)
        FreeVec(agent);
    return result;
}
