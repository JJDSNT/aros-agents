/* Read-only hosted D4 interoperability probe. The owner holds inbound
 * MCP loans and D2 work packets. The MCP library owns outbound progress.
 * Adapted from aros-mcp tests/aros/asynctest.c at b8e30b7. */
#define MCP_VIA_LIB
#include "mcplib_priv.h"
#include <devices/timer.h>
#include <exec/execbase.h>
#include <exec/memory.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/timer.h>
#include <stdio.h>
#include <string.h>

struct Library *McpLibBase;
struct Device *TimerBase;
static int failures;
static ULONG wake;

#define CHECK(test) do { \
    int passed = !!(test); \
    printf("%s %s\n", passed ? "ok" : "FAIL", #test); \
    if (!passed) failures++; \
} while (0)

static ULONG ms(void)
{
    struct timeval t;
    GetUpTime(&t);
    return (ULONG)t.tv_sec * 1000u + (ULONG)t.tv_usec / 1000u;
}

static APTR peer(ULONG port, ULONG mask)
{
    const char *why = NULL;
    struct TagItem tags[] = {
        { MCPA_AsyncWake, mask }, { MCPC_Error, (IPTR)&why }, { MCPC_Era, MCPC_ERA_MODERN },
        { MCPC_Port, port }, { MCPC_TimeoutMs, 10000 }, { MCPC_Request, 2048 },
        { MCPC_Answer, 8192 }, { MCPC_List, 8192 }, { MCPC_Nodes, 256 },
        { MCPC_ListNodes, 256 }, { TAG_DONE, 0 }
    };
    APTR a = McpAsyncCreate(tags);
    if (!a && why) printf("create: %s\n", why);
    return a;
}

static int get(APTR a, struct McpAsyncResult *out)
{
    int i;
    for (i = 0; i < 550; i++) {
        if (McpAsyncTake(a, out)) return 1;
        Delay(1);
    }
    return 0;
}

static void drain_close(APTR a)
{
    struct McpAsyncResult result;
    int i;
    if (!a) return;
    for (i = 0; i < 550; i++) {
        if (McpAsyncClose(a) == 1) return;
        if (McpAsyncTake(a, &result)) McpAsyncRelease(a, &result.id);
        Delay(1);
    }
    CHECK(0 && "context quiesced");
}

static mcp_node nodes[2][8];
static mcp_tool tools[2] = {
    { "parent", NULL, "Calls a configured peer", "{\"type\":\"object\"}", nodes[0], 8, 1, 1, NULL, NULL, {0, 0, 0} },
    { "independent", NULL, "Succeeds independently", "{\"type\":\"object\"}", nodes[1], 8, 1, 1, NULL, NULL, {0, 0, 0} }
};

static mcp_pcall *get_loan(mcp_session *session, uint64_t generation)
{
    int i;
    for (i = 0; i < 500; i++) {
        mcp_pcall *loan = McpProvTake(session, &generation);
        if (loan) return loan;
        Delay(1);
    }
    return NULL;
}

static int answer(mcp_pcall *loan, const char *value)
{
    uint64_t serial = loan->serial;
    ULONG len = (ULONG)strlen(value);
    if (len > loan->cap) return 0;
    memcpy(loan->buf, value, len);
    return McpProvAnswer(loan, &serial, len, 0);
}

#include <proto/agents.h>

struct Library *AgentsBase;

static enum AgentDecision propose(APTR ctx, const struct AgentObservation *obs,
                                  struct AgentAction *action)
{
    (void)ctx;
    *action = (struct AgentAction){ 1, obs->value };
    return AGENT_PROPOSE;
}

static BOOL validate_action(APTR ctx, const struct AgentAction *action)
{
    (void)ctx;
    return action->argument >= 0 && action->argument <= 2;
}

static BOOL authorize_action(APTR ctx, const struct AgentAction *action)
{
    (void)ctx;
    return action->argument != 0;
}

