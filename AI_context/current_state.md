# Current state

The D1 native core proposal was approved on 2026-12-08. The reviewed baseline was main at `c7e8d15`. The approved aros-inference E4 handoff is recorded at `814229f`, with ISSUE-0020 closed.

The experimental C library and independent native clients build with the existing hosted x86_64 AROS SDK. The first boot passed the direct and library behavior oracles, ownership probes, a mediated Exec capability, and native expunge/reopen. The initial 200 Hz timer samples were too short to compare latency. The remaining checkpoint covers focused longer timing batches, injected allocation failure, missing-library behavior and the acceptance report. [D1 proposal](../docs/d1-native-core-proposal.md) · [Preliminary Linux E1 evidence](../experiments/e1/README.md)
