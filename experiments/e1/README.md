# E1 preliminary host smoke test

Run from this directory:
```sh
cc -std=c11 -Wall -Wextra -Werror -O2 e1.c -o e1
./e1
cc -std=c11 -g -fsanitize=address,undefined e1.c -o e1-san
./e1-san
```
Executed on Linux with GCC Debian 14.2.0-19. Both runs printed:
```
49152 differential steps; Strategy=2 Agent=3 bytes; simulated allocation refusal and busy guard passed
```
8192 traces of six steps across achievement and maintenance strategies. Each step compares result, resource level, effect count and completion state. Repeated allocation/free exercised. No sanitizer diagnostics observed.

This is a preliminary smoke test, not E1 closure. Both paths share the proposal function and similar control logic; common-mode bugs remain possible. No independent expected-result oracle, real allocator fault injection, actual reentrant callback, cancellation, native Exec baseline, generic provider/strategy binding, or native AROS build. The busy guard is tested by directly setting its flag; allocation refusal is simulated before allocation. Struct sizes exclude allocator overhead and are not total memory measurements. No latency or developer effort measurements. The candidate duplicates rather than reduces control logic at this stage. No evidence yet that the library abstraction pays for itself.

Next: independent scenario assertions and mutations; extract a reusable strategy/effect binding and test a second distinct behavior without modifying the core; compare direct equivalent implementations including lifecycle and authority; measure actual costs and test on AROS. Reject unnecessary abstractions. No public ABI.

## Reuse smoke test

Compile reuse.c with the same normal and sanitizer commands above (use a distinct output name). Linux GCC 14.2.0-19: both runs printed "3 independent action scenarios, 2 idle scenarios passed; Agent=40 bytes". Resource threshold and synthetic MIDI connect/disconnect decisions use unchanged drive() with shared mock authority/effect callbacks. Explicit expected assertions cover denial, effect count/action, invalid observation, idle and actual nested callback refusal. Four manual single mutants (bypass authority, bypass busy guard, omit effect, omit busy release) failed: three assertion aborts and one segmentation fault from recursive callback. This is a targeted smoke test, not a mutation coverage score. The 40-byte host binding includes four pointers and busy flag, not total memory; not comparable directly to the previous specialized 3-byte struct. No real MIDI, native AROS, allocator injection, cancellation, generic typed domain contracts, independent direct baseline for these scenarios or measured developer benefit. Stack-owned fixtures deliberately avoid allocation; callback contracts assume valid bindings and synchronous successful effect. This host checkpoint preceded E1 closure. The native D1 findings and qualification limits are in the [acceptance report](../../docs/d1-acceptance.md).