static struct AgentPacket *admit(struct Agent *agent, struct MsgPort *provider, LONG action)
{
    const struct AgentObservation obs = { 1, action };
    ULONG id = 0;
    struct AgentPacket *packet;
    LONG rc = AgentAsyncSubmit(agent, &obs, &id);
    if (!action) {
        CHECK(rc == AGENT_DENIED && id == 0 && !GetMsg(provider));
        return NULL;
    }
    if (rc != AGENT_PENDING) { CHECK(rc == AGENT_PENDING); return NULL; }
    packet = (struct AgentPacket *)GetMsg(provider);
    CHECK(packet && packet->kind == AGENT_WORK && packet->id == id &&
          packet->action.argument == action);
    return packet;
}

static int finish_agent(struct AgentAsync *ctx, struct AgentPacket *packet, int success)
{
    struct AgentAsyncResult result;
    ULONG id = packet->id;
    packet->effect = success ? AGENT_EFFECT_APPLIED : AGENT_EFFECT_UNKNOWN;
    packet->value = success;
    ReplyMsg(&packet->message);
    CHECK(AgentAsyncPump(ctx, 4) == AGENT_OK);
    success = AgentAsyncInspect(ctx, id, &result) == AGENT_OK && result.quiescent &&
              result.outcome == AGENT_APPLIED && result.effect == AGENT_EFFECT_APPLIED;
    CHECK(AgentAsyncRelease(ctx, id) == AGENT_OK);
    return success;
}

