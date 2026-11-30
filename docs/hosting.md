# Persistent hosting

Optional agentsd may own agents independently of UI lifetime. Investigate schedules, events, supervision, persistent task IDs, attach/detach, bounded queues and restart recovery. Compare OpenClaw and embedded cron/heartbeat. Separate wall-clock schedules from monotonic deadlines; define missed-run, overlap and clock-change policy. Persist intent and outcomes; reconcile uncertain actions after restart. No exactly-once external effects promise. Direct embedding remains supported.
