#ifndef LIBRARIES_AGENTS_H
#define LIBRARIES_AGENTS_H

#include <exec/types.h>

struct Agent;

enum AgentResult {
    AGENT_OK = 0,
    AGENT_IDLE,
    AGENT_ACHIEVED,
    AGENT_APPLIED,
    AGENT_DENIED,
    AGENT_INVALID,
    AGENT_BUSY,
    AGENT_STOPPED,
    AGENT_FAILED_NO_EFFECT,
    AGENT_FAILED_UNKNOWN_EFFECT,
    AGENT_WRONG_TASK,
    AGENT_NO_MEMORY
};

enum AgentObjective {
    AGENT_ACHIEVEMENT = 1,
    AGENT_MAINTENANCE
};

enum AgentDecision {
    AGENT_SATISFIED = 1,
    AGENT_NO_ACTION,
    AGENT_PROPOSE,
    AGENT_BAD_OBSERVATION
};

enum AgentEffect {
    AGENT_EFFECT_APPLIED = 1,
    AGENT_EFFECT_ABSENT,
    AGENT_EFFECT_UNKNOWN
};

struct AgentObservation {
    ULONG kind;
    LONG value;
};

struct AgentAction {
    ULONG capability;
    LONG argument;
};

/* Callbacks run synchronously on the owner task. They must return and
 * must not retain pointers to the observation or proposed action.
 */
struct AgentConfig {
    enum AgentObjective objective;
    enum AgentDecision (*decide)(APTR context, const struct AgentObservation *observation,
                                struct AgentAction *proposal);
    APTR strategy_context;
    ULONG capability;
    BOOL (*validate)(APTR context, const struct AgentAction *action);
    BOOL (*authorize)(APTR context, const struct AgentAction *action);
    enum AgentEffect (*invoke)(APTR context, const struct AgentAction *action);
    APTR capability_context;
    ULONG flags; /* Must be zero for ordinary clients. */
};

/* Keep the library open and callback contexts alive until destroy.
 * A private live handle belongs to its creating task. Calls on a
 * destroyed handle and concurrent destruction are outside the contract.
 */

#endif
