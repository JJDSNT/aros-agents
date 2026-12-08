#include <stdio.h>
#include <proto/exec.h>

/* Two local endpoints driven by the owner task. Queue two independent
 * intrusive nodes before taking the signal, then reply in reverse order.
 */
int main(void)
{
    struct MsgPort *provider = CreateMsgPort();
    struct MsgPort *owner = CreateMsgPort();
    if (!provider || !owner) {
        if (provider) DeleteMsgPort(provider);
        if (owner) DeleteMsgPort(owner);
        return 20;
    }
    struct Message first = {.mn_ReplyPort = owner, .mn_Length = sizeof(first)};
    struct Message second = {.mn_ReplyPort = owner, .mn_Length = sizeof(second)};
    PutMsg(provider, &first);
    PutMsg(provider, &second);
    ULONG work = 1UL << provider->mp_SigBit;
    ULONG done = 1UL << owner->mp_SigBit;
    Wait(work);
    struct Message *a = GetMsg(provider);
    struct Message *b = GetMsg(provider);
    if (a != &first || b != &second || GetMsg(provider))
        return 20;
    ReplyMsg(b);
    ReplyMsg(a);
    Wait(done);
    if (GetMsg(owner) != &second || GetMsg(owner) != &first || GetMsg(owner))
        return 20;
    if (SetSignal(0, 0) & (work | done))
        return 20;
    DeleteMsgPort(provider);
    DeleteMsgPort(owner);
    puts("PASS two work messages per wake, reverse replies, one reply wake, drained deletion");
    puts("D2 COMPLETE");
    return 0;
}
