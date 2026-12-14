#!/bin/sh
# SE1 session layer host model: real D2 core plus session layer under Exec
# shims, ASan/UBSan, then mutants that the tests must reject.
# Intermediate qualification only; not evidence of native AROS behavior.
set -eu
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
mkdir "$scratch/exec" "$scratch/proto"
cat > "$scratch/exec/types.h" <<'TYPES'
#ifndef TEST_TYPES_H
#define TEST_TYPES_H
#include <stdint.h>
#include <stddef.h>
typedef void *APTR;
typedef int32_t LONG;
typedef uint32_t ULONG;
typedef uint64_t UQUAD;
typedef uint8_t UBYTE;
typedef int BOOL;
#define TRUE 1
#define FALSE 0
#endif
TYPES
cat > "$scratch/exec/ports.h" <<'PORTS'
#ifndef TEST_PORTS_H
#define TEST_PORTS_H
#include <exec/types.h>
enum { NT_REPLYMSG = 7 };
struct MsgPort;
struct Message {
    struct { int ln_Type; } mn_Node;
    struct Message *next;
    struct MsgPort *mn_ReplyPort;
    size_t mn_Length;
};
struct MsgPort { struct Message *head, *tail; unsigned mp_SigBit; };
#endif
PORTS
cat > "$scratch/exec/memory.h" <<'MEMORY'
#define MEMF_ANY 0
#define MEMF_CLEAR 1
MEMORY
cat > "$scratch/proto/exec.h" <<'EXEC'
#include <exec/ports.h>
struct Task *FindTask(const char *name);
APTR AllocVec(size_t size, ULONG flags);
void FreeVec(APTR block);
struct MsgPort *CreateMsgPort(void);
void DeleteMsgPort(struct MsgPort *port);
void PutMsg(struct MsgPort *port, struct Message *message);
struct Message *GetMsg(struct MsgPort *port);
void ReplyMsg(struct Message *message);
EXEC
cat > "$scratch/proto/agents.h" <<'AGENTS'
#include <libraries/agents_async.h>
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
LONG AgentAsyncAccounting(struct AgentAsync *, struct AgentAsyncStats *);
LONG AgentAsyncSubscribe(struct Agent *, ULONG, ULONG, struct AgentSubscription **);
LONG AgentAsyncEvents(struct AgentSubscription *, struct AgentEvent *, struct AgentEventCursor *);
LONG AgentAsyncResync(struct AgentSubscription *, const struct AgentEventCursor *);
LONG AgentAsyncUnsubscribe(struct AgentSubscription *);
AGENTS
build() {
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -g -I"$scratch" -I"$root/include" \
        -I"$root/src" "$root/tests/session/host.c" "$root/src/async.c" "$@"
}
build -fsanitize=address,undefined -fno-sanitize-recover=all -fno-pie -no-pie \
    "$root/src/session.c" -o "$scratch/check"
"$scratch/check"
ulimit -c 0
mutant() {
    sed "$1" "$root/src/session.c" > "$scratch/mutant.c"
    if cmp -s "$root/src/session.c" "$scratch/mutant.c"; then
        echo "FAIL mutant did not apply: $2" >&2
        exit 1
    fi
    build "$scratch/mutant.c" -o "$scratch/mutant"
    if "$scratch/mutant" > "$scratch/result" 2>&1; then
        echo "FAIL mutant survived: $2" >&2
        exit 1
    fi
    echo "PASS mutant rejected: $2"
}
mutant 's/if (found\[0\]->state == AGENT_INT_CONSUMING || found\[0\]->state == AGENT_INT_CONSUMED) {/if (0) {/' \
    'consumed interrupt treated as open (duplicate effect)'
mutant 's/if (r->state != AGENT_RUN_CLOSING || pending(r))/if (r->state != AGENT_RUN_CLOSING)/' \
    'run finished before quiescence'
mutant 's/if (sequence != s->sequence)/if (sequence == ~(UQUAD)0)/' \
    'snapshot read across a moved sequence'
mutant 's/((by->rights \& AGENT_RIGHT_CANCEL_OWN) \&\& r->starter == by->serial)/(by->rights \& AGENT_RIGHT_CANCEL_OWN)/' \
    'cancel of another attachment run'
mutant 's/if (count != open_interrupts(s, raised))/if (0)/' \
    'partial resume accepted'
mutant 's/if (a->cursor + 1 < oldest)/if (a->cursor + 1 < oldest \&\& 0)/' \
    'overwritten events delivered as current'
mutant 's/if (open_interrupts(s, 0))/if (0)/' \
    'ordinary input accepted while interrupted'
mutant 's/    if (count > op->output) {/    if (count >= op->output) {/' \
    "output event for an unchanged count"
mutant 's/if (count < op->output || count > 0x7fffffffUL)/if (count > 0x7fffffffUL)/' \
    "decreasing output count accepted"
mutant 's/    s->busy = TRUE; \/\* the counter may read the session, not change it \*\//    (void)0;/' \
    "session mutable from the output counter"
mutant 's/            if (op->source) {/            if (op->source \&\& !result.quiescent) {/' \
    "final output not read at quiescence"
mutant 's/             (LONG)count, src->kind);/             (LONG)count, 0);/' \
    "output kind not carried in the event"
mutant 's/            if (s->runs\[i\].ops\[j\].source == source)/            if (0)/' \
    "source removed while a retained run refers to it"
mutant 's/c->operation == op->id \&\& c->position < low)/c->operation == op->id \&\& c->position < low \&\& 0)/' \
    "release beyond a slow holder"
mutant 's/    if (!(a->rights \& AGENT_RIGHT_HOLD_OUTPUT))/    if (0)/' \
    "observer without the right delays a provider"
mutant 's/    ULONG low = op->owner_position;/    ULONG low = op->output;/' \
    "output released on the owner's behalf"
mutant 's/            if (s->atts\[i\].holds\[j\].live \&\& s->atts\[i\].holds\[j\].run == run)/            if (0)/' \
    "position kept after run release"
mutant 's/    a->revoked = TRUE;/    (void)0;/' \
    "revoked holder keeps acknowledging"
mutant 's/    LONG status = src->consumer(src->data, op->id, low);/    LONG status = src->consumer(src->data, op->id, low); status = AGENT_OK;/' \
    "release recorded although the provider refused it"
