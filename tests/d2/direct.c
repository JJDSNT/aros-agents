#include "fixture.h"
#include <exec/memory.h>

/* Application-owned direct Exec baseline for the successful paired
 * benchmark. This fixture has no subscriptions or cancellation.
 */
struct Direct {
    struct AgentPacket work[4];
    BOOL completed[4];
};

int main(void)
{
    puts("D2 mode=direct");
    struct MsgPort *provider = CreateMsgPort(), *timer_port = CreateMsgPort();
    CHECK(provider && timer_port);
    struct IORequest *io = CreateIORequest(timer_port, sizeof(struct timerequest));
    CHECK(io && !OpenDevice((CONST_STRPTR)"timer.device", UNIT_ECLOCK, io, 0));
    TimerBase = io->io_Device;
    ULONG before = AvailMem(MEMF_ANY);
    struct MsgPort *owner = CreateMsgPort();
    struct Direct *direct = AllocVec(sizeof(*direct), MEMF_ANY | MEMF_CLEAR);
    CHECK(owner && direct);
    printf("METRIC application=%lu available_delta=%lu\n", (unsigned long)sizeof(*direct),
           (unsigned long)(before - AvailMem(MEMF_ANY)));
    BOOL allowed = TRUE;
    const struct AgentObservation observation = {1, 4};
    ULONG hz, next_id = 0;
    unsigned long long start = clock_ticks(&hz);
    printf("METRIC hz=%lu pair=%llu operations=%u\n", (unsigned long)hz, clock_ticks(&hz) - start, TRIALS);
    for (int sample = 0; sample < SAMPLES; sample++) {
        start = clock_ticks(&hz);
        for (int i = 0; i < TRIALS; i += 4) {
            ULONG ids[4];
            for (unsigned j = 0; j < 4; j++) {
                struct AgentAction action = {0};
                CHECK(!direct->completed[j] && decide(NULL, &observation, &action) == AGENT_PROPOSE &&
                      action.capability == 1 && valid(NULL, &action) && allow(&allowed, &action));
                ids[j] = ++next_id;
                direct->work[j] = (struct AgentPacket){
                    .message = {.mn_ReplyPort = owner, .mn_Length = sizeof(struct AgentPacket)},
                    .id = ids[j], .kind = AGENT_WORK, .action = action, .effect = AGENT_EFFECT_UNKNOWN
                };
                PutMsg(provider, &direct->work[j].message);
            }
            struct AgentPacket *packets[4];
            for (unsigned j = 0; j < 4; j++) {
                packets[j] = receive(provider);
                CHECK(packets[j] && packets[j]->id == ids[j]);
            }
            for (int j = 3; j >= 0; j--)
                apply(packets[j]);
            for (int j = 3; j >= 0; j--) {
                struct AgentPacket *reply = receive(owner);
                CHECK(reply == &direct->work[j] && reply->id == ids[j] &&
                      reply->kind == AGENT_WORK && reply->message.mn_Node.ln_Type == NT_REPLYMSG);
                direct->completed[j] = TRUE;
            }
            CHECK(!receive(owner));
            for (unsigned j = 0; j < 4; j++) {
                CHECK(direct->completed[j] && direct->work[j].effect == AGENT_EFFECT_APPLIED &&
                      direct->work[j].value == 8);
                direct->completed[j] = FALSE;
            }
        }
        printf("METRIC sample=%d ticks=%llu\n", sample, clock_ticks(&hz) - start);
    }
    FreeVec(direct);
    DeleteMsgPort(owner);
    printf("METRIC available_before=%lu available_after=%lu\n",
           (unsigned long)before, (unsigned long)AvailMem(MEMF_ANY));
    CloseDevice(io);
    DeleteIORequest(io);
    DeleteMsgPort(timer_port);
    DeleteMsgPort(provider);
    puts("D2 COMPLETE");
    return 0;
}
