#ifdef AGENTS_COGNITION
#include "cognitive_private.h"
#endif
#include <exec/memory.h>
#include <libraries/agents_async.h>
#include "agent_private.h"

enum { MAX_OPERATIONS = 256, MAX_MEMBERS = 64, MAX_EVENT_DEPTH = 256, MAX_COGNITIVE = 8 };
enum { EVENTS = AGENT_OBSERVATION_EVENT | AGENT_ADMISSION_EVENT |
                AGENT_TERMINAL_EVENT | AGENT_QUIESCENT_EVENT };

struct Endpoint {
    struct Endpoint *next;
    struct MsgPort *port;
    ULONG limit;
    ULONG agents;
    ULONG charged;
};

struct AsyncAgent {
    struct Agent base;
    struct AgentAsync *context;
    struct Endpoint *endpoint;
    ULONG limit;
    ULONG charged;
    ULONG subscriptions;
#ifdef AGENTS_MCP
    BOOL mcp_pinned;
#endif
};

struct Slot {
    struct AsyncAgent *agent;
    ULONG id;
    struct AgentAsyncResult result;
    BOOL work_out;
    BOOL cancel_out;
    BOOL released;
    struct AgentPacket work;
    struct AgentPacket cancel;
};

struct AgentSubscription {
    struct AgentSubscription *next;
    struct AsyncAgent *agent;
    UQUAD watermark;
    ULONG mask;
    ULONG depth;
    ULONG head;
    ULONG count;
    BOOL lost;
    struct AgentEvent events[];
};

struct AgentAsync {
    struct Task *owner;
    struct MsgPort *reply;
    struct Endpoint *endpoints;
    struct AgentSubscription *subscriptions;
#ifdef AGENTS_COGNITION
    struct AgentCognitive *cognition[MAX_COGNITIVE];
    ULONG cognitive;
#endif
    struct AgentAsyncLimits limits;
    ULONG last_id;
    ULONG agents;
    ULONG endpoint_count;
    ULONG subscription_count;
    ULONG bad_replies;
    ULONG bytes;
    BOOL busy;
    struct Slot slots[];
};

static LONG context_entry(const struct AgentAsync *context)
{
    if (!context)
        return AGENT_INVALID;
    if (context->owner != FindTask(NULL))
        return AGENT_WRONG_TASK;
    return context->busy ? AGENT_BUSY : AGENT_OK;
}

static LONG member_entry(struct Agent *agent, struct AsyncAgent **member)
{
    LONG status = agent_entry(agent);
    if (status != AGENT_OK)
        return status;
    if (agent->config.flags != AGENT_DEFERRED)
        return AGENT_INVALID;
    *member = (struct AsyncAgent *)agent;
    return context_entry((*member)->context);
}

LONG AgentAsyncOpen(const struct AgentAsyncLimits *limits, struct AgentAsync **result)
{
    if (!result)
        return AGENT_INVALID;
    *result = NULL;
    if (!limits || !limits->operations || limits->operations > MAX_OPERATIONS ||
        !limits->agents || limits->agents > MAX_MEMBERS ||
        !limits->endpoints || limits->endpoints > MAX_MEMBERS ||
        limits->subscriptions > MAX_MEMBERS || limits->event_depth > MAX_EVENT_DEPTH ||
        (limits->subscriptions && !limits->event_depth))
        return AGENT_INVALID;
#ifdef AGENTS_COGNITION
    if (limits->cognitive > MAX_COGNITIVE)
#else
    if (limits->cognitive)
#endif
        return AGENT_INVALID;
#ifdef AGENTS_TEST_ALLOCATOR
    if (limits->flags == 1)
        return AGENT_NO_MEMORY;
    if (limits->flags > 2)
        return AGENT_INVALID;
#else
    if (limits->flags)
        return AGENT_INVALID;
#endif
    ULONG bytes = sizeof(struct AgentAsync) + limits->operations * sizeof(struct Slot);
    struct AgentAsync *context = AllocVec(bytes, MEMF_ANY | MEMF_CLEAR);
    if (!context)
        return AGENT_NO_MEMORY;
#ifdef AGENTS_TEST_ALLOCATOR
    if (limits->flags != 2)
#endif
        context->reply = CreateMsgPort();
    if (!context->reply) {
        FreeVec(context);
        return AGENT_NO_MEMORY;
    }
    context->owner = FindTask(NULL);
    context->limits = *limits;
    context->bytes = bytes;
    *result = context;
    return AGENT_OK;
}

