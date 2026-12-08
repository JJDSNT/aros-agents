#include <exec/memory.h>
#include "agent_private.h"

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
    if (!agent_config_valid(config) || !config->invoke)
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

static LONG dispatch(const struct AgentConfig *config, const struct AgentAction *action)
{
    switch (config->invoke(config->capability_context, action)) {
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
    LONG result = agent_entry(agent);
    if (result != AGENT_OK)
        return result;
    if (agent->stopped)
        return AGENT_STOPPED;
    if (agent->achieved)
        return AGENT_ACHIEVED;
    if (!observation || agent->config.flags == AGENT_DEFERRED)
        return AGENT_INVALID;

    agent->busy = TRUE;
    struct AgentAction action = {0};
    result = agent_action(agent, observation, &action);
    if (result == AGENT_OK)
        result = dispatch(&agent->config, &action);
    agent->busy = FALSE;
    return result;
}

LONG AgentStop(struct Agent *agent)
{
    LONG result = agent_entry(agent);
    if (result != AGENT_OK)
        return result;
    if (agent->config.flags == AGENT_DEFERRED)
        return AGENT_INVALID;
    agent->stopped = TRUE;
    return AGENT_OK;
}

LONG AgentDestroy(struct Agent *agent)
{
    LONG result = agent_entry(agent);
    if (result != AGENT_OK)
        return result;
    if (agent->config.flags == AGENT_DEFERRED)
        return AGENT_BUSY;
    FreeVec(agent);
    return AGENT_OK;
}
