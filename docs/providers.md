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
