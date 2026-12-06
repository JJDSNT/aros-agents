# Models, tools and interoperability

Normalize messages, tool calls, correlation IDs, results, streaming, usage and errors without losing vendor capabilities. Compare [OpenAI](https://platform.openai.com/docs/guides/function-calling), [Anthropic](https://docs.anthropic.com/en/docs/agents-and-tools/tool-use/overview), [Ollama](https://docs.ollama.com/) and local engines. Distinguish provider-held state and stateless requests. Not every model supports tools. Native callbacks, ARexx and optional MCP adapters validate arguments and preserve effect status. A2A: investigate agent cards, task identity, artifacts and delegation. Agent Skills: progressive loading, provenance, path confinement and independent script authorization. Memory adapters may store history, summaries or retrieval indexes; no mandatory vector database.

## Optional bidirectional MCP interoperability

Architectural principle (2026-12-05): the proposed `agents.library` and [`mcp.library`](https://github.com/JJDSNT/aros-mcp/blob/main/docs/architecture.md) remain independently usable, with no mandatory or circular dependencies. An optional adapter may depend on both libraries.

- Consumer: a native agent discovers and invokes MCP capabilities through the client interface.
- Provider: a native agent selectively exposes its own capabilities through MCP endpoints and provider interfaces.
- Both roles may coexist in the same agent, preserving its identity, context, lifecycle, cancellation and authorization policies.

MCP is an interoperability protocol, not the agent runtime or a replacement for native agent IPC, coordination or execution. Native agents must remain usable without MCP, and MCP applications without the agent runtime. Discovery does not confer trust; exposure and delegation require explicit policy.

The adapter's API, ownership and implementation remain future design work in aros-agents, not a commitment to a public ABI or a new implementation milestone in aros-mcp.

### Adapter ownership and packaging

The adapter will initially live in the aros-agents repository, in a separate optional component (for example, `adapters/mcp/`). It must be independently buildable from the agents.library core, which must build and run without the adapter or MCP. Only the adapter depends on both libraries through their interfaces.

The distribution form (loadable module, shared library or another native component) remains open. No third repository is planned. Repository organization is separate from library architecture; any future consolidation of the two existing repositories must preserve independent builds and runtime operation.

## Optional A2A and AG-UI interoperability

Three complementary protocol boundaries are research targets, not mandatory runtime dependencies:

| Protocol | Boundary | Research focus |
|---|---|---|
| [MCP](https://modelcontextprotocol.io/) | Agent and capabilities | Tool and resource consumption and selective exposure |
| [A2A](https://a2a-protocol.org/) | Agent and agent | Discovery, delegation, task lifecycle, messages and artifacts |
| [AG-UI](https://docs.ag-ui.com/) | Agent and user interface | Run events, streaming results, state synchronization and human interaction |

A2A adapters may expose native agents to remote peers and delegate work to external agents. AG-UI adapters may connect native Workbench applications or remote interfaces to agent runs, including progress, cancellation and explicit human approval where supported. Neither protocol replaces native Exec IPC, the native agent lifecycle, or native GUI toolkits. Protocol events and remote identities must be mapped to local ownership, authority, bounded queues, cancellation and effect semantics; discovery is not trust, and a UI approval event alone is not authorization.

Investigate adapters within aros-agents, separately buildable and optional, without mandatory dependencies between protocols or changes to aros-mcp. Pin protocol revisions and evaluate transport, security, resource costs and independent interoperability before implementation or ABI selection. A2A and AG-UI are research directions, not implemented capabilities.

## Transport reuse and declarative UI research

Evaluate [A2UI](https://a2ui.org/) as an optional declarative presentation boundary complementary to AG-UI, including a possible native Zune renderer with explicit action authorization, bounded rendering and no arbitrary code execution. Investigate reusable HTTP/S, WS/WSS, streaming and native IPC components without requiring mcp.library or conflating protocol semantics with transport. See [OpenCode-first transport research](https://github.com/JJDSNT/aros-mcp/blob/main/docs/opencode-interoperability.md). OpenCode interoperability is currently an aros-mcp priority, not an agents.library prerequisite or a reason to delay E1. No new repository or ABI commitment.


### Shared WebSocket infrastructure

[aros-websockets](https://github.com/JJDSNT/aros-websockets) is an independent incubation project targeting optional native WS/WSS client and server infrastructure. Evaluate it for remote interfaces where justified; no mandatory dependency, no change to E1, and no application protocol semantics in the transport library.


## Shared TLS direction

The central [shared TLS infrastructure research](https://github.com/JJDSNT/aros-mcp/blob/main/AI_context/research/shared-tls-infrastructure.md) evaluates existing AROS Ports, AmiSSL/OpenSSL and generalization of mcptls.library. Prefer a common maintained TLS backend and reusable native integration over private duplicate ports. TLS remains optional; no dependency on MCP, no backend or ABI commitment, and no new TLS repository. Existing project priorities remain unchanged.