static void compose(APTR child, APTR stalled)
{
    struct TagItem ep_tags[] = {
        { MCPA_Port, 8766 }, { MCPA_Small, TRUE }, { MCPA_Sessions, 1 },
        { MCPA_SessionCalls, 2 }, { MCPA_CallBytes, 512 }, { TAG_DONE, 0 }
    };
    const char *why = NULL;
    struct TagItem session_tags[] = {
        { MCPS_Name, (IPTR)"async-native" }, { MCPS_Tools, (IPTR)tools },
        { MCPS_ToolCount, 2 }, { MCPS_Error, (IPTR)&why }, { TAG_DONE, 0 }
    };
    const struct McpAsyncRequest parent = { "tools/call", "parent", "{}", 0 };
    const struct McpAsyncRequest independent = { "tools/call", "independent", "{}", 0 };
    const struct McpAsyncRequest child_call = { "tools/call", "list_volumes", "{}", 0 };
    const struct McpAsyncRequest sleep = { "tools/call", "test_sleep", "{\"ms\":5000}", 0 };
    APTR ep = McpEpCreate(ep_tags), inbound = NULL, other = NULL;
    mcp_session *session = NULL;
    mcp_pcall *loan = NULL, *second = NULL;
    uint64_t generation = 0, parent_id = 0, child_id = 0, other_id = 0, stalled_id = 0;
    struct McpAsyncResult result;
    ULONG begin = ms();
    int completed_child = 0, completed_other = 0;

    const struct AgentAsyncLimits limits = { 2, 1, 1, 0, 0, 0, 0 };
    const struct AgentConfig setup = { .objective = AGENT_MAINTENANCE, .decide = propose,
        .capability = 1, .validate = validate_action, .authorize = authorize_action };
    struct AgentAsync *ctx = NULL;
    struct Agent *agent = NULL;
    struct MsgPort *provider = NULL;
    struct AgentPacket *parent_work = NULL, *other_work = NULL;
    int bound = 0;

    CHECK(ep);
    if (!ep) return;
    CHECK(AgentsBase->lib_Version >= 3);
    CHECK(AgentAsyncOpen(&limits, &ctx) == AGENT_OK);
    if (!ctx) goto out;
    provider = CreateMsgPort();
    CHECK(provider);
    if (!provider) goto out;
    bound = AgentAsyncBind(ctx, provider, 2) == AGENT_OK;
    CHECK(bound);
    if (!bound) goto out;
    CHECK(AgentAsyncCreate(ctx, provider, &setup, 2, &agent) == AGENT_OK);
    if (!agent) goto out;
    admit(agent, provider, 0);
    why = McpEpStart(ep);
    CHECK(!why);
    if (why) { printf("endpoint: %s\n", why); goto out; }
    session = McpEpSessionOpen(ep, session_tags);
    CHECK(session && McpEpSessionGen(session, &generation));
    if (!session) { printf("session: %s\n", why ? why : "unknown"); goto out; }
    if (!generation) goto out;
    CHECK(McpProvSetWake(session, &generation, FindTask(NULL), wake));
    inbound = peer(8766, wake);
    other = peer(8766, wake);
    CHECK(inbound && other);
    if (!inbound || !other) goto out;

    CHECK(McpAsyncSubmit(stalled, &sleep, &stalled_id) == MCPR_OK);
    CHECK(McpAsyncSubmit(inbound, &parent, &parent_id) == MCPR_OK);
    loan = get_loan(session, generation);
    CHECK(loan && !strcmp(loan->tool->name, "parent"));
    if (!loan) goto out;

    parent_work = admit(agent, provider, 1);
    if (!parent_work) goto out;
    CHECK(McpAsyncSubmit(child, &child_call, &child_id) == MCPR_OK);
    CHECK(McpAsyncSubmit(other, &independent, &other_id) == MCPR_OK);
    second = get_loan(session, generation);
    CHECK(second && !strcmp(second->tool->name, "independent"));
    if (second) {
        const struct AgentObservation full = { 1, 2 };
        ULONG id = 0;
        other_work = admit(agent, provider, 2);
        CHECK(AgentAsyncSubmit(agent, &full, &id) == AGENT_FULL && !id);
        if (other_work) {
            CHECK(finish_agent(ctx, other_work, 1));
            other_work = NULL;
        }
        CHECK(answer(second, "\"independent\""));
    }
    while ((!completed_child || !completed_other) && ms() - begin < 4500) {
        if (!completed_child && McpAsyncTake(child, &result)) {
            CHECK(result.id == child_id && result.outcome == MCPR_OK && result.effect == MCPF_DONE &&
                  result.text && strstr(result.text, "\"volumes\""));
            completed_child = result.outcome == MCPR_OK && result.text && strstr(result.text, "\"volumes\"");
            CHECK(McpAsyncRelease(child, &result.id));
        }
        if (McpAsyncTake(other, &result)) {
            CHECK(result.id == other_id && result.outcome == MCPR_OK &&
                  result.text && strstr(result.text, "independent"));
            CHECK(McpAsyncRelease(other, &result.id));
            completed_other = 1;
        }
        if (!completed_child || !completed_other) Delay(1);
    }
    CHECK(completed_child && completed_other && !McpAsyncTake(stalled, &result));
    CHECK(finish_agent(ctx, parent_work, completed_child));
    parent_work = NULL;
    CHECK(answer(loan, completed_child ? "\"child answered\"" : "\"child failed\""));
    loan = NULL;
    CHECK(get(inbound, &result) && result.id == parent_id && result.outcome == MCPR_OK &&
          result.text && strstr(result.text, "child answered"));
    CHECK(McpAsyncRelease(inbound, &result.id));
    printf("composition ms %lu\n", (unsigned long)(ms() - begin));

    /* Have proof of send before cancelling a second parent. Return its loan
     * after the local terminal result to exercise late provider completion. */
    CHECK(McpAsyncSubmit(inbound, &parent, &parent_id) == MCPR_OK);
    loan = get_loan(session, generation);
    if (loan) {
        struct AgentAsyncResult cancelled;
        struct AgentPacket *cancel;
        parent_work = admit(agent, provider, 1);
        if (parent_work) {
            ULONG id = parent_work->id;
            CHECK(AgentAsyncCancel(ctx, id) == AGENT_OK);
            cancel = (struct AgentPacket *)GetMsg(provider);
            CHECK(cancel && cancel->kind == AGENT_CANCEL && cancel->id == id);
            if (cancel) ReplyMsg(&cancel->message);
            CHECK(AgentAsyncPump(ctx, 4) == AGENT_OK);
            CHECK(AgentAsyncInspect(ctx, id, &cancelled) == AGENT_OK &&
                  cancelled.outcome == AGENT_CANCELLED && !cancelled.quiescent);
        }
    }
    CHECK(loan && McpAsyncCancel(inbound, &parent_id) && !McpAsyncCancel(inbound, &parent_id));
    CHECK(get(inbound, &result) && result.id == parent_id && result.outcome == MCPR_CANCELLED &&
          result.effect == MCPF_UNKNOWN && !result.text);
    CHECK(McpAsyncRelease(inbound, &result.id));
    if (loan) { answer(loan, "\"late\""); loan = NULL; }
    if (parent_work) {
        struct AgentAsyncResult cancelled;
        ULONG id = parent_work->id;
        parent_work->effect = AGENT_EFFECT_ABSENT;
        ReplyMsg(&parent_work->message);
        parent_work = NULL;
        CHECK(AgentAsyncPump(ctx, 4) == AGENT_OK);
        CHECK(AgentAsyncInspect(ctx, id, &cancelled) == AGENT_OK &&
              cancelled.outcome == AGENT_CANCELLED && cancelled.quiescent &&
              cancelled.effect == AGENT_EFFECT_ABSENT);
        CHECK(AgentAsyncRelease(ctx, id) == AGENT_OK);
    }
    CHECK(!McpAsyncTake(inbound, &result));

out:
    if (other_work) finish_agent(ctx, other_work, 0);
    if (parent_work) finish_agent(ctx, parent_work, 0);
    if (agent) CHECK(AgentAsyncEnd(agent, TRUE) == AGENT_OK);
    if (bound) CHECK(AgentAsyncBind(ctx, provider, 0) == AGENT_OK);
    if (provider) DeleteMsgPort(provider);
    if (ctx) CHECK(AgentAsyncClose(ctx) == AGENT_OK);
    if (loan) answer(loan, "\"aborted\"");
    drain_close(other);
    drain_close(inbound);
    if (session) {
        McpProvSetWake(session, &generation, NULL, 0);
        McpProvClose(session, &generation);
    }
    McpEpStop(ep);
    CHECK(McpEpDispose(ep));
}

