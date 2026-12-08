# Current state

The D1 native core proposal was approved on 2026-12-08. The reviewed baseline was main at `c7e8d15`. The approved aros-inference E4 handoff is recorded at `814229f`, with ISSUE-0020 closed.

The owner accepted D1 and closed E1 on 2026-12-08. D1 qualification gaps for m68k, constrained hardware and whole-path stack high-water remain recorded. [D1 acceptance](../docs/d1-acceptance.md) · [Evidence provenance](evidence/d1/provenance.md)

The owner approved the D2 proposal at `ceb5ea2` and subsequently chose unified packaging. The current build provides both APIs in `agents.library` version 2. Async allocation remains opt-in. The hosted x86_64 mixed-client, expunge/reopen and allocation-fault checks passed, and a synchronous agent still consumes 112 bytes of guest heap in the isolated one-agent measurement. The original D2 behavior and race evidence remains archived. D3, D4 and inference E5 remain pending. [Unified packaging evidence](../docs/d2-consolidation.md) · [D2 functional evidence](../docs/d2-acceptance.md) · [Build and verify](../docs/build-d2.md)