LONG AgentAsyncClose(struct AgentAsync *context)
{
    LONG status = context_entry(context);
    if (status != AGENT_OK)
        return status;
    if (context->agents || context->endpoint_count || context->subscription_count)
        return AGENT_BUSY;
#ifdef AGENTS_COGNITION
    if (context->cognitive)
        return AGENT_BUSY;
#endif
    DeleteMsgPort(context->reply);
    FreeVec(context);
    return AGENT_OK;
}

static struct Endpoint **endpoint_link(struct AgentAsync *context, struct MsgPort *port)
{
    struct Endpoint **link = &context->endpoints;
    while (*link && (*link)->port != port)
        link = &(*link)->next;
    return link;
}

LONG AgentAsyncBind(struct AgentAsync *context, struct MsgPort *port, ULONG credit)
{
    LONG status = context_entry(context);
    if (status != AGENT_OK)
        return status;
    if (!port || port == context->reply || credit > context->limits.operations)
        return AGENT_INVALID;
    struct Endpoint **link = endpoint_link(context, port);
    if (*link) {
        struct Endpoint *endpoint = *link;
        if (credit)
            return AGENT_INVALID;
        if (endpoint->agents || endpoint->charged)
            return AGENT_BUSY;
        *link = endpoint->next;
        context->endpoint_count--;
        context->bytes -= sizeof(*endpoint);
        FreeVec(endpoint);
        return AGENT_OK;
    }
    if (!credit)
        return AGENT_INVALID;
    if (context->endpoint_count == context->limits.endpoints)
        return AGENT_FULL;
    struct Endpoint *endpoint = AllocVec(sizeof(*endpoint), MEMF_ANY | MEMF_CLEAR);
    if (!endpoint)
        return AGENT_NO_MEMORY;
    endpoint->port = port;
    endpoint->limit = credit;
    *link = endpoint;
    context->endpoint_count++;
    context->bytes += sizeof(*endpoint);
    return AGENT_OK;
}

LONG AgentAsyncCreate(struct AgentAsync *context, struct MsgPort *port,
                      const struct AgentConfig *config, ULONG credit, struct Agent **result)
{
    LONG status = context_entry(context);
    if (status != AGENT_OK)
        return status;
    if (!result)
        return AGENT_INVALID;
    *result = NULL;
    if (!agent_config_valid(config) || config->flags || !credit ||
        credit > context->limits.operations)
        return AGENT_INVALID;
    struct Endpoint *endpoint = *endpoint_link(context, port);
    if (!endpoint)
        return AGENT_INVALID;
    if (context->agents == context->limits.agents)
        return AGENT_FULL;
    struct AsyncAgent *member = AllocVec(sizeof(*member), MEMF_ANY | MEMF_CLEAR);
    if (!member)
        return AGENT_NO_MEMORY;
    member->base.config = *config;
    member->base.config.flags = AGENT_DEFERRED;
    member->base.owner = context->owner;
    member->context = context;
    member->endpoint = endpoint;
    member->limit = credit;
    endpoint->agents++;
    context->agents++;
    context->bytes += sizeof(*member);
    *result = &member->base;
    return AGENT_OK;
}

LONG AgentAsyncEnd(struct Agent *agent, BOOL destroy)
{
    struct AsyncAgent *member;
    LONG status = member_entry(agent, &member);
    if (status != AGENT_OK)
        return status;
    if (!destroy) {
        agent->stopped = TRUE;
        return AGENT_OK;
    }
    if (member->charged || member->subscriptions)
        return AGENT_BUSY;
#ifdef AGENTS_MCP
    if (member->mcp_pinned)
        return AGENT_BUSY;
#endif
    member->endpoint->agents--;
    member->context->agents--;
    member->context->bytes -= sizeof(*member);
    FreeVec(member);
    return AGENT_OK;
}

static void publish(struct AsyncAgent *member, struct AgentEvent event)
{
    for (struct AgentSubscription *sub = member->context->subscriptions; sub; sub = sub->next) {
        if (sub->agent != member || !(sub->mask & event.kind))
            continue;
        if (sub->watermark != ~(UQUAD)0)
            sub->watermark++;
        else
            sub->lost = TRUE;
        if (sub->count == sub->depth)
            sub->lost = TRUE;
        if (!sub->lost) {
            event.sequence = sub->watermark;
            sub->events[(sub->head + sub->count) % sub->depth] = event;
            sub->count++;
        }
    }
}

