#ifndef AGENT_MCP_H
#define AGENT_MCP_H

#include <libraries/agents_async.h>
#include <utility/tagitem.h>

struct AgentMcp;
struct McpAsyncRequest;
struct McpAsyncResult;

/* The incoming AgentAction passed D2 admission. Route must enforce the
 * explicit MCP allowlist. Return zero to refuse without dispatch. */
typedef BOOL (*AgentMcpRoute)(APTR, const struct AgentAction *, struct McpAsyncRequest *);
/* Called for a quiescent MCP result. A successful RPC alone says nothing
 * about an application effect. Answer bytes are borrowed during this call. */
typedef enum AgentEffect (*AgentMcpResult)(APTR, const struct McpAsyncResult *, LONG *);

struct AgentMcp *AgentMcpOpen(struct AgentAsync *, const struct TagItem *,
                              AgentMcpRoute, AgentMcpResult, APTR);
struct MsgPort *AgentMcpPort(struct AgentMcp *);
ULONG AgentMcpSignal(struct AgentMcp *);
LONG AgentMcpPump(struct AgentMcp *);
/* Stop/end the attached agent first. Keep driving the pump while busy. */
LONG AgentMcpClose(struct AgentMcp *);

#endif
