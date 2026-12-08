#ifndef COGNITIVE_PRIVATE_H
#define COGNITIVE_PRIVATE_H

#include <libraries/agents_cognitive.h>

LONG agent_async_attach_cognition(struct AgentAsync *context, struct AgentCognitive *cognition);
LONG agent_async_cognition_access(struct AgentAsync *context);
LONG agent_cognitive_pump(struct AgentCognitive *cognition);
ULONG agent_cognitive_signal(const struct AgentCognitive *cognition);

#endif
