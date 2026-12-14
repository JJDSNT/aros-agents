# AROS Agents

Native agent computing infrastructure for AROS, investigating agents as system-level computational abstractions with reusable mechanisms for execution, cognition, communication, learning, composition and resource management, independently of models and providers.

## Vision

`agents.library` is a proposed native system API for agent computing, not an application-specific framework. The OS supplies reusable mechanisms; applications specialize behavior. Remote inference does not make a locally coordinated agent external. Applications may embed agents directly; an optional `agentsd` could host persistent agents. Neither component is required by [aros-mcp](https://github.com/JJDSNT/aros-mcp). MCP is one possible tool integration, not a prerequisite for local tools. Inference may run locally or remotely.

## Interoperability research

The proposed native runtime is independent of external protocols. Optional adapters are research directions for MCP (agents and capabilities), A2A (agent-to-agent collaboration) and AG-UI (agent-to-user-interface interaction). Native IPC and native GUI toolkits remain independent of these protocols. See [protocol boundaries](docs/providers.md#optional-a2a-and-ag-ui-interoperability).

## Status

D1 implements an experimental disk-loadable `agents.library` for private deterministic agents. D1 is accepted on hosted x86_64 AROS and E1 is closed. The functional delivery track D1–D4 complements the research and experimental tracks. Broader research remains preserved without future delivery numbering. D4 is the strategic integration milestone before aros-inference E5 consolidation. [Build and verify D1](docs/build-d1.md) · [D1 acceptance evidence](docs/d1-acceptance.md) · [Functional delivery roadmap](docs/delivery-roadmap.md)

D2 is accepted on hosted x86_64 AROS. It adds native deferred operations and bounded subscriptions to the same `agents.library`, with asynchronous allocation on demand. [D3 proposal](docs/d3-cognitive-provider-proposal.md) [Build and verify D2](docs/build-d2.md) · [Unified packaging evidence](docs/d2-consolidation.md) · [D2 functional evidence](docs/d2-acceptance.md)

D3 adds optional native cognition inside the unified library. D3 is accepted on hosted x86_64 AROS. [Build and verify D3](docs/build-d3.md) · [D3 acceptance evidence](docs/d3-acceptance.md)

D4 is pending investigation of outbound execution in aros-mcp. [MCP investigation handoff](docs/d4-mcp-outbound-handoff.md)

## Documentation

- [Architecture](docs/architecture.md)
- [Research repertoire](docs/research.md)
- [Runtime and lifecycle](docs/runtime.md)
- [Models, tools and interoperability](docs/providers.md)
- [Persistent hosting](docs/hosting.md)
- [Security](docs/security.md)
- [Use cases and validation](docs/validation.md)
- [Roadmap and open decisions](docs/roadmap.md)
- [Functional delivery roadmap (D1–D4)](docs/delivery-roadmap.md)
- [Research scope traceability](docs/scope-traceability.md)
- [Agents Express (SE1–SE2)](docs/express-roadmap.md) · [SE1 foundation audit](docs/se1-foundation-audit.md) · [SE1 proposal](docs/se1-proposal.md) · [SE2 protocol pin](docs/se2-protocol-pin.md)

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

## Native agent subsystem research

- [native agent subsystem](docs/native-agent-subsystem.md)
- [agent identity](docs/agent-identity.md)
- [agent ipc](docs/agent-ipc.md)
- [system agent services](docs/system-agent-services.md)
- [agent resource management](docs/agent-resource-management.md)
- [desktop integration](docs/desktop-integration.md)

## Meta-agent computing research

- [meta agents](docs/meta-agents.md)
- [agent management](docs/agent-management.md)
- [agent composition](docs/agent-composition.md)
- [agent supervision](docs/agent-supervision.md)
- [agent evolution](docs/agent-evolution.md)
- [metacognition](docs/metacognition.md)

## Core semantics and validation research

- [agent computing](docs/agent-computing.md)
- [agent core](docs/agent-core.md)
- [operational semantics](docs/operational-semantics.md)
- [agent relations](docs/agent-relations.md)
- [provider contracts](docs/provider-contracts.md)
- [concurrency model](docs/concurrency-model.md)
- [research decisions](docs/research-decisions.md)
- [core experiments](docs/core-experiments.md)

## Native agentic operating environment — project north star

Make OS functionality and native agentic intelligence a coherent user experience, without requiring users to manage their boundary. agents.library is the native foundation; external agent interoperability is complementary. Preserve manual control, deterministic paths and transparent responsibility.

- [agentic operating environment](docs/agentic-operating-environment.md)
- [ambient intelligence](docs/ambient-intelligence.md)
- [mixed initiative computing](docs/mixed-initiative-computing.md)
- [intent oriented computing](docs/intent-oriented-computing.md)
- [system context](docs/system-context.md)
- [agent embodiment](docs/agent-embodiment.md)
- [agentic user experience](docs/agentic-user-experience.md)
- [system autonomy](docs/system-autonomy.md)
- [agentic seamlessness](docs/agentic-seamlessness.md)

## Native environment and collective cognition research

- [native environment anatomy](docs/native-environment-anatomy.md)
- [agent existence](docs/agent-existence.md)
- [agent perception](docs/agent-perception.md)
- [situational awareness](docs/situational-awareness.md)
- [federated world models](docs/federated-world-models.md)
- [collective cognition](docs/collective-cognition.md)
- [attention engineering](docs/attention-engineering.md)
- [intentional hybrid cognition](docs/intentional-hybrid-cognition.md)
- [agent coherence](docs/agent-coherence.md)
- [emergent system identity](docs/emergent-system-identity.md)

## Native Agentic Computing

The native foundation for agentic computing on AROS. See [comparative agent infrastructure and terminology](docs/comparative-agent-infrastructure.md) for the distinction between the library, subsystem, environment and paradigm, and comparative research leads.

## Simplicity and incremental adoption

- [Recovering simplicity and scope](docs/simplicity-and-scope.md)
- [Warp reference](docs/warp-reference.md)

## Native agent-oriented programming

- [Agent-oriented programming](docs/agent-oriented-programming.md)
- [Minimal agent anatomy](docs/minimal-agent-anatomy.md)
- [Agent programming model](docs/agent-programming-model.md)
- [Developer experience](docs/agent-developer-experience.md)
- [Computational proportionality](docs/computational-proportionality.md)

## Operational model convergence

- [State model](docs/agent-state-model.md)
- [Lifecycle model](docs/agent-lifecycle-model.md)
- [Execution model](docs/agent-execution-model.md)
- [Interaction model](docs/agent-interaction-model.md)
- [Capability model](docs/agent-capability-model.md)
- [E1 experiment protocol](docs/e1-experiment-protocol.md)
