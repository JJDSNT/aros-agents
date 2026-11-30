# Agent lifecycle model

Candidate lifecycle transitions: instantiate private identity; activate; admit work; stop admission; drain or cancel accepted work; establish quiescence; release activation; retire identity. These are logical transitions, some may collapse in synchronous cases. Separate suspension from cancellation and retirement; reactivation must not accept stale operations from earlier generations. Define ownership at each transition. A rejected creation or submission transfers no ownership unless explicitly documented.

Invariants: no access after reclamation; no new work after admission closes; at most one terminal outcome per accepted operation; eventual completion conditional on progress and host survival; no reuse of correlation identity while stale access remains possible. Terminal notification is not provider quiescence. Host death is not evidence of external effect rollback. For deferred operations, retain bounded resources until access ceases, refuse when exhausted, and define recovery explicitly. Do not assume task cleanup provides these guarantees.

E1 exercises synchronous creation, failure, idle/resume and cleanup. E2/E3 extend to deferred completion, cancellation, duplicate/late replies and generation reuse. Shared attachment, owner death and transfer remain separate experiments. No public ABI or native task hook selected.
