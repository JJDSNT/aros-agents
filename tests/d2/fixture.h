#ifndef D2_FIXTURE_H
#define D2_FIXTURE_H

#include <devices/timer.h>
#include <libraries/agents_async.h>
#include <proto/exec.h>
#include <proto/timer.h>
#include <stdio.h>

#define CHECK(expr) do { if (!(expr)) { \
    printf("FAIL line %d: %s\n", __LINE__, #expr); return 20; \
} } while (0)

enum { SAMPLES = 5, TRIALS = 400000 };
struct Device *TimerBase;

static inline enum AgentDecision decide(APTR data, const struct AgentObservation *obs,
                                         struct AgentAction *proposal)
{
    (void)data;
    if (obs->kind != 1)
        return AGENT_BAD_OBSERVATION;
    if (!obs->value)
        return AGENT_SATISFIED;
    *proposal = (struct AgentAction){1, obs->value};
    return AGENT_PROPOSE;
}

static inline BOOL valid(APTR data, const struct AgentAction *action)
{
    (void)data;
    return action->argument > 0 && action->argument < 100;
}

static inline BOOL allow(APTR data, const struct AgentAction *action)
{
    (void)action;
    return *(BOOL *)data;
}

static inline void apply(struct AgentPacket *packet)
{
    packet->effect = packet->action.argument == 99 ? AGENT_EFFECT_ABSENT : AGENT_EFFECT_APPLIED;
    packet->value = packet->action.argument * 2;
    ReplyMsg(&packet->message);
}

static inline unsigned long long clock_ticks(ULONG *hz)
{
    struct EClockVal clock;
    *hz = ReadEClock(&clock);
    return ((unsigned long long)clock.ev_hi << 32) | clock.ev_lo;
}

static inline struct AgentPacket *receive(struct MsgPort *port)
{
    return (struct AgentPacket *)GetMsg(port);
}

#endif
