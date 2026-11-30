# Operational semantics research

Distinguish definition/revision, identity, activation/generation, attachment, session, run, operation, event, result, context, capability, provider and budget. These are logical concepts, not mandated C handles. A run pursues an objective; operations interact with individual resources. A decision strategy may consume events and context, propose actions, receive results and complete a run; no universal loop required.

Candidate operation contract: rejection before acceptance has explicit ownership; accepted operation has at most one terminal outcome and a defined completion/liveness obligation subject to host survival. Cancellation races with completion; terminal notification is not quiescence. Keep buffers alive until provider access ceases; bound quarantine and reject new work when exhausted. Distinguish local outcome from external effect (known applied, known not applied, unknown); timeout is not rollback. Correlate generation and operation ID; reject stale replies. Define result transfer, streaming demand, overflow, terminal delivery under full queues, reentrancy and shutdown. Compare synchronous fast path and deferred operations.

References: [SCXML](https://www.w3.org/TR/scxml/), [Reactive Streams](https://github.com/reactive-streams/reactive-streams-jvm), [Orleans](https://learn.microsoft.com/en-us/dotnet/orleans/overview). Analogies only; no XML, JVM or .NET dependency.

## Refined logical models

See agent-state-model.md, agent-lifecycle-model.md, agent-execution-model.md, agent-interaction-model.md and agent-capability-model.md. Operational state is distinct from strategy-owned cognitive state; the models are logical dimensions, not required fields. E1 protocol isolates synchronous private behavior before deferred contracts.
