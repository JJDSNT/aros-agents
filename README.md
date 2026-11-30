# AROS Agents

Native, embeddable agent computing infrastructure for AROS, investigating extensible runtime and harness mechanisms for agent execution, context engineering, memory, orchestration and interoperability independently of models and providers.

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

## Expanded research

- [vision](docs/vision.md)
- [harness engineering](docs/harness-engineering.md)
- [context engineering](docs/context-engineering.md)
- [memory engineering](docs/memory-engineering.md)
- [orchestration](docs/orchestration.md)
- [durable execution](docs/durable-execution.md)
- [artifacts](docs/artifacts.md)
- [evaluation](docs/evaluation.md)
- [agent os](docs/agent-os.md)

## Learning and knowledge evolution research

Investigate optional mechanisms for experience-driven improvement beyond memory retention, without requiring model training or a particular learning system.

- [learning engineering](docs/learning-engineering.md)
- [experience engineering](docs/experience-engineering.md)
- [knowledge engineering](docs/knowledge-engineering.md)
- [collective learning](docs/collective-learning.md)
- [continual learning](docs/continual-learning.md)