LONG AgentAsyncSubmit(struct Agent *agent, const struct AgentObservation *observation, ULONG *id)
{
    struct AsyncAgent *member;
    LONG status = member_entry(agent, &member);
    if (status != AGENT_OK)
        return status;
    if (!id)
        return AGENT_INVALID;
    *id = 0;
    if (agent->stopped)
        return AGENT_STOPPED;
    if (agent->achieved)
        return AGENT_ACHIEVED;
    if (!observation)
        return AGENT_INVALID;

    struct AgentAsync *context = member->context;
    struct Endpoint *endpoint = member->endpoint;
    if (member->charged == member->limit || endpoint->charged == endpoint->limit)
        return AGENT_FULL;
    if (context->last_id == ~(ULONG)0)
        return AGENT_EXHAUSTED;
    struct Slot *slot = context->slots;
    struct Slot *end = slot + context->limits.operations;
    while (slot != end && slot->agent)
        slot++;
    if (slot == end)
        return AGENT_FULL;

    struct AgentAction action = {0};
    agent->busy = TRUE;
    context->busy = TRUE;
    status = agent_action(agent, observation, &action);
    context->busy = FALSE;
    agent->busy = FALSE;
    if (status != AGENT_INVALID)
        publish(member, (struct AgentEvent){.kind = AGENT_OBSERVATION_EVENT,
                                             .outcome = status, .observation = *observation});
    if (status != AGENT_OK)
        return status;

    ULONG granted_id = ++context->last_id;
    *slot = (struct Slot){.agent = member, .id = granted_id,
                          .result = {.outcome = AGENT_PENDING, .effect = AGENT_EFFECT_UNKNOWN},
                          .work_out = TRUE,
                          .work = {.message = {.mn_ReplyPort = context->reply,
                                               .mn_Length = sizeof(struct AgentPacket)},
                                   .id = granted_id, .kind = AGENT_WORK, .action = action,
                                   .effect = AGENT_EFFECT_UNKNOWN}};
    member->charged++;
    endpoint->charged++;
    *id = slot->id;
    publish(member, (struct AgentEvent){.kind = AGENT_ADMISSION_EVENT, .operation = slot->id,
                                         .outcome = AGENT_PENDING});
    PutMsg(endpoint->port, &slot->work.message);
    return AGENT_PENDING;
}

static struct Slot *lookup(struct AgentAsync *context, ULONG id)
{
    for (ULONG i = 0; id && i < context->limits.operations; i++) {
        struct Slot *slot = &context->slots[i];
        if (slot->agent && slot->id == id && !slot->released)
            return slot;
    }
    return NULL;
}

static void terminal(struct Slot *slot, LONG outcome)
{
    slot->result.outcome = outcome;
    publish(slot->agent, (struct AgentEvent){.kind = AGENT_TERMINAL_EVENT, .operation = slot->id,
                                              .outcome = outcome});
}

LONG AgentAsyncCancel(struct AgentAsync *context, ULONG id)
{
    LONG status = context_entry(context);
    if (status != AGENT_OK)
        return status;
    struct Slot *slot = lookup(context, id);
    if (!slot)
        return AGENT_INVALID;
    if (slot->result.outcome != AGENT_PENDING)
        return AGENT_TOO_LATE;
    terminal(slot, AGENT_CANCELLED);
    slot->cancel = (struct AgentPacket){.message = {.mn_ReplyPort = context->reply,
                                                    .mn_Length = sizeof(struct AgentPacket)},
                                         .id = id, .kind = AGENT_CANCEL};
    slot->cancel_out = TRUE;
    PutMsg(slot->agent->endpoint->port, &slot->cancel.message);
    return AGENT_OK;
}

static void recycle(struct Slot *slot)
{
    slot->agent->endpoint->charged--;
    slot->agent->charged--;
    slot->agent = NULL;
}

LONG AgentAsyncInspect(struct AgentAsync *context, ULONG id, struct AgentAsyncResult *result)
{
    LONG status = context_entry(context);
    if (status != AGENT_OK)
        return status;
    struct Slot *slot = lookup(context, id);
    if (!slot || !result)
        return AGENT_INVALID;
    *result = slot->result;
    return AGENT_OK;
}

LONG AgentAsyncRelease(struct AgentAsync *context, ULONG id)
{
    LONG status = context_entry(context);
    if (status != AGENT_OK)
        return status;
    struct Slot *slot = lookup(context, id);
    if (!slot)
        return AGENT_INVALID;
    if (slot->result.outcome == AGENT_PENDING)
        return AGENT_BUSY;
    slot->released = TRUE;
    if (slot->result.quiescent)
        recycle(slot);
    return AGENT_OK;
}

