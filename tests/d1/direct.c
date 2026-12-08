#include "direct.h"
#include <exec/memory.h>
#include <proto/exec.h>

/* Application-owned baseline for the fixtures in client.c. The app
 * owns its goal state, guarded callback sequence and Exec allocation.
 */
struct Agent {
    struct AgentConfig bindings;
    struct Task *creator;
    BOOL closed;
    BOOL complete;
    BOOL driving;
};

LONG AgentCreate(const struct AgentConfig *config, struct Agent **result)
{
    if (!result)
        return AGENT_INVALID;
    *result = NULL;
    if (!config || config->flags || !config->capability || !config->decide ||
        !config->validate || !config->authorize || !config->invoke ||
        (config->objective != AGENT_ACHIEVEMENT && config->objective != AGENT_MAINTENANCE))
        return AGENT_INVALID;

    struct Agent *state = AllocVec(sizeof(*state), MEMF_ANY);
    if (!state)
        return AGENT_NO_MEMORY;
    *state = (struct Agent){ .bindings = *config, .creator = FindTask(NULL) };
    *result = state;
    return AGENT_OK;
}

static LONG available(const struct Agent *state)
{
    if (!state)
        return AGENT_INVALID;
    if (FindTask(NULL) != state->creator)
        return AGENT_WRONG_TASK;
    return state->driving ? AGENT_BUSY : AGENT_OK;
}

LONG AgentStep(struct Agent *state, const struct AgentObservation *observation)
{
    LONG outcome = available(state);
    if (outcome != AGENT_OK)
        return outcome;
    if (state->closed)
        return AGENT_STOPPED;
    if (state->complete)
        return AGENT_ACHIEVED;
    if (!observation)
        return AGENT_INVALID;

    struct AgentAction action = {0};
    struct AgentConfig *app = &state->bindings;
    APTR effect = app->capability_context;
    state->driving = TRUE;
    enum AgentDecision decision = app->decide(app->strategy_context, observation, &action);
    if (decision == AGENT_SATISFIED || decision == AGENT_NO_ACTION) {
        state->complete = decision == AGENT_SATISFIED && app->objective == AGENT_ACHIEVEMENT;
        outcome = state->complete ? AGENT_ACHIEVED : AGENT_IDLE;
    } else if (decision != AGENT_PROPOSE || action.capability != app->capability ||
               !app->validate(effect, &action)) {
        outcome = AGENT_INVALID;
    } else if (!app->authorize(effect, &action)) {
        outcome = AGENT_DENIED;
    } else {
        enum AgentEffect executed = app->invoke(effect, &action);
        outcome = executed == AGENT_EFFECT_APPLIED ? AGENT_APPLIED :
            executed == AGENT_EFFECT_ABSENT ? AGENT_FAILED_NO_EFFECT : AGENT_FAILED_UNKNOWN_EFFECT;
    }
    state->driving = FALSE;
    return outcome;
}

LONG AgentStop(struct Agent *state)
{
    LONG outcome = available(state);
    if (outcome != AGENT_OK)
        return outcome;
    state->closed = TRUE;
    return AGENT_OK;
}

LONG AgentDestroy(struct Agent *state)
{
    LONG outcome = available(state);
    if (outcome != AGENT_OK)
        return outcome;
    FreeVec(state);
    return AGENT_OK;
}
