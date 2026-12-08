/* Optional consumer-side D2 provider. The owner pumps; MCP owns progress. */
#define MCP_VIA_LIB
#include "mcplib_priv.h"
#include <libraries/agents_mcp.h>
#include <exec/memory.h>
#include <proto/exec.h>

LONG AgentAsyncBind(struct AgentAsync *, struct MsgPort *, ULONG);
LONG AgentAsyncSubmit(struct Agent *, const struct AgentObservation *, ULONG *);
LONG AgentAsyncCancel(struct AgentAsync *, ULONG);
LONG AgentAsyncInspect(struct AgentAsync *, ULONG, struct AgentAsyncResult *);
LONG AgentAsyncRelease(struct AgentAsync *, ULONG);
LONG AgentAsyncPump(struct AgentAsync *, ULONG);
LONG agent_async_mcp_pin(struct Agent *, struct AgentAsync *, struct MsgPort *, BOOL);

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
    struct AgentMcpInbound inbound;
    mcp_pcall *loan;
    ULONG inbound_id;
    BOOL inbound_cancelled;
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

LONG AgentMcpServe(struct AgentMcp *a, const struct AgentMcpInbound *cfg)
{
    struct Library *McpLibBase;
    LONG status;
    if (!owned(a)) return AGENT_WRONG_TASK;
    if (a->busy || a->loan || a->unbound) return AGENT_BUSY;
    McpLibBase = a->base;
    if (!cfg || !cfg->session) {
        if (!a->inbound.session) return AGENT_OK;
        if (!McpProvSetWake(a->inbound.session, &a->inbound.generation, NULL, 0))
            return AGENT_BUSY;
        status = agent_async_mcp_pin(a->inbound.agent, a->context, a->port, FALSE);
        if (status == AGENT_OK) a->inbound = (struct AgentMcpInbound){0};
        return status;
    }
    if (!cfg->agent || !cfg->generation || !cfg->ingress) return AGENT_INVALID;
    if (a->inbound.session) return AGENT_BUSY;
    status = agent_async_mcp_pin(cfg->agent, a->context, a->port, TRUE);
    if (status != AGENT_OK) return status;
    if (!McpProvSetWake(cfg->session, &cfg->generation, a->owner, 1UL << a->wake)) {
        agent_async_mcp_pin(cfg->agent, a->context, a->port, FALSE);
        return AGENT_INVALID;
    }
    a->inbound = *cfg;
    Signal(a->owner, 1UL << a->wake);
    return AGENT_OK;
}

/* Successful inbound calls return the member's typed scalar as a JSON value. */
static void return_loan(struct AgentMcp *a, const struct AgentAsyncResult *result)
{
    struct Library *McpLibBase = a->base;
    mcp_pcall *loan = a->loan;
    const char *text = "agent request did not complete";
    char scalar[12];
    BOOL failed = !result || result->outcome != AGENT_APPLIED || a->inbound_cancelled;
    ULONG n = 0;
    if (!failed) {
        ULONG magnitude = (ULONG)result->value;
        char *end = scalar + sizeof scalar;
        *--end = 0;
        if (result->value < 0) magnitude = 0UL - magnitude;
        do {
            *--end = (char)('0' + magnitude % 10);
            magnitude /= 10;
        } while (magnitude);
        if (result->value < 0) *--end = '-';
        text = end;
    }
    while (n < loan->cap && text[n]) {
        loan->buf[n] = text[n];
        n++;
    }
    a->loan = NULL;
    a->inbound_id = 0;
    a->inbound_cancelled = FALSE;
    McpProvAnswer(loan, &loan->serial, n, failed || text[n] != 0);
    /* A wake is coalesced. Check the next loan on the next owner turn. */
    Signal(a->owner, 1UL << a->wake);
}

static void inbound_begin(struct AgentMcp *a)
{
    struct Library *McpLibBase = a->base;
    if (!a->inbound.session) return;
    if (!a->loan) {
        struct AgentObservation observation = {0};
        a->loan = McpProvTake(a->inbound.session, &a->inbound.generation);
        if (a->loan && (!a->inbound.ingress(a->user, a->loan, &observation) ||
            AgentAsyncSubmit(a->inbound.agent, &observation, &a->inbound_id) != AGENT_PENDING))
            return_loan(a, NULL);
    }
    if (a->loan && !a->inbound_cancelled && !McpProvWanted(a->loan, &a->loan->serial)) {
        AgentAsyncCancel(a->context, a->inbound_id);
        a->inbound_cancelled = TRUE;
    }
}

static void inbound_finish(struct AgentMcp *a)
{
    struct AgentAsyncResult result;
    if (a->loan && AgentAsyncInspect(a->context, a->inbound_id, &result) == AGENT_OK &&
        result.quiescent) {
        AgentAsyncRelease(a->context, a->inbound_id);
        return_loan(a, &result);
    }
}

LONG AgentMcpPump(struct AgentMcp *a)
{
    struct Library *McpLibBase;
    struct Message *msg;
    BOOL cancel = FALSE;
    LONG status;
    struct McpAsyncResult result;
    if (!owned(a)) return AGENT_WRONG_TASK;
    if (a->busy) return AGENT_BUSY;
    a->busy = TRUE;
    McpLibBase = a->base;

    inbound_begin(a);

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
    status = AgentAsyncPump(a->context, 4);
    inbound_finish(a);
    a->busy = FALSE;
    return status;
}

LONG AgentMcpClose(struct AgentMcp *a)
{
    struct Library *McpLibBase;
    LONG status;
    if (!owned(a)) return AGENT_WRONG_TASK;
    if (a->busy || a->work || a->inbound.session) return AGENT_BUSY;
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
