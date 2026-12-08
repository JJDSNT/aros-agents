# Current state

The D1 native core proposal was approved on 2026-12-08. The reviewed baseline was main at `c7e8d15`. The approved aros-inference E4 handoff is recorded at `814229f`, with ISSUE-0020 closed.

The owner accepted D1 and closed E1 on 2026-12-08. D1 qualification gaps for m68k, constrained hardware and whole-path stack high-water remain recorded. [D1 acceptance](../docs/d1-acceptance.md) · [Evidence provenance](evidence/d1/provenance.md)

The owner approved the D2 proposal at `ceb5ea2`. The hosted Exec probe established coalesced wakeups and out-of-order returns. The implementation uses opt-in extended agent allocation and a separately loaded async module after the combined-module test showed avoidable fixed cost for D1-only clients. The hosted behavior and D1 compatibility oracles passed. The focused capacity, teardown and comparison evidence is being consolidated for acceptance review. [D2 proposal](../docs/d2-async-execution-proposal.md)