int main(void)
{
    struct MsgPort *clock_port = NULL;
    struct timerequest *timer = NULL;
    APTR child = NULL, stalled = NULL;
    ULONG allocated = FindTask(NULL)->tc_SigAlloc;
    BYTE bit = AllocSignal(-1);
    int clock_open = 0;

    AgentsBase = OpenLibrary((CONST_STRPTR)"agents.library", 3);
    McpLibBase = OpenLibrary((CONST_STRPTR)"mcp.library", 0);
    CHECK(AgentsBase && McpLibBase && McpQuery(McpLibBase, MCPQ_REVISION) >= 7);
    if (!AgentsBase || !McpLibBase || McpQuery(McpLibBase, MCPQ_REVISION) < 7) goto out;
    CHECK(bit >= 0);
    if (bit < 0) goto out;
    wake = 1UL << bit;
    clock_port = CreateMsgPort();
    if (clock_port) timer = (struct timerequest *)CreateIORequest(clock_port, sizeof *timer);
    clock_open = timer && OpenDevice((CONST_STRPTR)"timer.device", UNIT_VBLANK, (struct IORequest *)timer, 0) == 0;
    CHECK(clock_open);
    if (!clock_open) goto out;
    TimerBase = timer->tr_node.io_Device;
    child = peer(8765, wake);
    stalled = peer(8767, wake);
    CHECK(child && stalled);
    if (child && stalled) compose(child, stalled);
    drain_close(stalled);
    drain_close(child);
    CHECK(McpQuery(McpLibBase, MCPQ_ASYNC) == 0);

out:
    if (clock_open) CloseDevice((struct IORequest *)timer);
    if (timer) DeleteIORequest((struct IORequest *)timer);
    if (clock_port) DeleteMsgPort(clock_port);
    if (bit >= 0) FreeSignal(bit);
    CHECK(FindTask(NULL)->tc_SigAlloc == allocated);
    if (McpLibBase) CloseLibrary(McpLibBase);
    if (AgentsBase) CloseLibrary(AgentsBase);
    printf("%s: %d failed\n", failures ? "FAIL" : "PASS", failures);
    return failures ? 10 : 0;
}
