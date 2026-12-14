/* SE1 session layer host model. Runs the real D2 core (src/async.c) under
 * Exec shims on Linux. Intermediate qualification only: it is not evidence
 * of native AROS behavior. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libraries/agents_session.h>
#include <proto/exec.h>
#include <proto/agents.h>

struct Task { char storage; };
static struct Task task, other;
static struct Task *current = &task;
static unsigned live;

struct Task *FindTask(const char *name)
{
    assert(!name);
    return current;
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

static void platform_balance(void)
{
    assert(live == 0);
}

static void platform_other_task(void (*fn)(void))
{
    current = &other;
    fn();
    current = &task;
}

static void platform_scenario(const char *name)
{
    (void)name;
}

#include "scenarios.inc"

int main(void)
{
    run_scenarios();
    return 0;
}
