# Optional D4 MCP provider

This source adapter binds one D2 provider credit to one experimental MCP
async context. It is opt-in at build and runtime and uses the private
mcp.library headers at aros-mcp `b8e30b7`. The application opens it on the
D2 owner, creates a deferred member on its port, and adds
`AgentMcpSignal()` and `AgentAsyncSignal()` to its normal wait set. Drive
`AgentMcpPump()` again before waiting when it reports `AGENT_MORE`.
No consumer worker is needed.

D2 validates and authorizes the proposal. The application route enforces
its explicit MCP allowlist. Its result callback may interpret a correlated
quiescent tool result within the callback's borrowed lifetime. An RPC
answer alone does not prove that a tool applied an effect. For cancellation
after send, the adapter waits for local MCP quiescence before returning
the D2 work packet and preserves unknown remote effect. Match D2 work and
cancel by reply port and ID. Keep the D2 context, the supplied callbacks
and the module live until close succeeds. Stop the member, drain and
release its results, end it and then close the adapter and D2 context.

To run the hosted D4 adaptive control, build the normal D3 stage, then
compile `tests/d3/client.c` with `-DAGENTS_D4_MCP` and link
`adapters/mcp/agent_mcp.c`. Add the adapter folder and the pinned MCP
`src/lib` to the D3 include paths. Stage the result as `d4test` alongside
the D4 MCP probe files, the accepted inference.library and the E2
synthetic model as `d3.model`. Use `tests/d4/hosted.script` with the
aros-mcp hosted runner. Check `out/d4.log` for
`PASS D3 result, D2 authority, outbound MCP tool and post-send cancellation`
and `rc 0`. The server log must match the expected two sleep invocations,
one from the composition probe and one from the post-send cancel.
The original D3 build leaves the D4 define unset.

This profile qualifies the consumer-side provider in the production D2
owner loop and a real D3 adaptive result. The earlier inbound composition
probe still uses its explicit deferred-provider fixture. This increment
does not package a bidirectional component inside agents.library or
qualify a mixed inbound/child cancellation race through the new adapter.
