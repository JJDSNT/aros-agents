# E1: minimal private agent experiment protocol

Experimental protocol. E1 closed on 2026-12-08 with hosted x86_64 AROS acceptance evidence. [D1 acceptance report](d1-acceptance.md)

Use an isolated deterministic resource controller with synthetic observations and an in-memory effect sink. Compare A: direct application implementation; B: candidate internal agent mechanism. Use identical strategy, input traces, authority rules and effect sink. Avoid external projects, real destructive actions, inference and network. A host C harness can establish semantic baseline; native AROS measurements are a separate required step before native cost claims.

Scenarios: achievement objective reaches target and completes; maintenance objective reaches target, idles and resumes on new observation; already satisfied objective produces no effect; denied action produces no effect and explicit refusal; invalid input rejected; creation/allocation failure leaves no live ownership; repeated create/drive/destroy; reentrant attempt handled according to documented policy. Use a deterministic bounded sequence and compare observable effects, results and lifetime traces, not internal state layout. Synchronous cancellation only at documented boundaries; do not claim deferred cancellation coverage.

Record compiler/configuration, revision, exact traces, repetitions, code/data size, allocations, peak and retained memory, stack and latency where measurable. Compare duplicated lifecycle/authority code and required concepts. Report host results separately from hosted AROS and m68k. Acceptance: equivalent expected observable behavior, no forbidden effects, no leaked owned resources in tested paths, documented progress/refusal semantics, measured incremental cost and a reason to retain each abstraction. No arbitrary numeric budget before baseline. If no benefit appears, simplify or reject candidate; do not expand E1 to rescue it.

Exit: publish evidence and unresolved issues, then decide whether E2 deferred provider is justified. E2/E3, shared hosting, persistence and collective behavior are not E1 prerequisites. No ABI stabilization.
