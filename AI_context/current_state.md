# Current state

The D1 native core proposal was approved on 2026-12-08. The reviewed baseline was main at `c7e8d15`. The approved aros-inference E4 handoff is recorded at `814229f`, with ISSUE-0020 closed.

The owner accepted D1 and closed E1 on 2026-12-08. D1 qualification gaps for m68k, constrained hardware and whole-path stack high-water remain recorded. [D1 acceptance](../docs/d1-acceptance.md) · [Evidence provenance](evidence/d1/provenance.md)

The owner approved the D2 proposal at `ceb5ea2`. D2 is implemented and ready for acceptance review on hosted x86_64 AROS. The separate async module and opt-in extended agent allocation preserve the D1-only native allocation cost. The native oracles passed independent execution, cancellation races, queue overflow, fault recovery, stall accounting, and guest teardown. The D1 path was checked separately with no async module installed. D3, D4 and inference E5 remain pending. [D2 acceptance report](../docs/d2-acceptance.md) · [Build and verify](../docs/build-d2.md)
