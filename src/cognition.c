#include "cognitive_private.h"
#include "cognitive_piece.h"
#include <clib/agents_protos.h>
#include <exec/memory.h>
#include <proto/exec.h>

#define __NOLIBBASE__
#define __INFERENCE_LIBBASE (bridge->base)
#include <proto/inference.h>

enum { COG_CAPABILITY = 1, COG_SLOTS = 2, COG_FRAGMENTS = 4, COG_PROMPT_BYTES = 256,
       COG_PIECES = 16, COG_VECTOR = 8, COG_TABLE = 2 * COG_SLOTS, COG_DRAIN = 40 };
enum CogPhase { COG_FREE, COG_STAGED, COG_QUEUED, COG_NATIVE, COG_DONE };

/* Native requests D3 must still reconcile outside its operation slots:
 * PENDING, a live request no operation tracks (released once a poll is
 * terminal at a reconciliation boundary); RESIDUE, a released request whose
 * completion record D3 could not acknowledge (healed by a late record).
 */
enum CogEntryKind { COG_ENTRY_FREE, COG_ENTRY_PENDING, COG_ENTRY_RESIDUE };

struct CogEntry {
    struct InfRequestID key;
    ULONG kind;
    BOOL terminal, acked;
};

#ifdef AGENTS_TEST_ALLOCATOR
/* Fault stage only: scripted misbehaviour of real v4 completion records,
 * selected by AgentCognitivePolicy.agent.flags at bind (refused in
 * production). Records are real; the wrappers drop, hold, duplicate,
 * rewrite or fabricate them, and can make one poll disagree.
 */
enum { R1_STRAY = 1, R1_DUPLICATE, R1_PHASE, R1_MISROUTE, R1_DROP, R1_HOLD, R1_EXHAUST,
       R1_ORPHAN, R1_VANISH, R1_SCRIPTS = R1_VANISH, FAULT_QUEUE = 8 };

struct CogFault {
    ULONG script, records, lies;
    struct InfSession *session;
    struct InfAsyncStatus queue[FAULT_QUEUE], held[FAULT_QUEUE];
    ULONG queued, held_count;
    struct InfRequestID orphans[2], vanish, lie_key;
    BOOL orphans_submitted, vanish_set, vanish_armed, lie_running;
    double orphan_input;
};
#endif

struct AgentCognitiveBinding {
    struct AgentCognitive *bridge;
    struct InfSession *session;
    struct Agent *agent;
    struct AgentCognitivePolicy policy;
#ifdef AGENTS_TEST_ALLOCATOR
    BOOL hold_first_piece;
#endif
};

struct CogOperation {
    struct AgentCognitiveBinding *binding;
    enum CogPhase phase;
    ULONG command, operation;
    struct AgentPacket *packet;
    struct MsgPort *reply;
    struct InfRequestID native;
    struct InfAsyncStatus polled; /* terminal snapshot once settled */
    BOOL settled, accepted, unconfirmed;
    ULONG d3_flags;
#ifdef AGENTS_TEST_ALLOCATOR
    BOOL cancel_requested, finishing;
#endif
    enum AgentEffect effect;
    LONG status;
    ULONG origin_count, prompt_bytes, piece_count, tokens, last_sequence, held_sequence;
    struct AgentCognitiveOrigin origins[COG_FRAGMENTS];
    unsigned char prompt[COG_PROMPT_BYTES];
    struct CogPiece *pieces;
    ULONG ticks, result_bytes;
    BOOL reward;
    double reward_value, learning_rate;
    struct AgentObservation observation;
    struct AgentAction proposal;
    double input[COG_VECTOR], result[COG_VECTOR];
};

struct AgentCognitive {
    struct Task *owner;
    struct MsgPort *port;
    struct AgentAsync *agents; /* Borrowed through bridge close. */
    struct Library *base;
    struct InfContext *inference;
    struct InfModel *model;
    BOOL close_failed, disabled, transition;
    enum AgentCognitiveMode mode;
    ULONG max_ticks;
    struct InfTensorInfo input, output;
    ULONG bindings, next_command;
    struct CogOperation slots[COG_SLOTS];
    struct CogEntry table[COG_TABLE];
    struct AgentCognitiveAccounting stats;
#ifdef AGENTS_TEST_ALLOCATOR
    struct CogFault fault;
#endif
    struct CogPiece generation_pieces[];
};

static BOOL owner(const struct AgentCognitive *bridge)
{
    return bridge && bridge->owner == FindTask(NULL);
}

static struct CogOperation *command(struct AgentCognitiveBinding *binding, LONG id)
{
    for (ULONG i = 0; id > 0 && i < COG_SLOTS; ++i) {
        struct CogOperation *op = &binding->bridge->slots[i];
        if (op->command == (ULONG)id && op->binding == binding && op->phase == COG_STAGED)
            return op;
    }
    return NULL;
}

static LONG reserve(struct AgentCognitiveBinding *binding, struct CogOperation **out)
{
    struct AgentCognitive *bridge = binding->bridge;
    struct CogOperation *free_slot = NULL;
    for (ULONG i = 0; i < COG_SLOTS; ++i) {
        struct CogOperation *op = &bridge->slots[i];
        if (op->binding == binding)
            return AGENT_FULL;
        if (op->phase == COG_FREE)
            free_slot = op;
    }
    if (!free_slot)
        return AGENT_FULL;
    if (bridge->next_command == 0x7fffffffUL)
        return AGENT_EXHAUSTED;
    *free_slot = (struct CogOperation){.binding = binding, .phase = COG_STAGED,
                                      .command = ++bridge->next_command, .status = INF_BUSY};
    if (bridge->mode == AGENT_COG_GENERATION)
        free_slot->pieces = bridge->generation_pieces + (free_slot - bridge->slots) * COG_PIECES;
    *out = free_slot;
    return AGENT_OK;
}

