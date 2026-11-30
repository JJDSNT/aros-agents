# Architecture hypotheses

Separate runtime, context, model adapter, tool adapter, policy and storage. Applications may embed agents or use optional agentsd. MCP is optional; native callbacks and ARexx are valid tool paths. A2A is a candidate delegation adapter. Reuse DNS-SD and MCP infrastructure rather than duplicating protocols. Investigate portable C and native Exec tasks, ports, signals, DOS and timer.device. No mandatory boot dependency or public ABI. Shared address space is not isolation. aros-mcp, MidiHub and OpenPets remain independent.

## Expanded conceptual scope

See [vision](vision.md), [harness engineering](harness-engineering.md), [context engineering](context-engineering.md), [memory](memory-engineering.md), [orchestration](orchestration.md) and [agent OS](agent-os.md). Separate reusable mechanisms from application strategies; these are research domains, not mandatory modules.

## Native subsystem planes

Logical management (introspection, composition, supervision, evolution), control (identity, lifecycle, registry, IPC, resources), execution (runtime, harness, orchestration, tools) and cognitive (models, context, memory, knowledge, learning) planes; governance crosses all planes. These are research responsibilities, not mandatory binaries. Compare library-centric, service-centric and hybrid arrangements. See native-agent-subsystem.md and meta-agents.md.

## Core dependency hypothesis

Investigate a minimal operational substrate beneath optional services and the agent ecosystem. See agent-core.md, operational-semantics.md, agent-relations.md, provider-contracts.md and concurrency-model.md. Logical planes do not mandate binary modules.

## Environment and interaction perspective

Investigate individual cognition, agent society and native environment as complementary dimensions. Separate identity, mind, embodiment and environment. Ordinary applications may contribute observable state and typed capabilities without agents. Direct deterministic paths remain available. See agentic-operating-environment.md, intent-oriented-computing.md, system-context.md and agent-embodiment.md; these are logical boundaries, not required modules.

## Situated and collective cognition

Investigate existence, perception, awareness, cognition, action, society and evolution as logical dimensions. See native-environment-anatomy.md, agent-perception.md, federated-world-models.md and collective-cognition.md. Reuse native execution and IPC; compare optional coordination strategies against direct IPC. No mandatory central world model or scheduler changes.