static void returned_work(struct Slot *slot, BOOL valid)
{
    enum AgentEffect effect = valid ? slot->work.effect : AGENT_EFFECT_UNKNOWN;
    LONG outcome;
    switch (effect) {
    case AGENT_EFFECT_APPLIED: outcome = AGENT_APPLIED; break;
    case AGENT_EFFECT_ABSENT: outcome = AGENT_FAILED_NO_EFFECT; break;
    default:
        effect = AGENT_EFFECT_UNKNOWN;
        outcome = AGENT_FAILED_UNKNOWN_EFFECT;
        break;
    }
    slot->result.effect = effect;
    if (slot->result.outcome == AGENT_PENDING) {
        slot->result.value = outcome == AGENT_APPLIED ? slot->work.value : 0;
        terminal(slot, outcome);
    }
}

static void consume(struct AgentAsync *context, struct Message *message)
{
    for (ULONG i = 0; i < context->limits.operations; i++) {
        struct Slot *slot = &context->slots[i];
        if (!slot->agent)
            continue;
        if (slot->work_out && message == &slot->work.message) {
            slot->work_out = FALSE;
            BOOL valid = slot->work.id == slot->id && slot->work.kind == AGENT_WORK &&
                         message->mn_Node.ln_Type == NT_REPLYMSG;
            if (!valid)
                context->bad_replies++;
            returned_work(slot, valid);
        } else if (slot->cancel_out && message == &slot->cancel.message) {
            slot->cancel_out = FALSE;
            if (slot->cancel.id != slot->id || slot->cancel.kind != AGENT_CANCEL ||
                message->mn_Node.ln_Type != NT_REPLYMSG)
                context->bad_replies++;
        } else {
            continue;
        }
        if (!slot->work_out && !slot->cancel_out) {
            slot->result.quiescent = TRUE;
            publish(slot->agent, (struct AgentEvent){.kind = AGENT_QUIESCENT_EVENT,
                .operation = slot->id, .outcome = slot->result.outcome});
            if (slot->released)
                recycle(slot);
        }
        return;
    }
    context->bad_replies++;
}

LONG AgentAsyncPump(struct AgentAsync *context, ULONG budget)
{
    LONG status = context_entry(context);
    if (status != AGENT_OK)
        return status;
    if (!budget || budget > 2 * MAX_OPERATIONS)
        return AGENT_INVALID;
#ifdef AGENTS_COGNITION
    /* Every cognitive context is pumped: one that reports a failure does
     * not stop the others. The first failure is returned, then MORE. */
    LONG cognitive = AGENT_OK;
    for (ULONG i = 0; i < context->cognitive; ++i) {
        LONG one = agent_cognitive_pump(context->cognition[i]);
        if (one != AGENT_OK && (cognitive == AGENT_OK || cognitive == AGENT_MORE))
            cognitive = one;
    }
#endif
    while (budget--) {
        struct Message *message = GetMsg(context->reply);
        if (!message) {
#ifdef AGENTS_COGNITION
            return cognitive;
#else
            return AGENT_OK;
#endif
        }
        consume(context, message);
    }
#ifdef AGENTS_COGNITION
    if (cognitive != AGENT_OK)
        return cognitive;
#endif
    return AGENT_MORE;
}

ULONG AgentAsyncSignal(struct AgentAsync *context)
{
    if (context_entry(context) != AGENT_OK)
        return 0;
    ULONG signal = 1UL << context->reply->mp_SigBit;
#ifdef AGENTS_COGNITION
    for (ULONG i = 0; i < context->cognitive; ++i)
        signal |= agent_cognitive_signal(context->cognition[i]);
#endif
    return signal;
}

#ifdef AGENTS_COGNITION
LONG agent_async_cognition_access(struct AgentAsync *context)
{
    return context_entry(context);
}

LONG agent_async_attach_cognition(struct AgentAsync *context, struct AgentCognitive *cognition)
{
    LONG status = context_entry(context);
    if (status != AGENT_OK)
        return status;
    const ULONG limit = context->limits.cognitive ? context->limits.cognitive : 1;
    if (context->cognitive == limit)
        return AGENT_FULL;
    context->cognition[context->cognitive++] = cognition;
    return AGENT_OK;
}

void agent_async_detach_cognition(struct AgentAsync *context, struct AgentCognitive *cognition)
{
    for (ULONG i = 0; i < context->cognitive; ++i) {
        if (context->cognition[i] == cognition) {
            context->cognition[i] = context->cognition[--context->cognitive];
            context->cognition[context->cognitive] = NULL;
            return;
        }
    }
}
#endif