static BOOL same_key(const struct InfRequestID *a, const struct InfRequestID *b)
{
    return a->slot == b->slot && a->generation == b->generation;
}

#ifdef AGENTS_TEST_ALLOCATOR
static void fault_enqueue(struct AgentCognitive *bridge, const struct InfAsyncStatus *record)
{
    struct CogFault *fault = &bridge->fault;
    if (fault->queued < FAULT_QUEUE)
        fault->queue[fault->queued++] = *record;
    else
        bridge->stats.checks_failed++;
}

static BOOL fault_hold(struct AgentCognitive *bridge, const struct InfAsyncStatus *record)
{
    struct CogFault *fault = &bridge->fault;
    if (fault->held_count == FAULT_QUEUE) {
        bridge->stats.checks_failed++;
        return FALSE;
    }
    fault->held[fault->held_count++] = *record;
    return TRUE;
}

static void fault_orphans(struct AgentCognitive *bridge)
{
    struct CogFault *fault = &bridge->fault;
    if (fault->script != R1_ORPHAN || fault->orphans_submitted || !fault->session)
        return;
    fault->orphans_submitted = TRUE;
    fault->orphan_input = 1;
    const struct InfTensor input = {.info = bridge->input, .data = &fault->orphan_input,
                                    .capacity = bridge->input.bytes};
    const struct InfRequest request = {.size = sizeof(request), .ticks = 400, .input = &input};
    for (ULONG i = 0; i < 2; ++i)
        if (InfSubmitA(bridge->inference, fault->session, INF_ASYNC_ADVANCE, &request,
                       &fault->orphans[i]) != INF_OK)
            bridge->stats.checks_failed++;
    const struct InfAsyncStatus early = {.id = fault->orphans[1], .phase = INF_ASYNC_QUEUED,
                                         .status = INF_BUSY};
    fault_enqueue(bridge, &early);
}
#endif

static LONG get_completion(struct AgentCognitive *bridge, struct InfAsyncStatus *record)
{
#ifndef AGENTS_TEST_ALLOCATOR
    return InfGetCompletion(bridge->inference, record);
#else
    struct CogFault *fault = &bridge->fault;
    fault_orphans(bridge);
    for (;;) {
        if (fault->queued) {
            *record = fault->queue[0];
            for (ULONG i = 1; i < fault->queued; ++i)
                fault->queue[i - 1] = fault->queue[i];
            fault->queued--;
            return INF_OK;
        }
        LONG status = InfGetCompletion(bridge->inference, record);
        if (status != INF_OK || !fault->script)
            return status;
        const ULONG n = ++fault->records;
        switch (fault->script) {
        case R1_STRAY:
            if (n == 1) {
                /* Same slot, another generation, delivered first. */
                struct InfAsyncStatus stale = *record;
                stale.id.generation += 1000;
                fault_enqueue(bridge, record);
                *record = stale;
            }
            return status;
        case R1_DUPLICATE:
            if (n == 1)
                fault_enqueue(bridge, record);
            return status;
        case R1_PHASE:
            if (n == 1)
                record->phase = INF_ASYNC_RUNNING;
            return status;
        case R1_MISROUTE:
            for (ULONG i = 0; n == 1 && i < COG_SLOTS; ++i) {
                const struct CogOperation *other = &bridge->slots[i];
                if (other->phase == COG_NATIVE && !same_key(&other->native, &record->id)) {
                    record->id = other->native;
                    fault->lie_key = other->native; /* its next poll reports running */
                    fault->lie_running = TRUE;
                    break;
                }
            }
            return status;
        case R1_DROP:
            if (n == 1)
                continue;
            return status;
        case R1_VANISH:
            if (n == 1)
                continue;
            return status;
        case R1_HOLD:
            if (n == 1 && fault_hold(bridge, record))
                continue;
            return status;
        case R1_EXHAUST:
            if (fault_hold(bridge, record))
                continue;
            return status;
        case R1_ORPHAN:
            if (fault->orphans_submitted && same_key(&record->id, &fault->orphans[1]) &&
                fault_hold(bridge, record))
                continue;
            return status;
        }
        return status;
    }
#endif
}

static LONG poll_request(struct AgentCognitive *bridge, const struct InfRequestID *id,
                         struct InfAsyncStatus *status)
{
    LONG result = InfPollRequest(bridge->inference, id, status);
#ifdef AGENTS_TEST_ALLOCATOR
    struct CogFault *fault = &bridge->fault;
    for (ULONG i = 0; fault->script == R1_VANISH && !fault->vanish_armed && i < COG_SLOTS; ++i) {
        if (bridge->slots[i].phase == COG_NATIVE && same_key(&bridge->slots[i].native, id)) {
            fault->vanish = *id; /* the first operation polled: once terminal, polls fail */
            fault->vanish_set = fault->vanish_armed = TRUE;
        }
    }
    if (result == INF_OK && fault->lie_running && same_key(id, &fault->lie_key)) {
        fault->lie_running = FALSE;
        status->phase = INF_ASYNC_RUNNING;
        status->status = INF_BUSY;
    } else if (result == INF_OK && fault->vanish_set && same_key(id, &fault->vanish) &&
               status->phase == INF_ASYNC_TERMINAL) {
        fault->lies++; /* until the fault client ends it */
        result = INF_INVALID;
    }
#endif
    return result;
}

/* D3 acknowledges only the key of an operation it is finishing, or a key
 * no live D3 operation holds. inference.library replies an envelope only
 * for an exact {slot, generation} whose record this context dequeued.
 */
