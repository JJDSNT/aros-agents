#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <libraries/agents_async.h>
#include <proto/exec.h>

LONG AgentAsyncOpen(const struct AgentAsyncLimits *, struct AgentAsync **);
LONG AgentAsyncClose(struct AgentAsync *);
LONG AgentAsyncBind(struct AgentAsync *, struct MsgPort *, ULONG);
LONG AgentAsyncCreate(struct AgentAsync *, struct MsgPort *, const struct AgentConfig *,
                      ULONG, struct Agent **);
LONG AgentAsyncEnd(struct Agent *, BOOL);
LONG AgentAsyncSubmit(struct Agent *, const struct AgentObservation *, ULONG *);
LONG AgentAsyncCancel(struct AgentAsync *, ULONG);
LONG AgentAsyncInspect(struct AgentAsync *, ULONG, struct AgentAsyncResult *);
LONG AgentAsyncRelease(struct AgentAsync *, ULONG);
LONG AgentAsyncPump(struct AgentAsync *, ULONG);

struct Task { char storage; };
static struct Task task;
static unsigned live;

struct Task *FindTask(const char *name)
{
    assert(!name);
    return &task;
}

APTR AllocVec(size_t size, ULONG flags)
{
    (void)flags;
    void *memory = calloc(1, size);
    assert(memory);
    live++;
    return memory;
}

void FreeVec(APTR block)
{
    assert(block && live);
    live--;
    free(block);
}

struct MsgPort *CreateMsgPort(void)
{
    return AllocVec(sizeof(struct MsgPort), 0);
}

void DeleteMsgPort(struct MsgPort *port)
{
    assert(!port->head && !port->tail);
    FreeVec(port);
}

void PutMsg(struct MsgPort *port, struct Message *message)
{
    assert(!message->next);
    if (port->tail)
        port->tail->next = message;
    else
        port->head = message;
    port->tail = message;
}

struct Message *GetMsg(struct MsgPort *port)
{
    struct Message *message = port->head;
    if (message) {
        port->head = message->next;
        message->next = NULL;
        if (!port->head)
            port->tail = NULL;
    }
    return message;
}

void ReplyMsg(struct Message *message)
{
    message->mn_Node.ln_Type = NT_REPLYMSG;
    PutMsg(message->mn_ReplyPort, message);
}

static enum AgentDecision choose(APTR data, const struct AgentObservation *observation,
                                 struct AgentAction *action)
{
    (void)data;
    *action = (struct AgentAction){observation->kind, observation->value};
    return AGENT_PROPOSE;
}

static BOOL allow(APTR data, const struct AgentAction *action)
{
    (void)data;
    return action->argument == 1;
}

struct GuardProbe {
    struct AgentAsync *context;
    struct Agent *agent;
};

static BOOL authorize(APTR data, const struct AgentAction *action)
{
    struct GuardProbe *probe = data;
    assert(AgentAsyncClose(probe->context) == AGENT_BUSY);
    assert(AgentAsyncEnd(probe->agent, FALSE) == AGENT_BUSY);
    return allow(NULL, action);
}

int main(void)
{
    struct GuardProbe probe;
    struct AgentAsyncLimits limits = {1, 1, 1, 0, 0, 0, 0};
    assert(AgentAsyncOpen(&limits, &probe.context) == AGENT_OK);
    struct MsgPort *port = CreateMsgPort();
    assert(AgentAsyncBind(probe.context, port, 1) == AGENT_OK);
    struct AgentConfig config = {.objective = AGENT_MAINTENANCE, .capability = 1,
        .decide = choose, .validate = allow, .authorize = authorize, .capability_context = &probe};
    assert(AgentAsyncCreate(probe.context, port, &config, 1, &probe.agent) == AGENT_OK);
    struct AgentObservation observation = {1, 1};
    ULONG id;
    assert(AgentAsyncSubmit(probe.agent, &observation, &id) == AGENT_PENDING);
    struct AgentPacket *work = (struct AgentPacket *)GetMsg(port);
    assert(work && work->id == id);
    assert(AgentAsyncCancel(probe.context, id) == AGENT_OK);
    struct Message *cancel = GetMsg(port);
    assert(cancel);
    ReplyMsg(cancel);
    assert(AgentAsyncPump(probe.context, 2) == AGENT_OK);
    struct AgentAsyncResult result;
    assert(AgentAsyncInspect(probe.context, id, &result) == AGENT_OK && result.quiescent == FALSE);
    work->effect = AGENT_EFFECT_APPLIED;
    ReplyMsg(&work->message);
    assert(AgentAsyncPump(probe.context, 2) == AGENT_OK);
    assert(AgentAsyncInspect(probe.context, id, &result) == AGENT_OK &&
           result.outcome == AGENT_CANCELLED && result.quiescent && result.effect == AGENT_EFFECT_APPLIED);
    assert(AgentAsyncRelease(probe.context, id) == AGENT_OK);
    assert(AgentAsyncEnd(probe.agent, TRUE) == AGENT_OK);
    assert(AgentAsyncBind(probe.context, port, 0) == AGENT_OK);
    assert(AgentAsyncClose(probe.context) == AGENT_OK);
    DeleteMsgPort(port);
    assert(live == 0);
    puts("PASS ASan/UBSan, reentry, cancel/work independence and allocator balance");
    return 0;
}
