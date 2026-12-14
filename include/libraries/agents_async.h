#ifndef LIBRARIES_AGENTS_ASYNC_H
#define LIBRARIES_AGENTS_ASYNC_H

#include <exec/ports.h>
#include <libraries/agents.h>

struct AgentAsync;
struct AgentSubscription;

enum AgentAsyncCode {
    AGENT_PENDING = 32,
    AGENT_CANCELLED,
    AGENT_TOO_LATE,
    AGENT_FULL,
    AGENT_MORE,
    AGENT_EMPTY,
    AGENT_LOST,
    AGENT_EXHAUSTED
};

enum AgentPacketKind { AGENT_WORK = 1, AGENT_CANCEL };
enum AgentEventKind {
    AGENT_OBSERVATION_EVENT = 1,
    AGENT_ADMISSION_EVENT = 2,
    AGENT_TERMINAL_EVENT = 4,
    AGENT_QUIESCENT_EVENT = 8
};

/* Match work and cancel by reply port plus ID. The provider owns the
 * packet after GetMsg and until ReplyMsg.
 * Only effect and value may be changed, and only on a work packet.
 * Reply must end all access, including reads, by the provider.
 */
struct AgentPacket {
    struct Message message;
    ULONG id;
    ULONG kind;
    struct AgentAction action;
    enum AgentEffect effect;
    LONG value;
};

struct AgentAsyncLimits {
    ULONG operations;
    ULONG agents;
    ULONG endpoints;
    ULONG subscriptions;
    ULONG event_depth;
    ULONG flags;
    ULONG cognitive; /* cognitive contexts (D3), 0 meaning 1, at most 8; 0 without D3 */
};

struct AgentAsyncResult {
    LONG outcome;
    enum AgentEffect effect;
    LONG value;
    BOOL quiescent;
};

struct AgentAsyncStats {
    ULONG charged;
    ULONG provider_held;
    ULONG terminal_retained;
    ULONG invalid_replies;
    ULONG allocated_bytes;
};

struct AgentEvent {
    UQUAD sequence;
    ULONG kind;
    ULONG operation;
    LONG outcome;
    struct AgentObservation observation;
};

struct AgentEventCursor {
    UQUAD watermark;
    BOOL lost;
};

#endif