LONG AgentAsyncAccounting(struct AgentAsync *context, struct AgentAsyncStats *result)
{
    LONG status = context_entry(context);
    if (status != AGENT_OK)
        return status;
    if (!result)
        return AGENT_INVALID;
    *result = (struct AgentAsyncStats){.invalid_replies = context->bad_replies,
                                       .allocated_bytes = context->bytes};
    for (ULONG i = 0; i < context->limits.operations; i++) {
        struct Slot *slot = &context->slots[i];
        if (!slot->agent)
            continue;
        result->charged++;
        result->provider_held += !slot->result.quiescent;
        result->terminal_retained += !slot->released && slot->result.outcome != AGENT_PENDING;
    }
    return AGENT_OK;
}

LONG AgentAsyncSubscribe(struct Agent *agent, ULONG mask, ULONG depth, struct AgentSubscription **result)
{
    struct AsyncAgent *member;
    LONG status = member_entry(agent, &member);
    if (status != AGENT_OK)
        return status;
    if (!result)
        return AGENT_INVALID;
    *result = NULL;
    struct AgentAsync *context = member->context;
    if (!mask || (mask & ~EVENTS) || !depth || depth > context->limits.event_depth)
        return AGENT_INVALID;
    if (context->subscription_count == context->limits.subscriptions)
        return AGENT_FULL;
    ULONG bytes = sizeof(struct AgentSubscription) + depth * sizeof(struct AgentEvent);
    struct AgentSubscription *sub = AllocVec(bytes, MEMF_ANY | MEMF_CLEAR);
    if (!sub)
        return AGENT_NO_MEMORY;
    sub->agent = member;
    sub->mask = mask;
    sub->depth = depth;
    sub->next = context->subscriptions;
    context->subscriptions = sub;
    member->subscriptions++;
    context->subscription_count++;
    context->bytes += bytes;
    *result = sub;
    return AGENT_OK;
}

LONG AgentAsyncEvents(struct AgentSubscription *sub, struct AgentEvent *event,
                      struct AgentEventCursor *cursor)
{
    if (!sub)
        return AGENT_INVALID;
    LONG status = context_entry(sub->agent->context);
    if (status != AGENT_OK)
        return status;
    if (!cursor)
        return AGENT_INVALID;
    *cursor = (struct AgentEventCursor){.watermark = sub->watermark, .lost = sub->lost};
    if (!event)
        return AGENT_OK;
    if (!sub->count)
        return sub->lost ? AGENT_LOST : AGENT_EMPTY;
    *event = sub->events[sub->head];
    sub->head = (sub->head + 1) % sub->depth;
    sub->count--;
    return AGENT_OK;
}

LONG AgentAsyncResync(struct AgentSubscription *sub, const struct AgentEventCursor *snapshot)
{
    if (!sub)
        return AGENT_INVALID;
    LONG status = context_entry(sub->agent->context);
    if (status != AGENT_OK)
        return status;
    if (!snapshot || snapshot->watermark != sub->watermark)
        return AGENT_INVALID;
    if (sub->watermark == ~(UQUAD)0)
        return AGENT_EXHAUSTED;
    sub->head = 0;
    sub->count = 0;
    sub->lost = FALSE;
    return AGENT_OK;
}

LONG AgentAsyncUnsubscribe(struct AgentSubscription *sub)
{
    if (!sub)
        return AGENT_INVALID;
    struct AsyncAgent *member = sub->agent;
    struct AgentAsync *context = member->context;
    LONG status = context_entry(context);
    if (status != AGENT_OK)
        return status;
    struct AgentSubscription **link = &context->subscriptions;
    while (*link != sub)
        link = &(*link)->next;
    *link = sub->next;
    context->subscription_count--;
    context->bytes -= sizeof(*sub) + sub->depth * sizeof(struct AgentEvent);
    member->subscriptions--;
    FreeVec(sub);
    return AGENT_OK;
}


#ifdef AGENTS_MCP
LONG agent_async_mcp_pin(struct Agent *agent, struct AgentAsync *context, struct MsgPort *port, BOOL pin)
{
    struct AsyncAgent *member;
    LONG status = member_entry(agent, &member);
    if (status != AGENT_OK) return status;
    if (member->context != context || member->endpoint->port != port)
        return AGENT_INVALID;
    if (member->mcp_pinned == pin) return AGENT_BUSY;
    member->mcp_pinned = pin;
    return AGENT_OK;
}
#endif
