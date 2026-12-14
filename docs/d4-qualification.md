# D4 acceptance and qualification

The maintainer accepted D4 at implementation commit `4e9bdb9` within the
hosted x86_64 loopback profile below. D4 is closed. The recorded limitations
remain for later review and do not gate E5.

The optional D4 build appends experimental vectors to agents.library v4.
D1–D3 vectors stay at their existing positions. Build with
`AGENTS_MCP_SDK=/path/aros-mcp/src/lib` in the D3 build command. The build
without that variable produces the existing D3 module. The MCP library is
opened only when the owner enables the adapter. The MCP checkpoint is
`b8e30b7`, using its matching private experimental client and provider
interfaces. No MCP implementation changes were required.

## Operating contract

Open on the D2 owner task, bind a deferred member to the adapter port,
and combine `AgentMcpSignal` with `AgentAsyncSignal` in the owner wait set.
Drive `AgentMcpPump` until it has consumed its available work and D2 no
longer reports `AGENT_MORE`. No additional worker is introduced in
agents.library. The MCP client owns wire progress and cancellation.

The adapter reserves one D2 credit and one MCP in-flight/result credit per
instance. The route callback selects a configured MCP call after D2
validation and authorization. Resolve the remote result through the
application callback; its borrowed text ends at callback return.
Successful JSON-RPC delivery alone conveys no application effect.

Optionally attach one existing MCP provider session and a deferred member
through `AgentMcpServe`. The caller owns the endpoint, session, enclosing
library reference and configured access policy. Use a dedicated session.
The ingress callback maps an explicitly exposed tool and arguments into a
validated observation. The checkpoint provider contract supplies no
authenticated remote principal to this callback. The qualified profile
uses explicit loopback endpoints with a fixed local authority. A successful
inbound operation answers with the member's typed scalar value. No arbitrary
tool registration, activation or proxying is implied.

A consumed inbound loan pins the member and stays held until the D2 result
is quiescent. When MCP marks it unwanted, the pump requests D2 cancellation
and propagates it to the correlated outbound MCP ID if submitted. A
post-send cancel leaves remote effect unknown. A late loan is returned
without turning cancellation into success. Busy detach or close preserves
ownership. Stop admission, finish the held work, detach the still-live
session, then end the member and close the adapter, D2 context and
provider resources. Keep the callbacks alive until detach/close.

## Native evidence and reproduction

On hosted x86_64 with the matched SDK, the D4 build passed the earlier
58-check native proof and the integrated `tests/d4/hosted.script`
adaptive D3 → D2 → MCP round trip. It returned a typed scalar through a
successful inbound-to-outbound composition, and cancelled both a direct
outbound invocation and an inbound invocation while its child was in flight.
The target server reported three sleep invocations and three cancellations
across the combined run, with zero timeouts. The combined profile includes
one unrelated stalled peer probe and two explicit cancellation scenarios.

Build the normal D3 stage with the D4 variable set. Compile
`tests/d3/client.c` with `-DAGENTS_D4_MCP` and the pinned MCP source include
path, keeping the D3 stage and inference headers in the include path.
The test links only the generated vectors and does not link an adapter
object. Stage it as `d4test` beside the earlier MCP probe as `asynctest`,
the linked MCP server as `mcpserver-linked`, both library binaries,
inference.library and the E2 synthetic model as `d3.model`. Run
`tests/d4/hosted.script` with the aros-mcp hosted runner. Inspect guest
return codes and the native server counters. A runner exit alone does not
establish guest qualification.

The prebuilt D1, unified D2 and D3 clients also ran against the same v4
library with no mcp.library in the image. All reached their completion
markers and returned zero. The first D2 control used a split-era artifact
that expected agentsasync.library; the repeat used the known unified D2
client. Reproduce with tests/d4/without-mcp.script.

The tested v4 file is 47,976 bytes versus 42,256 bytes for the historical
D3 file on this SDK. These are file sizes, not runtime memory measurements.
The v4 artifact SHA-256 is
`554114248ce07078ca581da3b40a2a3e71a6180a15a75082c74a913edc3cc107`.

