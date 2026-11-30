# Agent programming model

Compare three implementation styles: application-driven step/callback, event-driven activation and optional hosted execution. These are experiments, not API modes. Preserve native manual operations and synchronous fast paths. No universal reasoning loop, scheduler, language or task per agent.

Conceptual sequence: define behavior and scope; instantiate private identity; supply an observation or objective; strategy selects a proposed action; deterministic authority checks precede effect; result returns to strategy; complete or remain dormant; cancel and reclaim only after quiescence. A maintenance objective can outlive individual operations. Observation, interpretation, intention, authorization and effect remain distinct even when implemented in one function.

Compare a pure deterministic function with a stateful controller and a deferred provider. Measure the incremental cost of each. Explicitly test reentrancy, rejected submission ownership, stale generations, late completion, unknown external effects and teardown. Reuse existing native primitives where sufficient. Do not select C function names, structures, ABI, binary layout or mandatory goal representation before experiments.
