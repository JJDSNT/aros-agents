/* Optional consumer-side D2 provider. The owner pumps; MCP owns progress. */
#define MCP_VIA_LIB
#include "mcplib_priv.h"
#include "agent_mcp.h"
#include <exec/memory.h>
#include <proto/agents.h>
#include <proto/exec.h>

extern struct Library *AgentsBase;

struct AgentMcp {
    struct Library *base;
    struct Task *owner;
    struct AgentAsync *context;
    struct MsgPort *port;
    APTR client;
    struct AgentPacket *work;
    uint64_t id;
    AgentMcpRoute route;
    AgentMcpResult result;
    APTR user;
    BYTE wake;
    BOOL busy, unbound;
};

static BOOL owned(struct AgentMcp *a)
{
    return a && a->owner == FindTask(NULL);
}

struct AgentMcp *AgentMcpOpen(struct AgentAsync *context, const struct TagItem *peer,
                              AgentMcpRoute route, AgentMcpResult result, APTR user)
{
    struct AgentMcp *a;
    struct Library *McpLibBase;
    struct TagItem tags[] = {{ MCPA_AsyncWake, 0 }, { TAG_MORE, (IPTR)peer }};
    if (!context || !peer || !route || !result) return NULL;
    a = AllocVec(sizeof *a, MEMF_ANY | MEMF_CLEAR);
    if (!a) return NULL;
    a->owner = FindTask(NULL);
    a->context = context;
    a->route = route;
    a->result = result;
    a->user = user;
    a->wake = -1;
    McpLibBase = a->base = OpenLibrary((CONST_STRPTR)"mcp.library", 0);
    if (!McpLibBase || McpQuery(McpLibBase, MCPQ_REVISION) < 7) goto fail;
    a->port = CreateMsgPort();
    a->wake = AllocSignal(-1);
    if (!a->port || a->wake < 0) goto fail;
    if (AgentAsyncBind(context, a->port, 1) != AGENT_OK) goto fail;
    tags[0].ti_Data = 1UL << a->wake;
    a->client = McpAsyncCreate(tags);
    if (a->client) return a;
    AgentAsyncBind(context, a->port, 0);
fail:
    if (a->wake >= 0) FreeSignal(a->wake);
    if (a->port) DeleteMsgPort(a->port);
    if (a->base) CloseLibrary(a->base);
    FreeVec(a);
    return NULL;
}

struct MsgPort *AgentMcpPort(struct AgentMcp *a)
{
    return owned(a) && !a->unbound ? a->port : NULL;
}

ULONG AgentMcpSignal(struct AgentMcp *a)
{
    return owned(a) ? (1UL << a->wake) | (1UL << a->port->mp_SigBit) : 0;
}

static void respond(struct AgentMcp *a, enum AgentEffect effect, LONG value)
{
    struct AgentPacket *work = a->work;
    a->work = NULL;
    a->id = 0;
    work->effect = effect;
    work->value = value;
    ReplyMsg(&work->message);
}

LONG AgentMcpPump(struct AgentMcp *a)
{
    struct Library *McpLibBase;
    struct Message *msg;
    BOOL cancel = FALSE;
    struct McpAsyncResult result;
    if (!owned(a)) return AGENT_WRONG_TASK;
    if (a->busy) return AGENT_BUSY;
    a->busy = TRUE;
    McpLibBase = a->base;

    /* One D2 credit permits at most one work packet and its cancel. */
    while ((msg = GetMsg(a->port))) {
        struct AgentPacket *packet = (struct AgentPacket *)msg;
        if (packet->kind == AGENT_WORK) {
            a->work = packet;
        } else {
            if (a->work && packet->id == a->work->id &&
                msg->mn_ReplyPort == a->work->message.mn_ReplyPort)
                cancel = TRUE;
            ReplyMsg(msg);
        }
    }
    if (a->work && cancel) {
        if (a->id) McpAsyncCancel(a->client, &a->id);
        else respond(a, AGENT_EFFECT_ABSENT, 0);
    }
    if (a->work && !a->id) {
        struct McpAsyncRequest request = {0};
        if (!a->route(a->user, &a->work->action, &request) ||
            McpAsyncSubmit(a->client, &request, &a->id) != MCPR_OK)
            respond(a, AGENT_EFFECT_ABSENT, 0);
    }
    if (a->work && a->id && McpAsyncTake(a->client, &result)) {
        LONG value = 0;
        enum AgentEffect effect = AGENT_EFFECT_UNKNOWN;
        if (result.id == a->id) {
            if (result.effect == MCPF_NONE) effect = AGENT_EFFECT_ABSENT;
            else if (result.outcome == MCPR_OK)
                effect = a->result(a->user, &result, &value);
        }
        McpAsyncRelease(a->client, &result.id);
        respond(a, effect, value);
    }
    a->busy = FALSE;
    return AgentAsyncPump(a->context, 4);
}

LONG AgentMcpClose(struct AgentMcp *a)
{
    struct Library *McpLibBase;
    LONG status;
    if (!owned(a)) return AGENT_WRONG_TASK;
    if (a->busy || a->work) return AGENT_BUSY;
    if (!a->unbound) {
        status = AgentAsyncBind(a->context, a->port, 0);
        if (status != AGENT_OK) return status;
        a->unbound = TRUE;
    }
    McpLibBase = a->base;
    if (McpAsyncClose(a->client) != 1) return AGENT_BUSY;
    FreeSignal(a->wake);
    DeleteMsgPort(a->port);
    CloseLibrary(a->base);
    FreeVec(a);
    return AGENT_OK;
}