static LONG ack_completion(struct AgentCognitive *bridge, const struct InfRequestID *id)
{
#ifdef AGENTS_TEST_ALLOCATOR
    struct CogFault *fault = &bridge->fault;
    for (ULONG i = 0; i < fault->held_count; ++i) {
        if (same_key(&fault->held[i].id, id)) {
            bridge->stats.refused++; /* held by the wrapper: not borrowed by D3 */
            return INF_INVALID;
        }
    }
    for (ULONG i = 0; i < COG_SLOTS; ++i) {
        const struct CogOperation *op = &bridge->slots[i];
        if (op->phase == COG_NATIVE && same_key(&op->native, id) && !op->finishing)
            bridge->stats.checks_failed++;
    }
#endif
    LONG status = InfAckCompletion(bridge->inference, id);
    if (status == INF_OK)
        bridge->stats.acknowledged++;
    else
        bridge->stats.refused++;
    return status;
}

static struct CogEntry *table_find(struct AgentCognitive *bridge, const struct InfRequestID *id)
{
    for (ULONG i = 0; i < COG_TABLE; ++i)
        if (bridge->table[i].kind != COG_ENTRY_FREE && same_key(&bridge->table[i].key, id))
            return &bridge->table[i];
    return NULL;
}

static ULONG table_count(const struct AgentCognitive *bridge, ULONG kind)
{
    ULONG count = 0;
    for (ULONG i = 0; i < COG_TABLE; ++i)
        count += kind ? bridge->table[i].kind == kind : bridge->table[i].kind != COG_ENTRY_FREE;
    return count;
}

/* R-3: stop admitting work and cancel what is native; operations finish
 * through their records or at a reconciliation boundary. Ownership is
 * unchanged until close.
 */
static void disable(struct AgentCognitive *bridge, ULONG reason, BOOL report)
{
    if (bridge->disabled)
        return;
    bridge->disabled = TRUE;
    bridge->transition = report;
    bridge->stats.state = AGENT_COG_DISABLED;
    bridge->stats.reason = reason;
    for (ULONG i = 0; i < COG_SLOTS; ++i) {
        struct CogOperation *op = &bridge->slots[i];
        if (op->phase == COG_NATIVE && !op->settled)
            InfCancel(bridge->inference, &op->native);
    }
}

static void track(struct AgentCognitive *bridge, const struct InfRequestID *id, ULONG kind, BOOL acked)
{
    struct CogEntry *entry = table_find(bridge, id);
    for (ULONG i = 0; !entry && i < COG_TABLE; ++i)
        if (bridge->table[i].kind == COG_ENTRY_FREE)
            entry = &bridge->table[i];
    if (!entry) {
        bridge->stats.untracked++;
        disable(bridge, AGENT_COG_REASON_TABLE, TRUE);
        return;
    }
    *entry = (struct CogEntry){.key = *id, .kind = kind, .acked = acked};
}

/* A terminal native request outside the operation slots: return its
 * receipt and handle. An unacknowledged receipt becomes residue.
 */
static void release_untracked(struct AgentCognitive *bridge, const struct InfRequestID *id,
                              struct CogEntry *entry)
{
    BOOL acked = entry && entry->acked;
    if (!acked)
        acked = ack_completion(bridge, id) == INF_OK;
    InfReleaseRequest(bridge->inference, id);
    if (entry)
        entry->kind = COG_ENTRY_FREE;
    if (!acked)
        track(bridge, id, COG_ENTRY_RESIDUE, FALSE);
}

static void finish(struct CogOperation *op, enum AgentEffect effect)
{
    struct AgentPacket *packet = op->packet;
    packet->effect = effect;
    packet->value = (LONG)op->command;
    op->packet = NULL;
    op->effect = effect;
    op->phase = COG_DONE;
    ReplyMsg(&packet->message);
}

static void start(struct AgentCognitive *bridge, struct CogOperation *op, struct AgentPacket *packet)
{
    op->packet = packet;
    op->reply = packet->message.mn_ReplyPort;
    if (bridge->mode == AGENT_COG_GENERATION) {
        struct InfGeneration request = {sizeof(request), op->prompt, op->prompt_bytes, op->tokens};
        op->status = InfSubmitGenerationA(bridge->inference, op->binding->session, &request, &op->native);
    } else {
        const struct InfTensor input = {.info = bridge->input, .data = op->input,
                                        .capacity = bridge->input.bytes};
        const struct InfRequest request = {.size = sizeof(request), .ticks = op->ticks, .input = &input,
                                           .flags = op->reward ? INF_REQUEST_REWARD : 0,
                                           .reward = op->reward_value, .learning_rate = op->learning_rate};
        op->status = InfSubmitA(bridge->inference, op->binding->session, INF_ASYNC_ADVANCE,
                                &request, &op->native);
    }
    if (op->status == INF_OK)
        op->phase = COG_NATIVE;
    else
        finish(op, AGENT_EFFECT_ABSENT);
}

static LONG handoff(struct AgentCognitive *bridge, struct AgentPacket *packet)
{
    for (ULONG i = 0; i < COG_SLOTS; ++i) {
        struct CogOperation *op = &bridge->slots[i];
        if (packet->kind == AGENT_WORK && op->phase == COG_QUEUED &&
            op->operation == packet->id && op->command == (ULONG)packet->action.argument &&
            packet->action.capability == op->binding->policy.agent.capability) {
            struct AgentAsyncResult state;
            LONG status = AgentAsyncInspect(bridge->agents, op->operation, &state);
            /* D2 lets the caller release an already cancelled outcome
             * before the provider's packet returns.
             */
            if (status == AGENT_INVALID || bridge->disabled ||
                (status == AGENT_OK && state.outcome == AGENT_CANCELLED)) {
                op->packet = packet;
                op->status = INF_CANCELED;
                finish(op, AGENT_EFFECT_ABSENT);
            } else if (status != AGENT_OK) {
                op->packet = packet;
                op->status = INF_EXECUTION_FAILED;
                finish(op, AGENT_EFFECT_ABSENT);
            } else {
                start(bridge, op, packet);
            }
            return AGENT_OK;
        }
        if (packet->kind == AGENT_CANCEL && op->phase == COG_NATIVE &&
            op->operation == packet->id && op->reply == packet->message.mn_ReplyPort) {
#ifdef AGENTS_TEST_ALLOCATOR
            op->cancel_requested = TRUE;
#endif
            LONG native = InfCancel(bridge->inference, &op->native);
            ReplyMsg(&packet->message);
            return native == INF_OK ? AGENT_OK : AGENT_FAILED_UNKNOWN_EFFECT;
        }
    }
    /* A cancel can arrive after work was returned to the agent port. */
    if (packet->kind == AGENT_CANCEL) {
        ReplyMsg(&packet->message);
        return AGENT_OK;
    }
    packet->effect = AGENT_EFFECT_UNKNOWN;
    ReplyMsg(&packet->message);
    return AGENT_INVALID;
}

