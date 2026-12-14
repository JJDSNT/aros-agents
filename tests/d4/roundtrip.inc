#define MCP_VIA_LIB
#include "mcplib_priv.h"
#include <libraries/agents_mcp.h>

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

static BOOL mcp_ingress(APTR data, const void *message, struct AgentObservation *obs)
{
    const mcp_pcall *loan = message;
    (void)data;
    if (!strcmp(loan->tool->name, "composed_read")) *obs = (struct AgentObservation){1, 1};
    else if (!strcmp(loan->tool->name, "composed_sleep")) *obs = (struct AgentObservation){1, 2};
    else return FALSE;
    return TRUE;
}

static int d4_composed_cancel(struct AgentAsync *ctx, struct AgentMcp *adapter, struct Agent *agent)
{
    struct Library *McpLibBase = OpenLibrary((CONST_STRPTR)"mcp.library", 0);
    BYTE bit = AllocSignal(-1);
    CHECK(McpLibBase && bit >= 0);
    ULONG mask = 1UL << bit;
    static mcp_node nodes[2][8];
    static mcp_tool tools[] = {
        {"composed_sleep", NULL, "Read-only wait", "{\"type\":\"object\"}", nodes[0], 8, 1, 1, NULL, NULL, {0}},
        {"composed_read", NULL, "Read volumes", "{\"type\":\"object\"}", nodes[1], 8, 1, 1, NULL, NULL, {0}}
    };
    struct TagItem ep_tags[] = {
        {MCPA_Port, 8766}, {MCPA_Small, TRUE}, {MCPA_Sessions, 1},
        {MCPA_SessionCalls, 1}, {MCPA_CallBytes, 512}, {TAG_DONE, 0}
    };
    struct TagItem session_tags[] = {
        {MCPS_Name, (IPTR)"agents-d4"},
        {MCPS_Tools, (IPTR)tools}, {MCPS_ToolCount, 2}, {TAG_DONE, 0}
    };
    struct TagItem caller_tags[] = {
        {MCPA_AsyncWake, mask}, {MCPC_Port, 8766}, {MCPC_Era, MCPC_ERA_MODERN},
        {MCPC_TimeoutMs, 8000}, {MCPC_Request, 2048}, {MCPC_Answer, 8192},
        {MCPC_List, 8192}, {MCPC_Nodes, 256}, {MCPC_ListNodes, 256}, {TAG_DONE, 0}
    };
    APTR endpoint = McpEpCreate(ep_tags);
    CHECK(endpoint && !McpEpStart(endpoint));
    struct AgentMcpInbound config = {
        .session = McpEpSessionOpen(endpoint, session_tags), .agent = agent, .ingress = mcp_ingress
    };
    CHECK(config.session && McpEpSessionGen(config.session, &config.generation));
    CHECK(AgentMcpServe(adapter, &config) == AGENT_OK);
    APTR caller = McpAsyncCreate(caller_tags);
    CHECK(caller);
    const struct McpAsyncRequest request = { "tools/call", "composed_sleep", "{}", 0 };
    uint64_t id = 0;
    struct AgentAsyncStats accounting;
    ULONG all = mask | AgentMcpSignal(adapter) | AgentAsyncSignal(ctx);
    const struct McpAsyncRequest read = { "tools/call", "composed_read", "{}", 0 };
    CHECK(McpAsyncSubmit(caller, &read, &id) == MCPR_OK);
    struct McpAsyncResult read_result;
    for (;;) {
        CHECK(AgentMcpPump(adapter) == AGENT_OK);
        if (McpAsyncTake(caller, &read_result)) break;
        Wait(all);
    }
    CHECK(read_result.id == id && read_result.outcome == MCPR_OK && read_result.text &&
          strstr(read_result.text, "\"structuredContent\":1"));
    CHECK(McpAsyncRelease(caller, &id));
    CHECK(McpAsyncSubmit(caller, &request, &id) == MCPR_OK);
    do {
        CHECK(AgentMcpPump(adapter) == AGENT_OK);
        CHECK(AgentAsyncAccounting(ctx, &accounting) == AGENT_OK);
        if (!accounting.charged) Wait(all);
    } while (!accounting.charged);
    CHECK(AgentMcpServe(adapter, NULL) == AGENT_BUSY);
    Delay(25);
    CHECK(McpAsyncCancel(caller, &id));
    BOOL taken = FALSE;
    do {
        CHECK(AgentMcpPump(adapter) == AGENT_OK);
        CHECK(AgentAsyncAccounting(ctx, &accounting) == AGENT_OK);
        struct McpAsyncResult result;
        if (!taken && McpAsyncTake(caller, &result)) {
            CHECK(result.id == id && result.outcome == MCPR_CANCELLED && result.effect == MCPF_UNKNOWN);
            CHECK(McpAsyncRelease(caller, &id));
            taken = TRUE;
        }
        if (!taken || accounting.charged) Wait(all);
    } while (!taken || accounting.charged);
    CHECK(AgentMcpServe(adapter, NULL) == AGENT_OK);
    while (McpAsyncClose(caller) != 1) Wait(mask);
    CHECK(McpProvClose(config.session, &config.generation));
    McpEpStop(endpoint);
    CHECK(McpEpDispose(endpoint));
    FreeSignal(bit);
    CloseLibrary(McpLibBase);
    puts("PASS inbound MCP cancel propagated to the sent child with both loans drained");
    return 0;
}

static int d4_roundtrip(LONG interpreted)
{
    struct AgentAsync *ctx;
    struct AgentAsyncLimits limits = {1, 1, 1, 0, 0, 0, 0};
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
    CHECK(!d4_composed_cancel(ctx, adapter, agent));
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
