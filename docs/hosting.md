# Persistent hosting

Optional agentsd may own agents independently of UI lifetime. Investigate schedules, events, supervision, persistent task IDs, attach/detach, bounded queues and restart recovery. Compare OpenClaw and embedded cron/heartbeat. Separate wall-clock schedules from monotonic deadlines; define missed-run, overlap and clock-change policy. Persist intent and outcomes; reconcile uncertain actions after restart. No exactly-once external effects promise. Direct embedding remains supported.


Owner direction (2026-12-17): persistence is a future functional requirement,
but its on-disk representation, placement, optional agentsd responsibilities
and recovery implementation remain open. See
[Skills, persistence and logical locations](skills-and-persistence.md) for
the proposed `AGENTS:` namespace, alternatives and acceptance criteria.