static LONG save_piece(struct AgentCognitive *bridge, struct CogOperation *op, BOOL hold)
{
    if (op->held_sequence) {
        if (!hold) {
            if (InfAckPartial(bridge->inference, &op->native, op->held_sequence) != INF_OK)
                return AGENT_FAILED_UNKNOWN_EFFECT;
            op->held_sequence = 0;
        }
        return AGENT_OK;
    }
    struct CogPiece piece;
    LONG native = InfGetPartial(bridge->inference, &op->native, &piece.info,
                                piece.bytes, sizeof(piece.bytes));
    if (native == INF_EMPTY)
        return AGENT_OK;
    if (native != INF_OK || !cog_copy_piece(op->pieces, &op->piece_count, op->tokens, &piece))
        return AGENT_FAILED_UNKNOWN_EFFECT;
    op->held_sequence = piece.info.sequence;
    if (!hold) {
        if (InfAckPartial(bridge->inference, &op->native, op->held_sequence) != INF_OK)
            return AGENT_FAILED_UNKNOWN_EFFECT;
        op->held_sequence = 0;
    }
    return AGENT_OK;
}

/* Finish a settled operation: all pieces copied, the result read, the
 * receipt returned and the handle released before the D2 packet is
 * replied. Effects come from the terminal poll snapshot.
 */
static LONG settle(struct AgentCognitive *bridge, struct CogOperation *op)
{
    if (bridge->mode == AGENT_COG_GENERATION) {
        if (InfGetLastSequence(bridge->inference, &op->native, &op->last_sequence) != INF_OK)
            return AGENT_FAILED_UNKNOWN_EFFECT;
        if (op->held_sequence || op->piece_count < op->last_sequence)
            return AGENT_OK;
        if (op->piece_count != op->last_sequence)
            return AGENT_FAILED_UNKNOWN_EFFECT;
    } else if (op->polled.status == INF_OK) {
        op->result_bytes = op->polled.result_bytes;
        if (op->result_bytes != bridge->output.bytes || op->result_bytes > sizeof(op->result) ||
            InfCopyResult(bridge->inference, &op->native, op->result, sizeof(op->result)) != INF_OK)
            return AGENT_FAILED_UNKNOWN_EFFECT;
    }
#ifdef AGENTS_TEST_ALLOCATOR
    op->finishing = TRUE;
#endif
    const BOOL acked = ack_completion(bridge, &op->native) == INF_OK;
    if (InfReleaseRequest(bridge->inference, &op->native) != INF_OK)
        return AGENT_FAILED_UNKNOWN_EFFECT;
    if (!op->accepted) {
        op->d3_flags |= AGENT_COG_FLAG_RECOVERED;
        bridge->stats.recovered++;
    }
    if (!acked)
        track(bridge, &op->native, COG_ENTRY_RESIDUE, FALSE);
    op->status = op->polled.status;
    enum AgentEffect effect = AGENT_EFFECT_UNKNOWN;
    if (op->status == INF_OK || (op->status == INF_CANCELED &&
        (op->polled.flags & INF_ASYNC_EFFECTS_COMMITTED)))
        effect = AGENT_EFFECT_APPLIED;
    else if (op->status == INF_CANCELED || op->status == INF_INVALID ||
             op->status == INF_UNSUPPORTED)
        effect = AGENT_EFFECT_ABSENT;
    finish(op, effect);
    return AGENT_OK;
}

/* The library did not confirm a request D3 holds: the effect is unknown.
 * D3 stops touching it but keeps the key, since the request may still
 * exist; a later terminal poll releases it.
 */
static void unconfirmed(struct AgentCognitive *bridge, struct CogOperation *op)
{
    op->status = INF_INVALID;
    op->d3_flags |= AGENT_COG_FLAG_UNCONFIRMED;
    bridge->stats.unconfirmed++;
    track(bridge, &op->native, COG_ENTRY_PENDING, FALSE);
    finish(op, AGENT_EFFECT_UNKNOWN);
}

static struct CogOperation *native_operation(struct AgentCognitive *bridge, const struct InfRequestID *id)
{
    for (ULONG i = 0; i < COG_SLOTS; ++i)
        if (bridge->slots[i].phase == COG_NATIVE && same_key(&bridge->slots[i].native, id))
            return &bridge->slots[i];
    return NULL;
}

/* Classify one record before any action. Only a record whose phase is
 * terminal and whose operation's poll agrees is accepted; a refused
 * record is never acknowledged under the operation's key.
 */
