#ifndef AGENT_PRIVATE_H
#define AGENT_PRIVATE_H

#include <libraries/agents.h>
#include <proto/exec.h>

/* Successful D1 construction stores zero. D2 uses the existing
 * private copy of this reserved field to tag its extended allocation.
 */
#define AGENT_DEFERRED 1

struct Agent {
    struct AgentConfig config;
    struct Task *owner;
    BOOL stopped;
    BOOL achieved;
    BOOL busy;
};

static inline LONG agent_entry(const struct Agent *agent)
{
    if (!agent)
        return AGENT_INVALID;
    if (agent->owner != FindTask(NULL))
        return AGENT_WRONG_TASK;
    return agent->busy ? AGENT_BUSY : AGENT_OK;
}

static inline BOOL agent_config_valid(const struct AgentConfig *config)
{
    return config &&
        (config->objective == AGENT_ACHIEVEMENT || config->objective == AGENT_MAINTENANCE) &&
        config->decide && config->capability && config->validate && config->authorize;
}

static inline LONG agent_action(struct Agent *agent, const struct AgentObservation *observation,
                                struct AgentAction *action)
{
    const struct AgentConfig *config = &agent->config;
    switch (config->decide(config->strategy_context, observation, action)) {
    case AGENT_SATISFIED:
        agent->achieved = config->objective == AGENT_ACHIEVEMENT;
        return agent->achieved ? AGENT_ACHIEVED : AGENT_IDLE;
    case AGENT_NO_ACTION:
        return AGENT_IDLE;
    case AGENT_PROPOSE:
        if (action->capability != config->capability ||
            !config->validate(config->capability_context, action))
            return AGENT_INVALID;
        return config->authorize(config->capability_context, action) ? AGENT_OK : AGENT_DENIED;
    default:
        return AGENT_INVALID;
    }
}

#endif
