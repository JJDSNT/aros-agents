# D3 follow-up from Pestinha P3

Status: resolved in Agents by SE1 A4.4 (2026-12-14): temporal widths
are configurable up to `vector_elements` (default 64, ceiling 4096) and
an Agents-owned synthetic 30×55 model qualifies against a direct native
control ([A4.4 record](se1-a44-storage-proposal.md#8-implementation-and-qualification-2026-12-14)).
Pestinha adapts in its own cycle. Original status: research and
implementation proposal for review. Source baseline
is the accepted 4e9bdb9 D3/D4 implementation. The Pestinha graph opens
through inference.library with 30 FP64 inputs and 55 FP64 outputs.
AgentCogOpen returns AGENT_COG_UNSUPPORTED on that same model. An
original E2 synthetic model with 1 input and 3 outputs opens immediately
afterward in the same owner context.
[Reproduction](https://github.com/JJDSNT/aros-pestinha/blob/01a7ed9/docs/evidence/p3-hosted/README.md)

## Alternatives

| Option | Cost and contract implications |
|---|---|
| Increase COG_VECTOR for the whole structure | Small patch, but enlarges both input and result arrays in every slot, including smaller temporal models and the generation object that shares CogOperation. It still binds accepted model shape to the largest example chosen. Use as a measurement control. |
| Reserve exact per-model storage at bridge open | Validate both FP64 vector descriptors and aligned sizes, then provision independent input and result slices for each of the two existing slots. A large model pays for its own shape. Admission and pump allocate no new temporal buffers. Open must roll back model, bridge attachment and storage on failure. An all-tail design can also remove unused temporal arrays from the generation object, but it changes the small-model layout. |
| Keep the small inline path and reserve a sidecar for wider models | Preserves the current small-profile layout and avoids heap calls on submission. Wider opens add one bounded sidecar with alignment and overflow checks; assignment on reserve must reset logical state without losing each slot's storage mapping. Compare its setup/teardown and fragmentation with the all-tail design. |
| Allocate exact buffers per admitted operation | Saves reservation when idle, with allocation/rollback in the submission path and less predictable pressure during interaction. It still needs aggregate accounting for retained results. Evaluate only if measured idle footprint justifies that complexity. |

Prefer prototyping the fixed-slot model-sized reservation, comparing an
aligned sidecar with inline storage for small models and an all-tail
layout. The current graph consumes 240 input and 440 result bytes per
slot before alignment and metadata, for 1,360 bytes across two slots.
That is sizing evidence for a test, not a global limit. Establish
independent input and output bounds and an aggregate bridge budget
using the qualified SDK and small/large profiles. Reject oversized
shapes before publishing the bridge. Check arithmetic before
rounding offsets, multiplying by slot count or allocating. Generate
diagnostics for the failed bound. Decide the initial limits using the
validated range and measurements. Preserve the existing public fields,
vectors, mode interpretation, and experimental compatibility for small
models. A caller-configurable limit warrants separate use evidence.

## Ownership and validation

- The bridge owns its temporal storage. Copy validated inputs on
  admission and return results through the existing caller-buffer
  copy-out. A metadata query remains available. Do not lend pointers
  into reusable slots or retain a client's temporary input buffer.
- Preserve one occupied slot per binding and two per context. A slot
  with a queued request, cancelled provider loan, unreleased native
  request or retained result is still occupied. Native completion
  acknowledgement and release precede the D2 provider reply. A D2
  terminal outcome may precede quiescence. Only explicit cognitive
  release after the existing lifetimes end permits slot reuse.
- Retain known effects on a late committed batch and preserve unknown
  effects where native execution cannot establish the result. Test
  early release of the D2 outcome, retained cognitive read, late
  response, small destination capacity, and cancel before and after
  native submit. Destroy and close must retain ownership when busy.
- Validate each width at its boundary, both nonzero widths, malformed
  type/rank/size, multiplication overflow and aggregate budget.
  Inject a failed large-open reservation and reopen with the small
  control in the same context. Exercise two bindings with one retained
  while the peer advances, and repeated open/close with both shapes.
- Compare all 55 rates to the direct native control with equivalent
  inputs, seed and batching. Compare small SNN and generation
  behavior and memory to existing D3 profiles. Measure guest
  allocation/reservation, peak, setup cost, steady-state pump and
  active stack before committing to a layout. Repeat hosted x86_64
  first and keep other target and SDK coverage explicit.

Binding-scoped learned state is a separate follow-up. The underlying
SDK supports learned-only blobs, while AgentCogBind retains its
session internally. Evaluate a bounded owner-only copy through the
bridge while the binding is idle and fully released. Do not expose a
raw session pointer, promise temporal checkpoints, or make store I/O a
library responsibility. Keep it separate from the width compatibility
change and validate malformed input and foreign-model rejection.
