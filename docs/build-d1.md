# Build and verify the D1 native core

D1 uses a hosted x86_64 AROS runtime, its matching Developer headers and `libautoinit.a`, its host `tools/genmodule`, and an x86_64-aros cross compiler. Point the build at the directory containing both `AROS` and `tools`. The [acceptance report](d1-acceptance.md) records the tested revisions and fingerprints. The build writes only to the output directory and uses no sources or runtimes from the sibling projects.

```sh
scripts/build-d1.sh /path/x86_64-aros-gcc /path/bin/linux-x86_64 .d1-work/build
python3 scripts/verify-d1.py /path/bin/linux-x86_64/AROS .d1-work/build .d1-work/production production
python3 scripts/verify-d1.py /path/bin/linux-x86_64/AROS .d1-work/build .d1-work/fault fault
python3 scripts/verify-d1.py /path/bin/linux-x86_64/AROS .d1-work/build .d1-work/missing missing
scripts/check-d1-host.sh
```

The verifier boots a private image copy for each run and retains the client and bootstrap logs in a new output directory. It uses the hosted fallback console and shuts down from its own startup sequence. The fault image injects a null allocation at the allocator boundary when its private probe requests it. Its client exercises refusal and recovery. The production library rejects that test flag. The missing-library run verifies a controlled loader failure. Use mode `metrics` for timing and memory alone, with `--library-first` to reverse the paired run order. The Linux checks compile the same C core with test-only Exec stubs and use a host C compiler with ASan and UBSan.

## Experimental client contract

Install `stage/Libs/agents.library` on the AROS volume and add the staging `include` directory to the client's include search path. The native example uses `<proto/agents.h>` and the generated call vectors. Link against the standard client startup, open `agents.library` with version 1, and retain that open while the client owns live handles. Supply a strategy, one capability binding, validation, authority and the synchronous invocation callback. Call `AgentCreate`, drive the agent with `AgentStep`, optionally close admission with `AgentStop`, and call `AgentDestroy` before `CloseLibrary`. [Independent client](../tests/d1/client.c) · [Experimental types](../include/libraries/agents.h)

Creation copies the binding and borrows both contexts through destruction. A step borrows its observation only for the call. The strategy owns the objective's domain meaning. An achievement becomes terminal on a satisfied observation, while a maintenance objective can idle and take another step on the same handle. Closing admission leaves the instance alive for owner-task destruction. Live handles belong to the creating task. Callbacks must be bounded, return normally and leave cleanup to the owner. Invalid, denied and busy results leave the mediated effect uninvoked. An invocation failure reports known absence or unknown effect and leaves retry policy to the client. A stopped agent accepts no further steps. Each step is ephemeral and returns its own outcome.

These signatures, data layouts and synchronous limits belong to D1. Deferred operation identity, provider quiescence and asynchronous cancellation remain separate experiments. Record any changed SDK license or generated-output provenance with later builds. The repository contains build scripts and source, with prebuilt SDK and guest artifacts supplied locally.
