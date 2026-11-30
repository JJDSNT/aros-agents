# Computational proportionality

A simple agent should not incur avoidable costs for unused optional capabilities. Treat this as a measurable hypothesis, not zero-overhead promise. Compare direct native baseline, private deterministic agent, deferred provider, shared hosting and optional cognition separately. Distinguish fixed library cost, incremental per-agent/activation/operation cost, peak transient memory and retained/quarantined resources. Record code/data, heap, stack, allocations, latency, throughput, idle CPU/wakeups and scaling. Separate emulator, hosted and physical hardware results; record compiler flags and revisions.

Compare compile-time exclusion, lazy allocation, optional providers and separate services only where justified. Measure unused-feature cost with identical workloads and report tradeoffs (fragmentation, complexity, latency, teardown). No CPU-specific feature hierarchy or arbitrary memory target before baseline. No claim of 4 MiB feasibility. Resource accounting is not hard isolation.

Progression gate: establish direct baseline, demonstrate equivalent behavior, measure incremental costs, test bounded failure, then decide whether additional abstraction is justified. Stop adding capabilities when the current hypothesis is resolved; document residual uncertainties. Link to core-experiments.md and simplicity-and-scope.md.
