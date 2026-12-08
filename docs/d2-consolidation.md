# Unified D1 and D2 packaging

The owner accepted the unified `agents.library` v2 at `b561590` as the D2 configuration on hosted x86_64 AROS. The unified API, internal modularity and on-demand resource allocation establish the direction for the agents core. The ABI remains experimental. Its first four vectors retain the D1 order and clients requesting a version 1 minimum can open it. Deferred vectors follow those entries under the same generated `<proto/agents.h>` and library base. [Build and client contract](build-d2.md)

Synchronous and asynchronous implementation files remain separate and are linked into the same module. Neither implementation nor its private state layout changed during consolidation. Opening the library allocates no asynchronous context, reply port, slot or subscription. D2 continues to allocate those resources through the context and subscription operations. The client retains a library open across all its agents and contexts and releases their resources before the last close. The prior split-module tests still establish the functional D2 contracts. [D2 functional evidence](d2-acceptance.md)

## Native regression results

| Check | Hosted x86_64 result |
|---|---|
| One installed module | The scratch image installed only `agents.library`. Version 1 and version 2 opens returned the same library base. |
| Mixed execution and lifetime | The same client ran synchronous steps while an asynchronous provider held work. The deferred member rejected the synchronous step and destroy entry points. A context with an enrolled member refused close. During deferred library expunge, closing the version 1 open left the remaining reference usable for a synchronous effect and asynchronous cancel, drain and release. |
| Expunge and reopen | After both paths released their resources, the last close removed the module from the Exec list. A new disk open again created and closed a D2 context. The focused synchronous run also passed close, reopen and second expunge. |
| Unified fault build | Injected asynchronous storage and reply-port initialization failures produced no context handle or retained guest memory. A subsequent create and close succeeded through the same unified image. |

[Mixed-client log](../AI_context/evidence/d2/consolidation/mixed/d2test.log) · [Synchronous log](../AI_context/evidence/d2/consolidation/d1/agentstest.log) · [Fault log](../AI_context/evidence/d2/consolidation/fault/d2fault.log)

## Footprint

| Measure | Observed |
|---|---:|
| Unified module ELF text / data / bss | 16,657 / 0 / 16 B |
| Loaded unified module, mixed and synchronous-only runs | 23,840–23,856 B |
| Synchronous agent allocation | 88 B requested, 112 B observed |
| Allocator delta with 64 synchronous agents | 7,248 B including guest allocator effects |

Both controlled open and expunge readings returned to the starting available memory. The synchronous-only open costs about 9.1 kB more than the measured split synchronous module. The unified loaded cost is about 12.9 kB below the sum of the separately measured split modules. Those comparisons use guest-wide available memory snapshots. In the 64-agent probe the aggregate differed by 80 B from 64 times the one-agent reading and returned to its starting value. The create path still issues the same 88-byte allocation request. [Split measurements](d2-acceptance.md) · [Unified measurement](../AI_context/evidence/d2/consolidation/d1/agentstest.log)

The focused synchronous timing used nine 10-million-step batches and nine 2-million create/destroy batches at 200 Hz. Its medians were 22.5 ns per step and 210 ns per create/destroy pair. These batched hosted readings remain in the D1 range of magnitude and do not establish a performance ranking. Async algorithm timing remains the measured split-baseline evidence because the implementation objects and contracts were retained. The consolidation retested the loader, expunge and interoperating lifecycle rather than rerunning the original D2 matrix.

The image, SDK and GCC inputs match the prior hosted evidence. The unified native module SHA-256 is `5cc4301437988a2cf36c89396225b1ff592ab0c6959b5d263a94e938af07cc6d`. m68k, constrained hardware and end-to-end stack high-water remain unqualified. [Input provenance](../AI_context/evidence/d1/provenance.md)
