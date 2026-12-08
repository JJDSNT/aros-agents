#define MCP_VIA_LIB
#include "mcplib_priv.h"
#include "agent_mcp.h"

static enum AgentDecision mcp_proposal(APTR data, const struct AgentObservation *obs,
                                       struct AgentAction *action)
{
    (void)data;
    *action = (struct AgentAction){ 1, obs->value };
    return AGENT_PROPOSE;
}

static BOOL mcp_validate(APTR data, const struct AgentAction *action)
{
    (void)data;
    return action->argument == 1 || action->argument == 2;
}

static BOOL mcp_allow(APTR data, const struct AgentAction *action)
{
    (void)action;
    return *(BOOL *)data;
}

static BOOL mcp_route(APTR data, const struct AgentAction *action, struct McpAsyncRequest *req)
{
    (void)data;
    if (action->capability != 1) return FALSE;
    if (action->argument == 1)
        *req = (struct McpAsyncRequest){ "tools/call", "list_volumes", "{}", 0 };
    else if (action->argument == 2)
        *req = (struct McpAsyncRequest){ "tools/call", "test_sleep", "{\"ms\":5000}", 0 };
    else return FALSE;
    return TRUE;
}

static enum AgentEffect mcp_result(APTR data, const struct McpAsyncResult *result, LONG *value)
{
    (void)data;
    /* A read-only fixture interprets a known typed response. */
    if (result->text && strstr(result->text, "\"volumes\"")) {
        *value = 1;
        return AGENT_EFFECT_APPLIED;
    }
    return AGENT_EFFECT_UNKNOWN;
}

static int d4_roundtrip(LONG interpreted)
{
    struct AgentAsync *ctx;
    struct AgentAsyncLimits limits = {1, 1, 1, 0, 0, 0};
    struct TagItem peer[] = {
        {MCPC_Port, 8767}, {MCPC_Era, MCPC_ERA_MODERN}, {MCPC_TimeoutMs, 8000},
        {MCPC_Request, 2048}, {MCPC_Answer, 8192}, {MCPC_List, 8192},
        {MCPC_Nodes, 256}, {MCPC_ListNodes, 256}, {TAG_DONE, 0}
    };
    BOOL permitted = FALSE;
    const struct AgentConfig cfg = {.objective = AGENT_MAINTENANCE, .capability = 1,
        .decide = mcp_proposal, .validate = mcp_validate, .authorize = mcp_allow,
        .capability_context = &permitted};
    struct Agent *agent;
    struct AgentObservation observation = {1, interpreted};
    struct AgentAsyncResult result;
    ULONG id = 0;
    CHECK(interpreted == 1);
    CHECK(AgentAsyncOpen(&limits, &ctx) == AGENT_OK);
    struct AgentMcp *adapter = AgentMcpOpen(ctx, peer, mcp_route, mcp_result, NULL);
    CHECK(adapter && AgentMcpSignal(adapter));
    CHECK(AgentAsyncCreate(ctx, AgentMcpPort(adapter), &cfg, 1, &agent) == AGENT_OK);
    CHECK(AgentAsyncSubmit(agent, &observation, &id) == AGENT_DENIED && !id);
    permitted = TRUE;
    CHECK(AgentAsyncSubmit(agent, &observation, &id) == AGENT_PENDING);
    for (;;) {
        CHECK(AgentMcpPump(adapter) == AGENT_OK);
        CHECK(AgentAsyncInspect(ctx, id, &result) == AGENT_OK);
        if (result.quiescent) break;
        Wait(AgentMcpSignal(adapter) | AgentAsyncSignal(ctx));
    }
    CHECK(result.outcome == AGENT_APPLIED && result.value == 1);
    CHECK(AgentAsyncRelease(ctx, id) == AGENT_OK);
    observation.value = 2;
    CHECK(AgentAsyncSubmit(agent, &observation, &id) == AGENT_PENDING);
    CHECK(AgentMcpPump(adapter) == AGENT_OK);
    Delay(25);
    CHECK(AgentAsyncCancel(ctx, id) == AGENT_OK);
    CHECK(AgentAsyncInspect(ctx, id, &result) == AGENT_OK &&
          result.outcome == AGENT_CANCELLED && !result.quiescent);
    CHECK(AgentMcpClose(adapter) == AGENT_BUSY);
    for (;;) {
        CHECK(AgentMcpPump(adapter) == AGENT_OK);
        CHECK(AgentAsyncInspect(ctx, id, &result) == AGENT_OK);
        if (result.quiescent) break;
        Wait(AgentMcpSignal(adapter) | AgentAsyncSignal(ctx));
    }
    CHECK(result.outcome == AGENT_CANCELLED && result.effect == AGENT_EFFECT_UNKNOWN);
    CHECK(AgentAsyncRelease(ctx, id) == AGENT_OK);
    CHECK(AgentAsyncEnd(agent, TRUE) == AGENT_OK);
    for (;;) {
        LONG rc = AgentMcpClose(adapter);
        if (rc == AGENT_OK) break;
        CHECK(rc == AGENT_BUSY);
        Wait(AgentMcpSignal(adapter));
    }
    CHECK(AgentAsyncClose(ctx) == AGENT_OK);
    puts("PASS D3 result, D2 authority, outbound MCP tool and post-send cancellation");
    return 0;
}