static void classify(struct AgentCognitive *bridge, const struct InfAsyncStatus *record)
{
    struct AgentCognitiveAccounting *stats = &bridge->stats;
    struct InfAsyncStatus now;
    struct CogOperation *op = native_operation(bridge, &record->id);
    if (op) {
        if (op->accepted) {
            stats->duplicate++;
        } else if (record->phase == INF_ASYNC_TERMINAL &&
                   poll_request(bridge, &op->native, &now) == INF_OK &&
                   now.phase == INF_ASYNC_TERMINAL && now.status == record->status) {
            op->polled = now;
            op->settled = op->accepted = TRUE;
        } else {
            stats->mismatched++;
        }
        return;
    }
    struct CogEntry *entry = table_find(bridge, &record->id);
    if (poll_request(bridge, &record->id, &now) != INF_OK) {
        /* No live handle: D3 reads nothing of it, so its receipt can go. */
        const BOOL acked = !(entry && entry->acked) &&
            ack_completion(bridge, &record->id) == INF_OK;
        if (entry && entry->kind == COG_ENTRY_RESIDUE && acked) {
            entry->kind = COG_ENTRY_FREE;
            stats->healed++;
        } else {
            if (entry && acked)
                entry->acked = TRUE;
            stats->stray++;
        }
        return;
    }
    stats->orphan++;
    if (now.phase == INF_ASYNC_TERMINAL)
        release_untracked(bridge, &record->id, entry);
    else if (!entry)
        track(bridge, &record->id, COG_ENTRY_PENDING, FALSE);
}

static BOOL terminal_now(struct AgentCognitive *bridge, const struct InfRequestID *id)
{
    struct InfAsyncStatus now;
    return poll_request(bridge, id, &now) == INF_OK && now.phase == INF_ASYNC_TERMINAL;
}

LONG agent_cognitive_pump(struct AgentCognitive *bridge)
{
    if (!owner(bridge))
        return AGENT_WRONG_TASK;
    if (bridge->close_failed || !bridge->inference)
        return AGENT_OK; /* D2 can still service other providers. */
    /* Up to one work and one cancel packet per reserved slot. */
    for (ULONG i = 0; i < 2 * COG_SLOTS; ++i) {
        struct AgentPacket *packet = (struct AgentPacket *)GetMsg(bridge->port);
        if (!packet)
            break;
        LONG result = handoff(bridge, packet);
        if (result != AGENT_OK)
            return result;
    }
    for (ULONG i = 0; i < COG_SLOTS; ++i) {
        struct CogOperation *op = &bridge->slots[i];
        if (op->phase == COG_NATIVE && bridge->mode == AGENT_COG_GENERATION) {
            BOOL hold = FALSE;
#ifdef AGENTS_TEST_ALLOCATOR
            hold = op->binding->hold_first_piece && !op->cancel_requested;
#endif
            LONG result = save_piece(bridge, op, hold);
            if (result != AGENT_OK)
                return result;
        }
    }
    /* Reconciliation boundary, step 1: poll before draining. A terminal
     * phase becomes visible only after its record was posted (both under
     * the v4 worker gate), so a record missing after the drain below is
     * not merely delayed in the queue.
     */
    for (ULONG i = 0; i < COG_SLOTS; ++i) {
        struct CogOperation *op = &bridge->slots[i];
        struct InfAsyncStatus now;
        if (op->phase != COG_NATIVE || op->settled)
            continue;
        op->unconfirmed = poll_request(bridge, &op->native, &now) != INF_OK;
        if (!op->unconfirmed && now.phase == INF_ASYNC_TERMINAL) {
            op->polled = now;
            op->settled = TRUE;
        }
    }
    for (ULONG i = 0; i < COG_TABLE; ++i) {
        struct CogEntry *entry = &bridge->table[i];
        entry->terminal = entry->kind == COG_ENTRY_PENDING && terminal_now(bridge, &entry->key);
    }
    /* Step 2: drain to empty, classifying every record. */
    BOOL empty = FALSE;
    for (ULONG i = 0; i < COG_DRAIN && !empty; ++i) {
        struct InfAsyncStatus record;
        LONG native = get_completion(bridge, &record);
        if (native == INF_EMPTY) {
            empty = TRUE;
        } else if (native != INF_OK) {
            disable(bridge, AGENT_COG_REASON_LIBRARY, TRUE);
            break;
        } else {
            classify(bridge, &record);
        }
    }
    /* Step 3: only at the boundary, finish what settled. */
    BOOL more = !empty;
    for (ULONG i = 0; empty && i < COG_SLOTS; ++i) {
        struct CogOperation *op = &bridge->slots[i];
        if (op->phase != COG_NATIVE)
            continue;
        if (op->settled) {
            LONG result = settle(bridge, op);
            if (result != AGENT_OK)
                return result;
            more |= op->phase == COG_NATIVE && !op->held_sequence;
        } else if (op->unconfirmed) {
            unconfirmed(bridge, op);
        }
    }
    for (ULONG i = 0; empty && i < COG_TABLE; ++i) {
        struct CogEntry *entry = &bridge->table[i];
        if (entry->kind == COG_ENTRY_PENDING && entry->terminal)
            release_untracked(bridge, &entry->key, entry);
    }
    /* A request that became terminal after step 1 whose record was
     * consumed without settling it gets no further signal: pump again.
     * So does one the library no longer confirms, to finish it as such.
     */
    for (ULONG i = 0; !more && i < COG_SLOTS; ++i) {
        struct CogOperation *op = &bridge->slots[i];
        struct InfAsyncStatus now;
        more = op->phase == COG_NATIVE && !op->settled &&
            (poll_request(bridge, &op->native, &now) != INF_OK || now.phase == INF_ASYNC_TERMINAL);
    }
    for (ULONG i = 0; !more && i < COG_TABLE; ++i) {
        const struct CogEntry *entry = &bridge->table[i];
        more = entry->kind == COG_ENTRY_PENDING && terminal_now(bridge, &entry->key);
    }
    if (bridge->transition) {
        bridge->transition = FALSE;
        return AGENT_FAILED_UNKNOWN_EFFECT;
    }
    return more ? AGENT_MORE : AGENT_OK;
}


