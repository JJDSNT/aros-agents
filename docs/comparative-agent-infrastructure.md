# Comparative agent infrastructure and terminology

## Terminology

Retain aros-agents (repository) and agents.library (proposed native API). Native Agentic Computing describes the research paradigm; AROS Agentic Environment describes the broader operating experience; AROS Agent Subsystem describes the supporting infrastructure. These labels do not prescribe binary boundaries, mandatory services or a kernel rewrite.

The native foundation for agentic computing on AROS: model-independent infrastructure for autonomous, cooperative and adaptive computational agents, designed to make agency an intrinsic property of the operating environment. This is a vision, not an implementation claim.

## Comparative research leads

- [Agent libOS](https://arxiv.org/abs/2606.03895): investigate AgentProcess, lifecycle, identity, capabilities, memory, scheduling and operation semantics; compare LLM-oriented abstractions with model-independent native agents.
- [AIOS](https://github.com/agiresearch/AIOS): compare resource management, inference and agent execution over a conventional OS.
- [AOS Core](https://aoscore.org/publications/aos-0001/): investigate governance and operational coordination boundaries.
- [JaCaMo](https://jacamo-lang.github.io/): agents, artifacts/environments and organizations; compare situated and collective cognition.
- [chonOS](https://jacamo-lang.github.io/projects): investigate embedded multi-agent operating environments.
- [AgentOS](https://docs.agentos.sh/architecture/system-architecture): investigate cognition, memory, personality and cooperation.
- [Tom Stuhl's AgentOS](https://github.com/tomstuhl/agentos): investigate alternative kernel-integrated approaches; no kernel inference requirement for AROS.
- [Windows agent infrastructure](https://learn.microsoft.com/en-us/windows/): investigate agent identity, workspace, connectors, registry, governance and containment; do not assume Windows isolation guarantees transfer to AROS.
- [Fuchsia](https://fuchsia.dev/): investigate historical Modular Framework agents, modules, shells, entity providers and activation; distinguish historical architecture from current Session Framework.

These are leads from prior comparative research, not newly verified source audits, dependencies, endorsements or claims of novelty. Reopen exact primary sources and pin revisions before deriving implementation requirements. Verify current product status, particularly Windows and Fuchsia.

## Comparison questions

Compare identity versus activation, host and UI independence, reactive versus deliberative cognition, optional inference, native capability discovery, authority and isolation, resource costs, collective organization, learning and user experience. Distinguish demonstrated functionality from proposed architecture. Test direct native baseline, no-LLM/no-MCP paths and constrained resources. Do not require a universal runtime, registry, model or central cognitive service.
