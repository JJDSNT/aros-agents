# AROS Agents

Native agent runtime infrastructure for AROS, enabling applications to host, orchestrate and execute AI agents independently of models and providers.

## Vision

`agents.library` is a proposed reusable native runtime for agent execution. Applications may embed agents directly; an optional `agentsd` could host persistent agents. Neither component is required by [aros-mcp](https://github.com/JJDSNT/aros-mcp). MCP is one possible tool integration, not a prerequisite for local tools. Inference may run locally or remotely.

## Status

Research and architecture incubation only. No implementation, public ABI, portability or security claims yet.

## Documentation

- [Architecture](docs/architecture.md)
- [Research repertoire](docs/research.md)
- [Runtime and lifecycle](docs/runtime.md)
- [Models, tools and interoperability](docs/providers.md)
- [Persistent hosting](docs/hosting.md)
- [Security](docs/security.md)
- [Use cases and validation](docs/validation.md)
- [Roadmap and open decisions](docs/roadmap.md)
