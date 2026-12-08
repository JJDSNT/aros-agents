# Core experiments

Falsifiable experiment plans and recorded evidence. Start with deterministic mocks and internal contracts, no paid inference or public ABI.

| Experiment | Evidence / rejection condition |
|---|---|
| E1 deterministic agent | objective-driven action without LLM; compare direct Exec implementation |
| E2 async provider | explicit ownership and correlation; no premature reclamation |
| E3 cancellation | enumerate completion/cancel/late reply races; no duplicate terminal outcome or UAF |
| E4 multiple runs | serialized baseline then interleaving; detect deadlock and reentrancy |
| E5 multiple clients | attach/detach/owner death; no accidental destruction or unauthorized access |
| E6 provider failure | bounded quarantine, quiescence, healthy peer progress, unknown effects |
| E7 resource limits | bounded queues, terminal delivery, cumulative accounting, fairness |
| E8 meta-agent | deterministic factory/delegation with attenuated rights and bounded recursion |
| E9 persistent identity | reactivation and revision compatibility; stale generation rejection |
| E10 footprint | code/data/heap/stack/latency on hosted and constrained AROS; unused features measured |

Use model/state exploration, fault injection, mutation tests and hosted sanitizers where available; verify target-specific behavior separately. Record configuration, baselines, repetitions, failures and limitations. No claim of 4 MiB feasibility without measurements. Reject abstractions that add complexity without demonstrable benefit.

## E1 convergence refinement

Compare direct application/Exec baseline and candidate private deterministic agent using equivalent objective, observations and effects. Include achievement and maintenance behavior, dormant lifetime, explicit refusal, completion and cleanup. Record developer effort and incremental footprint using agent-developer-experience.md and computational-proportionality.md. Reject unnecessary mechanisms; defer asynchronous and shared cases until their own hypotheses are tested. No experiment has yet been executed by this documentation change.

Detailed proposed E1 protocol: [e1-experiment-protocol.md](e1-experiment-protocol.md). Use identical strategy and synthetic traces in direct and candidate paths; report semantic evidence and measured cost separately. See the execution records below.

## Preliminary E1 execution (2026-11-30)

See [host smoke test and limitations](../experiments/e1/README.md). 49,152 differential steps passed in normal and ASan/UBSan Linux builds. At this checkpoint the independent oracle, reusable binding, second behavior, failure paths and native cost comparison were pending. No ABI or architecture adoption.

E1 reuse smoke test: two distinct synthetic strategies use one synchronous dispatcher; explicit expected assertions and four targeted mutants exercised on Linux. See experiments/e1/README.md for results and limits. The native baseline, lifecycle/fault coverage and measured benefit were still pending at this checkpoint.

## D1 native E1 evidence

Hosted x86_64 AROS now has matched native oracles, lifecycle and fault evidence, and initial E10 measurements for the private synchronous path. The owner closed E1 on 2026-12-08 following D1 acceptance. [D1 acceptance report](d1-acceptance.md)
