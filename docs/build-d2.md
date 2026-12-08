# Build and verify asynchronous agents

D2 ships with the synchronous API in the disk-loadable `agents.library` version 2. The four D1 vectors retain their positions and a version 1 minimum open continues to work. The build uses the hosted x86_64 SDK from D1. Start with a fresh output directory when rebuilding a split-module checkout's artifacts. [D1 environment](build-d1.md) · [Unified packaging evidence](d2-consolidation.md) · [D2 functional evidence](d2-acceptance.md)

```sh
scripts/build-d2.sh /path/x86_64-aros-gcc /path/bin/linux-x86_64 .d2-work/build
python3 scripts/verify-d2.py /path/AROS .d2-work/build/probe .d2-work/probe-run probe
python3 scripts/verify-d2.py /path/AROS .d2-work/build/stage .d2-work/production production
python3 scripts/verify-d2.py /path/AROS .d2-work/build/fault .d2-work/fault fault
python3 scripts/verify-d2.py /path/AROS .d2-work/build/stage .d2-work/stall stall
python3 scripts/verify-d2.py /path/AROS .d2-work/build/stage .d2-work/consolidation consolidation
scripts/check-d2-host.sh
```

For focused checks, `oracles` runs the native transitions without timing, `module` measures isolated load and expunge, `consolidation` interleaves both paths through one base during deferred expunge and reopen, and `metrics` runs the library first and the direct fixture second. The stall test keeps its owner and outstanding packets alive until scratch guest shutdown. The fault variant injects context storage and port-creation failure at the two init boundaries. All normal clients use zero flags. Reuse the D1 verifier with the same build directory to exercise only the synchronous vectors of the unified binary.

## Experimental client contract

Use the staged includes and `<proto/agents.h>`, open `agents.library` with minimum version 2 for D2 vectors, and keep the open reference until all its synchronous agents and asynchronous contexts have been released. Open a context with finite quotas. Bind a live provider port with a credit and create a private deferred member with a D1 strategy and validation/authority configuration. The synchronous invoke callback is unused for a deferred member. The context and members belong to the creating task. The provider owns its port and keeps it live until unbind succeeds. The same library base can drive ordinary D1 agents concurrently with outstanding D2 work. [Native client](../tests/d2/client.c) · [Packet and result types](../include/libraries/agents_async.h)

Drive a member with `AgentAsyncSubmit`. `AGENT_PENDING` hands an action to Exec and yields an operation ID. Full credits refuse before the strategy and effect, and a valid step may return idle or achievement without allocating an ID. Poll or use the context signal in the existing wait set, then call `AgentAsyncPump` until it returns `AGENT_OK`. `AGENT_MORE` means the budget was exhausted and a further call must precede waiting. Poll results by ID and release terminal results explicitly. Keep provider packet identity scoped by reply port and ID. The provider replies with the original intrusive message and ceases access on return. If it accepts cancel, it must still return each work and control packet independently.

| Transition | Owner-visible effect |
|---|---|
| Valid work reply before accepted cancel | Commit exactly one terminal result with the provider's disposition. |
| Accepted cancel before committed work reply | Publish cancellation with unknown disposition and enqueue the pre-reserved control packet. |
| Only one of two dispatched packets returned | Retain its slot. A late work reply can clarify effect knowledge while the cancelled outcome stays terminal. |
| Every dispatched packet returned plus explicit result release | Recover the slot and its agent and endpoint credits. |
| Result released while a provider still holds a packet | Hide the released result from the client and continue charging the slot. |
| Valid reply with unmatched logical metadata in a known work node | Reject its payload and publish unknown-effect failure if the outcome is still pending. Transport ownership returns through the known node. |

Subscribe by member and event mask if desired. Inspect the loss watermark separately from the queue. For resync, take an authoritative snapshot by inspecting your retained operation IDs and getting a current observation from your own observation source. Pass the cursor unchanged to reset delivery at that watermark in the same owner turn. Unsubscribe before destroying the member. `AgentAsyncEnd` with false closes admission and with true destroys a member after subscriptions and charged slots are gone. Unbind ports with a zero credit, close the context, then close the library. A failed close or unbind leaves ownership in place. [Native lifetime checks](../tests/d2/client.c)

The experimental fixture uses scalar typed action/result fields. It does not prescribe representation for later adapters. Credit aggregation is per context and provider port. A provider serving multiple contexts must use the reply port and operation ID together and own any cross-context capacity policy.
