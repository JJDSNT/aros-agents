#ifndef D1_DIRECT_H
#define D1_DIRECT_H

#include <libraries/agents.h>

LONG AgentCreate(const struct AgentConfig *config, struct Agent **result);
LONG AgentStep(struct Agent *agent, const struct AgentObservation *observation);
LONG AgentStop(struct Agent *agent);
LONG AgentDestroy(struct Agent *agent);

#endif
