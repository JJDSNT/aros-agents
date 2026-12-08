# D4 native MCP checkpoint

The hosted x86_64 proof uses agents.library v3 from the accepted D3 build
and mcp.library from aros-mcp code checkpoint `b8e30b7`. The CPP include for
MCP is its pinned private experimental header. It is used only by this
consumer fixture.

The probe passed 58 checks. One agent held an inbound provider loan
through an outbound `tools/call list_volumes`. A second operation on the
same agent completed separately while a different MCP peer was stalled.
Authority denial produced no work packet. Saturation refused before a new
agent ID. A separate cancel test preserved the immediate D2 terminal
state and reclaimed it after the work packet return. It also returned the
MCP loan late. Signals returned to baseline and the MCP async context
counter was zero.

## Reproduce

Build both sibling projects with the matching hosted x86_64 SDK. Stage
`agents.library`, `mcp.library` and the linked aros-mcp `mcpserver` as
`mcpserver-linked` in a scratch directory. Compile `mcp_probe.c` with
`-IAGENTS_BUILD/include -IMCP_SOURCE/src/lib` to the scratch directory
as `asynctest`. Add `Copy C:agents.library LIBS:` immediately after the
MCP library copy in a scratch copy of aros-mcp's
`tests/aros/async.script`. Boot that script with aros-mcp's
`tests/aros/run_hosted.py` and the matched hosted image. Inspect
`out/async.log` for `PASS: 0 failed` and `rc 0`.

The accepted D3 binary used here has SHA-256
`146a4fedb09263486f070fb91f8c0eb6c8e74a3037df8939d1ee13025bf7f578`.
The MCP binary has SHA-256
`7998738969b269c8656166ce488510efc441461e46fc34e252685263440d7d48`.

This is a bounded experimental integration proof. The optional installed
adapter, signal-driven integration with the production pump, cancellation
after a child was submitted, remote failure paths, the D3 proposal path,
and platform qualification remain D4 work. Proceed with E5 after D4.