static BOOL backend(struct AgentCognitive *bridge)
{
    ULONG required = bridge->mode == AGENT_COG_GENERATION ? INF_CAP_GENERATE :
        INF_CAP_ADVANCE | INF_CAP_REWARD | INF_CAP_LEARNING;
    struct InfBackendInfo info;
    for (ULONG i = 0; InfGetBackendInfo(i, &info) == INF_OK; ++i) {
        if ((info.capabilities & required) == required) {
            bridge->max_ticks = info.max_ticks;
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL vector(const struct InfTensorInfo *info)
{
    return info->element == INF_ELEMENT_FP64 && info->layout == INF_LAYOUT_VECTOR &&
        info->rank == 1 && info->dimensions[0] && info->dimensions[0] <= COG_VECTOR &&
        info->bytes == info->dimensions[0] * sizeof(double);
}

LONG AgentCogOpen(struct AgentAsync *agents, const struct AgentCognitiveModel *model,
                  struct AgentCognitive **out)
{
    if (!out)
        return AGENT_INVALID;
    *out = NULL;
    if (!agents || !model ||
        (model->mode == AGENT_COG_GENERATION && !model->path) ||
        (model->mode == AGENT_COG_TEMPORAL && (!model->artifact || !model->artifact_bytes)) ||
        (model->mode != AGENT_COG_GENERATION && model->mode != AGENT_COG_TEMPORAL))
        return AGENT_INVALID;

    LONG result = agent_async_cognition_access(agents);
    if (result != AGENT_OK)
        return result;
    /* Ordinary agent creation never reaches this opt-in path. */
    struct Library *base = OpenLibrary((CONST_STRPTR)"inference.library", INF_E4_VERSION);
    if (!base)
        return AGENT_COG_UNAVAILABLE;
    ULONG bytes = sizeof(struct AgentCognitive);
    if (model->mode == AGENT_COG_GENERATION)
        bytes += COG_SLOTS * COG_PIECES * sizeof(struct CogPiece);
    struct AgentCognitive *bridge = AllocVec(bytes, MEMF_ANY | MEMF_CLEAR);
    if (!bridge) {
        CloseLibrary(base);
        return AGENT_NO_MEMORY;
    }
    bridge->owner = FindTask(NULL);
    bridge->stats.capacity = COG_TABLE;
    bridge->agents = agents;
    bridge->mode = model->mode;
    bridge->base = base;
    result = agent_async_attach_cognition(agents, bridge);
    if (result != AGENT_OK)
        goto free_bridge;
    result = AGENT_COG_UNSUPPORTED;
    if (!backend(bridge))
        goto detach;

    LONG native = model->mode == AGENT_COG_GENERATION ?
        InfLoadModelFile(INF_BACKEND_LLAMA_CPU, INF_FORMAT_GGUF_V3, model->path, &bridge->model) :
        InfLoadModel(INF_BACKEND_SNN_CPU, INF_FORMAT_LIF_BINARY64, model->artifact,
                     model->artifact_bytes, &bridge->model, NULL);
    if (native != INF_OK) {
        result = native == INF_NO_MEMORY ? AGENT_NO_MEMORY :
            native == INF_BUSY ? AGENT_BUSY : AGENT_COG_ARTIFACT;
        goto detach;
    }
    if (bridge->mode == AGENT_COG_TEMPORAL &&
        (InfGetTensorInfo(bridge->model, INF_INPUT, &bridge->input) != INF_OK ||
         InfGetTensorInfo(bridge->model, INF_OUTPUT, &bridge->output) != INF_OK ||
         !vector(&bridge->input) || !vector(&bridge->output))) {
        result = AGENT_COG_UNSUPPORTED;
        goto release_model;
    }
    bridge->port = CreateMsgPort();
    if (!bridge->port) {
        result = AGENT_NO_MEMORY;
        goto release_model;
    }
    result = AgentAsyncBind(agents, bridge->port, COG_SLOTS);
    if (result != AGENT_OK)
        goto delete_port;
    native = InfCreateContext(&bridge->inference);
    if (native != INF_OK) {
        result = native == INF_BUSY ? AGENT_BUSY :
            native == INF_NO_MEMORY ? AGENT_NO_MEMORY : AGENT_COG_UNSUPPORTED;
        AgentAsyncBind(agents, bridge->port, 0);
        goto delete_port;
    }
    *out = bridge;
    return AGENT_OK;

delete_port:
    DeleteMsgPort(bridge->port);
release_model:
    InfReleaseModel(bridge->model);
detach:
    agent_async_attach_cognition(agents, NULL);
free_bridge:
    CloseLibrary(base);
    FreeVec(bridge);
    return result;
}

LONG AgentCogClose(struct AgentCognitive *bridge)
{
    if (!owner(bridge))
        return AGENT_WRONG_TASK;
    if (bridge->bindings)
        return AGENT_BUSY;
    if (bridge->close_failed)
        return AGENT_FAILED_UNKNOWN_EFFECT;
    LONG result = agent_async_cognition_access(bridge->agents);
    if (result != AGENT_OK)
        return result;
    if (bridge->inference) {
        /* A busy native close stops admission for good, so it is not used
         * to probe: known residue or pending requests refuse close first,
         * keeping the component usable (R-2a).
         */
        if (!bridge->disabled && table_count(bridge, 0))
            return AGENT_BUSY;
        LONG status = InfCloseContext(bridge->inference);
        if (status == INF_BUSY) {
            disable(bridge, AGENT_COG_REASON_CLOSE, FALSE);
            return AGENT_BUSY;
        }
        if (status != INF_OK) {
            /* A failed join leaves native context lifetime uncertain. */
            bridge->close_failed = TRUE;
            return AGENT_FAILED_UNKNOWN_EFFECT;
        }
        bridge->inference = NULL;
    }
    if (bridge->model) {
        if (InfReleaseModel(bridge->model) != INF_OK)
            return AGENT_BUSY;
        bridge->model = NULL;
    }
    result = AgentAsyncBind(bridge->agents, bridge->port, 0);
    if (result != AGENT_OK)
        return result;
    agent_async_attach_cognition(bridge->agents, NULL);
    DeleteMsgPort(bridge->port);
    CloseLibrary(bridge->base);
    FreeVec(bridge);
    return AGENT_OK;
}

static enum AgentDecision cognitive_decide(APTR data, const struct AgentObservation *command_obs,
                                           struct AgentAction *action)
{
    struct AgentCognitiveBinding *binding = data;
    struct CogOperation *op = command(binding, command_obs->value);
    if (!op)
        return AGENT_BAD_OBSERVATION;
    const struct AgentConfig *app = &binding->policy.agent;
    enum AgentDecision decision = app->decide(app->strategy_context, &op->observation, &op->proposal);
    if (decision == AGENT_PROPOSE)
        *action = (struct AgentAction){op->proposal.capability, command_obs->value};
    return decision;
}

static BOOL cognitive_validate(APTR data, const struct AgentAction *action)
{
    struct AgentCognitiveBinding *binding = data;
    const struct CogOperation *op = command(binding, action->argument);
    const struct AgentConfig *app = &binding->policy.agent;
    return op && app->validate(app->capability_context, &op->proposal);
}

static BOOL cognitive_authorize(APTR data, const struct AgentAction *action)
{
    struct AgentCognitiveBinding *binding = data;
    const struct CogOperation *op = command(binding, action->argument);
    const struct AgentConfig *app = &binding->policy.agent;
    return op && app->authorize(app->capability_context, &op->proposal) &&
        (!op->reward || (binding->policy.authorize_reward &&
         binding->policy.authorize_reward(app->capability_context, op->reward_value,
                                           op->learning_rate)));
}

LONG AgentCogBind(struct AgentCognitive *bridge, const struct AgentCognitivePolicy *policy,
                  struct AgentCognitiveBinding **out)
{
    if (!out)
        return AGENT_INVALID;
    *out = NULL;
#ifdef AGENTS_TEST_ALLOCATOR
    const BOOL flags_valid = policy && policy->agent.flags <= R1_SCRIPTS;
#else
    const BOOL flags_valid = policy && !policy->agent.flags;
#endif
    if (!owner(bridge) || bridge->close_failed || !bridge->inference || !policy || !policy->agent.decide ||
        !policy->agent.validate || !policy->agent.authorize || !flags_valid ||
        !policy->agent.capability)
        return AGENT_INVALID;
    if (bridge->disabled)
        return AGENT_COG_UNAVAILABLE;
    if (bridge->bindings >= COG_SLOTS)
        return AGENT_FULL;
    LONG result = agent_async_cognition_access(bridge->agents);
    if (result != AGENT_OK)
        return result;
    struct AgentCognitiveBinding *binding = AllocVec(sizeof(*binding), MEMF_ANY | MEMF_CLEAR);
    if (!binding)
        return AGENT_NO_MEMORY;
    binding->bridge = bridge;
    binding->policy = *policy;
#ifdef AGENTS_TEST_ALLOCATOR
    binding->hold_first_piece = bridge->bindings == 0 && !policy->agent.flags;
#endif
    LONG status = InfCreateSession(bridge->model, &binding->session, NULL);
    if (status != INF_OK) {
        FreeVec(binding);
        return status == INF_BUSY ? AGENT_BUSY : status == INF_NO_MEMORY ?
            AGENT_NO_MEMORY : AGENT_FAILED_NO_EFFECT;
    }
    struct AgentConfig config = {.objective = policy->agent.objective, .decide = cognitive_decide,
        .strategy_context = binding, .capability = policy->agent.capability,
        .validate = cognitive_validate, .authorize = cognitive_authorize, .capability_context = binding};
    result = AgentAsyncCreate(bridge->agents, bridge->port, &config, 1, &binding->agent);
    if (result != AGENT_OK) {
        InfReleaseSession(binding->session);
        FreeVec(binding);
        return result;
    }
#ifdef AGENTS_TEST_ALLOCATOR
    if (policy->agent.flags && !bridge->fault.script) {
        bridge->fault.script = policy->agent.flags;
        bridge->fault.session = binding->session;
    }
#endif
    bridge->bindings++;
    *out = binding;
    return AGENT_OK;
}

LONG AgentCogUnbind(struct AgentCognitiveBinding *binding)
{
    if (!binding || !owner(binding->bridge))
        return AGENT_WRONG_TASK;
    struct AgentCognitive *bridge = binding->bridge;
    for (ULONG i = 0; i < COG_SLOTS; ++i)
        if (bridge->slots[i].binding == binding)
            return AGENT_BUSY;
    if (binding->agent) {
        LONG result = AgentAsyncEnd(binding->agent, TRUE);
        if (result != AGENT_OK)
            return result;
        binding->agent = NULL;
    }
    if (InfReleaseSession(binding->session) != INF_OK)
        return AGENT_BUSY;
    bridge->bindings--;
    FreeVec(binding);
    return AGENT_OK;
}

static BOOL valid_request(const struct AgentCognitive *bridge, const struct AgentCognitiveRequest *req)
{
    if (bridge->mode == AGENT_COG_GENERATION) {
        if (!req->fragments || !req->fragment_count || req->fragment_count > COG_FRAGMENTS ||
            !req->tokens || req->tokens > COG_PIECES || req->reward || req->inputs)
            return FALSE;
        ULONG total = 0;
        for (ULONG i = 0; i < req->fragment_count; ++i) {
            const struct AgentCognitiveFragment *fragment = &req->fragments[i];
            if (!fragment->bytes || !fragment->source || !fragment->length ||
                fragment->length > COG_PROMPT_BYTES - total)
                return FALSE;
            total += fragment->length;
        }
        return TRUE;
    }
    if (!req->inputs || req->input_count != bridge->input.dimensions[0] ||
        !req->ticks || req->ticks > bridge->max_ticks || req->fragments)
        return FALSE;
    if (req->reward && (!(req->reward_value >= -1 && req->reward_value <= 1) ||
                        !(req->learning_rate >= 0 && req->learning_rate <= 1)))
        return FALSE;
    for (ULONG i = 0; i < req->input_count; ++i)
        if (!(req->inputs[i] >= 0 && req->inputs[i] <= 1))
            return FALSE;
    return TRUE;
}

LONG AgentCogSubmit(struct AgentCognitiveBinding *binding, const struct AgentCognitiveRequest *req,
                    ULONG *id)
{
    if (!id)
        return AGENT_INVALID;
    *id = 0;
    if (!binding || !owner(binding->bridge) || !req || !binding->agent ||
        !valid_request(binding->bridge, req))
        return AGENT_INVALID;
    if (binding->bridge->disabled)
        return AGENT_COG_UNAVAILABLE;
    struct CogOperation *op;
    LONG status = reserve(binding, &op);
    if (status != AGENT_OK)
        return status;
    op->observation = req->observation;
    if (binding->bridge->mode == AGENT_COG_GENERATION) {
        for (ULONG i = 0; i < req->fragment_count; ++i) {
            const struct AgentCognitiveFragment *part = &req->fragments[i];
            op->origins[i] = (struct AgentCognitiveOrigin){part->source, part->observation,
                                                          op->prompt_bytes, part->length};
            CopyMem(part->bytes, op->prompt + op->prompt_bytes, part->length);
            op->prompt_bytes += part->length;
        }
        op->origin_count = req->fragment_count;
        op->tokens = req->tokens;
    } else {
        CopyMem(req->inputs, op->input, binding->bridge->input.bytes);
        op->ticks = req->ticks;
        op->reward = req->reward;
        op->reward_value = req->reward_value;
        op->learning_rate = req->learning_rate;
    }
    struct AgentObservation command_obs = {COG_CAPABILITY, op->command};
    status = AgentAsyncSubmit(binding->agent, &command_obs, &op->operation);
    if (status != AGENT_PENDING) {
        *op = (struct CogOperation){0};
        return status;
    }
    op->phase = COG_QUEUED;
    *id = op->operation;
    return AGENT_PENDING;
}

static struct CogOperation *find_operation(struct AgentCognitive *bridge, ULONG id)
{
    if (id)
        for (ULONG i = 0; i < COG_SLOTS; ++i)
            if (bridge->slots[i].operation == id)
                return &bridge->slots[i];
    return NULL;
}

LONG AgentCogRead(struct AgentCognitive *bridge, ULONG id, struct AgentCognitiveResult *out)
{
    if (!owner(bridge))
        return AGENT_WRONG_TASK;
    struct CogOperation *op = find_operation(bridge, id);
    if (!op || !out)
        return AGENT_INVALID;

    CONST_APTR data = op->result;
    out->bytes = op->result_bytes;
    out->token = 0;
    out->available_pieces = op->piece_count;
    out->last_sequence = op->last_sequence;
    out->native_status = op->phase == COG_DONE ? op->status : INF_BUSY;
    out->native_flags = op->polled.flags | op->d3_flags;
    out->effect = op->effect;
    out->terminal = op->phase == COG_DONE;
    out->origin_count = op->origin_count;
    CopyMem(op->origins, out->origins, op->origin_count * sizeof(op->origins[0]));
    if (out->sequence) {
        if (bridge->mode != AGENT_COG_GENERATION)
            return AGENT_INVALID;
        if (out->sequence > op->piece_count)
            return AGENT_EMPTY;
        const struct CogPiece *piece = &op->pieces[out->sequence - 1];
        out->bytes = piece->info.bytes;
        out->token = piece->info.element_id;
        data = piece->bytes;
    }
    if (out->data && out->bytes) {
        if (out->capacity < out->bytes)
            return AGENT_INVALID;
        CopyMem(data, out->data, out->bytes);
    }
    return AGENT_OK;
}

LONG AgentCogRelease(struct AgentCognitive *bridge, ULONG id)
{
    if (!owner(bridge))
        return AGENT_WRONG_TASK;
    struct CogOperation *op = find_operation(bridge, id);
    if (!op)
        return AGENT_INVALID;
    if (op->phase != COG_DONE)
        return AGENT_BUSY;
    struct AgentAsyncResult state;
    LONG result = AgentAsyncInspect(bridge->agents, id, &state);
    if (result == AGENT_OK) {
        if (!state.quiescent)
            return AGENT_BUSY;
        result = AgentAsyncRelease(bridge->agents, id);
        if (result != AGENT_OK)
            return result;
    } else if (result != AGENT_INVALID) {
        return result;
    }
    /* A separately released D2 result has no remaining typed reader.
     * All v4 receipts and the work packet were returned before COG_DONE.
     */
    *op = (struct CogOperation){0};
    return AGENT_OK;
}

LONG AgentCogAccounting(struct AgentCognitive *bridge, struct AgentCognitiveAccounting *out)
{
    if (!owner(bridge))
        return AGENT_WRONG_TASK;
#ifdef AGENTS_TEST_ALLOCATOR
    if (!out) {
        /* Fault stage: deliver every held record late, in order. */
        struct CogFault *fault = &bridge->fault;
        for (ULONG i = 0; i < fault->held_count; ++i)
            fault_enqueue(bridge, &fault->held[i]);
        fault->held_count = 0;
        fault->vanish_set = FALSE;
        return AGENT_OK;
    }
#endif
    if (!out || out->size < 3 * sizeof(ULONG))
        return AGENT_INVALID;
    struct AgentCognitiveAccounting now = bridge->stats;
    now.residue = table_count(bridge, COG_ENTRY_RESIDUE);
    now.pending = table_count(bridge, 0);
    now.size = out->size < sizeof(now) ? out->size : sizeof(now);
    CopyMem(&now, out, now.size);
    return AGENT_OK;
}

ULONG agent_cognitive_signal(const struct AgentCognitive *bridge)
{
    return (bridge->inference && !bridge->close_failed ? InfCompletionSignal(bridge->inference) : 0) |
        (1UL << bridge->port->mp_SigBit);
}
