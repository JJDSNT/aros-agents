# Native agent computing infrastructure

Research proposal, not an adopted ABI or implementation commitment. agents.library should be investigated as reusable native infrastructure for execution and harness construction, not a general-purpose assistant or a port of a Python framework. Distinguish SDK (developer contract), runtime (execution), harness (context and behavior around a model), and framework (higher-level composition). Applications may embed a minimal loop or specialize it. Optional agentsd may host persistent agents. No mandatory boot service, inference engine, MCP dependency or graph executor.

Research domains: lifecycle, orchestration, events, model abstraction, context, memory, tools, delegation, artifacts, governance, durability and evaluation. These are domains, not required binary modules. Prefer mechanisms over prescribed strategies; host policy remains authoritative. Compare callback-only, deferred and hosted implementations with measured resource costs. See [AIOS](https://github.com/agiresearch/AIOS) and [Cerebrum](https://github.com/agiresearch/Cerebrum) for OS-level resource abstractions, not evidence that AROS needs a new kernel.

## Learning and knowledge evolution

Extend the research scope from execution and retention to optional experience-driven learning and evolution of future behavior. Distinguish knowledge engineering (governed assets) from learning engineering (acquisition and improvement). Investigate independent execution and learning loops, including agents that only consume knowledge. See [learning engineering](learning-engineering.md). No required learning engine or external integration.

## OS-first and meta-agent computing

Investigate agents as native system abstractions independent of application interfaces, processes and model providers. Shared services and persistent hosting are optional; preserve private embedded agents. Meta-agents are ordinary agents with explicitly authorized management capabilities, not privileged system controllers. See [native subsystem](native-agent-subsystem.md) and [meta-agents](meta-agents.md).

## North star: experiential unity of OS and agency

The goal is not merely an OS supporting agents, but a native agentic operating environment whose users need not manage the distinction between OS functions and agentic assistance. Integration visible in benefits, invisible in complexity, transparent in responsibility. See agentic-operating-environment.md and agentic-user-experience.md. This vision guides prior runtime research without requiring a monolithic implementation.

## Terminology

Native Agentic Computing is the paradigm; AROS Agentic Environment is the broader operating experience; agents.library is its proposed native foundation. Retain the aros-agents repository and library names. See comparative-agent-infrastructure.md.