Keep the experimental profile restrictions. SMP, physical m68k, abrupt
task removal, stack high-water, independent SDKs and secure non-loopback
deployment are outside the qualified D4 profile. E5 in aros-inference is now the priority.

## Post-acceptance interface change (SE1 R1, 2026-12-14)

Under the owner's policy that the API and ABI are not frozen
([decision register](research-decisions.md)), SE1 R1 appended
`AgentCogAccounting` to the D3 table (offset 32). The MCP vectors therefore
moved from 32–37 to 33–38, and the v4 build is now agents.library 4.1 (v3:
3.1). The accepted pinned set above (`4e9bdb9`, v4 `554114248ce0…`, mcp.library
`7998738969b2…`) is unchanged and remains reproducible evidence; it is not
compatible with headers generated after this change.

Affected consumers, rebuilt against the 4.1 headers and run on hosted x86_64
with the `current` pair, inference.library v4 production, and the pinned
mcp.library and linked MCP server from aros-mcp `b8e30b7` (bound read-only
from aros-mcp's `build/d4-integrated/stage`, not modified):

| Consumer | Source | Result |
|---|---|---|
| `asynctest` (`tests/d4/mcp_probe.c`) | aros-agents | `PASS: 0 failed`, rc 0 |
| `d4test` (`tests/d3/client.c` with `AGENTS_D4_MCP`) | aros-agents | adaptive D3 → D2 → MCP round trip, inbound and post-send cancellation, D3 accounting without anomaly; rc 0 |
| MCP servers (pinned) | aros-mcp | peer: accepted 2, done 2; stall: accepted 10, done 7, cancelled 3, `test_sleep` runs 3, timeouts 0, identical to the accepted run |
| `e5overlap` (`tests/e5/overlap.c`) | aros-inference `cb054ee`, exported read-only | `E5 OVERLAP COMPLETE`, rc 0; `verify-logs.py`: rates and independent peer oracle pass (one invocation, one cancellation) |
| Control without mcp.library | D1 `agentstest`, D2 `d2test --oracles`, D3 `d3test adaptive` | all complete, rc 0 |
| R1 fault suites on the v4 fault build | aros-agents | temporal and generation suites pass |
| Pestinha P3 (`tests/cognition/native.c`) | aros-pestinha `36c6bbb`, exported read-only | compiles with `-Wall -Wextra -Werror` against the 4.1 headers; uses D3 vectors only (offsets unchanged); runtime not run here; downstream, not an Agents follow-up or acceptance requirement |

Build notes: the pinned MCP headers need `-Wno-missing-field-initializers`
(and `-Wno-pointer-sign`) under `-Wextra -Werror` for `d4test` and
`asynctest`; this predates the change. The runs used aros-agents'
`scripts/run-native.py --net`: an overlay guest with a tap link inside a
private network namespace, no host interface or port. Evidence:
[`AI_context/evidence/se1/d4-requal/`](../AI_context/evidence/se1/d4-requal/).

## Interface change SE1 A4.4 (2026-12-14)

SE1 A4.4 appended `AgentCogSize` and `AgentCogConsume` to the D3 table
(offsets 33 and 34). The MCP vectors moved again, from 33–38 to 35–40,
and the builds are now agents.library 4.2 (v3: 3.2, v2: 2.1, because
`AgentAsyncLimits` gained `cognitive`). `AgentCognitiveResult` and
`AgentCognitiveAccounting` changed layout. Agents-owned D4 clients
(`asynctest`, `d4test`) were rebuilt against the 4.2 headers and rerun
with the same pinned mcp.library and servers; results are in the
[A4.4 record](se1-a44-storage-proposal.md#8-implementation-and-qualification-2026-12-14).
E5 `e5overlap` and Pestinha were not rebuilt or run: they are
downstream and adapt in their own cycles. Accepted with SE1 A4.4 on
2026-12-14. The sets pinned above remain
historical evidence and are not compatible with the new headers.
