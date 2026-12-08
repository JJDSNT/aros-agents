# Current state

The D1 native core proposal was approved on 2026-12-08. The reviewed baseline was main at `c7e8d15`. The approved aros-inference E4 handoff is recorded at `814229f`, with ISSUE-0020 closed.

The experimental C library and independent native clients passed the hosted x86_64 behavior oracles, ownership probes, mediated Exec capability, injected allocation failure, missing-module control and expunge/reopen. Focused longer batches in both run orders established native cost evidence. The host check passed ASan/UBSan and two targeted mutants. The implementation and evidence are ready for D1 and E1 acceptance review. D2 remains pending that review. [D1 proposal](../docs/d1-native-core-proposal.md) · [Acceptance report](../docs/d1-acceptance.md) · [Evidence provenance](evidence/d1/provenance.md)
