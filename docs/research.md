# Research repertoire

Candidates, not selected dependencies. Selected source/build/license files inspected; no independent builds or AROS measurements. Pin revisions and audit transitive licenses before reuse.

| Candidate | Evidence and questions |
|---|---|
| [MimiClaw](https://github.com/memovai/mimiclaw) | MIT, C, ESP-IDF/FreeRTOS, cJSON, remote inference. main/agent/agent_loop.c shows blocking loop and platform coupling. |
| [FemtoClaw](https://github.com/manjunathshiva/femtoclaw) | MIT, similar loop, not independent validation; 4/8 KiB tool output buffers, total RAM unverified. |
| [agent.cpp](https://github.com/amitverma-cf/agent.cpp) | MIT, C++20, C wrapper, optional graph/MCP/RAG/models. src/agent/arena.cpp grows dynamically; c_api.cpp has static runtime; executor/turn_executor.cpp uses filesystem and context compression. Published mock latency is not AROS footprint. |
| [Amber](https://github.com/jtrefon/amber) | Apache-2.0, C++17, curl/OpenSSL/JSON, separable core, plugins, policies, deterministic trace replay. |
| [Humanus.cpp](https://github.com/WHU-MYTH-Lab/humanus.cpp) | MIT, C++17, OpenSSL, threads, MCP coupled in build; experimental agent-as-service. |
| [Mozilla agent.cpp](https://github.com/mozilla-ai/agent.cpp) | MIT, C++17, llama.cpp dependency, optional MCP client. |
| [Wuwe](https://lkimuk.github.io/Wuwe/) | Modular architecture; audit pending. |
| [OpenClaw](https://github.com/openclaw/openclaw) | Persistent gateway, scheduler, sessions, recovery. |
| [OpenPets](https://github.com/OpenPetsHQ/openpets) | Pet Assistant, three MCP tools and leases; AROS port source unverified. |
| [Microsoft Agent Framework](https://github.com/microsoft/agent-framework) | Workflows, sessions, governance. |
| [Goose](https://github.com/block/goose) | Extensible harness; audit pending. |

Standards: [MCP](https://modelcontextprotocol.io/), [A2A](https://a2a-protocol.org/), [Agent Skills](https://agentskills.io/), [DNS-SD agent discovery draft](https://datatracker.ietf.org/doc/draft-jakab-dawn-agent-discovery-mdns/) (not RFC).

## Expanded repertoire (2026-11-30)

| Reference | Evidence and scope |
|---|---|
| LangChain | ModelRequest and middleware source; structured context and hooks. |
| LangGraph | Checkpoint base source; state/storage separation. |
| Google ADK | Runner, invocation context, session and artifact service source. |
| Deep Agents | README; higher-level harness strategies. |
| Pi | Changelog only; core/durability separation; source audit pending. |
| Letta / Mem0 | Historical memory schema and scoped memory implementation; current Letta Code README. |
| AIOS / Cerebrum | AIOS README; OS resource abstraction; papers and SDK audit pending. |
| AutoGen Core | AgentRuntime protocol source; message semantics. |
| OpenAI Agents SDK | Run context and session source; approval identity and cancellation. |
| Pydantic AI | README; typed composable capabilities and separate graph/evals. |
| Semantic Kernel / Microsoft Agent Framework | Semantic Kernel README identifies successor; direct MAF fetch failed. |
| Temporal | Retry policy documentation; source audit pending. |

See the linked domain documents in README for source URLs and proposed experiments. No new dependencies selected, no builds or measurements; pin revisions before reuse.

## Experience-driven and continual learning

Paper-level repertoire: [Reflexion](https://arxiv.org/abs/2303.11366), [ExpeL](https://arxiv.org/abs/2308.10144), [ACE](https://arxiv.org/abs/2510.04618), [ReasoningBank](https://arxiv.org/abs/2509.25140), [Agent Workflow Memory](https://arxiv.org/abs/2409.07429), [Voyager](https://arxiv.org/abs/2305.16291), [SkillNet](https://arxiv.org/abs/2603.04448), [AgentCL](https://arxiv.org/abs/2606.02461). See learning-engineering.md and linked domain documents for research questions. No implementation audit, reproduced results or selected dependencies in this round.

## OS-first and meta-agent repertoire

Documentation-level analogies: [Fuchsia](https://fuchsia.dev/fuchsia-src/concepts/components/v2), [D-Bus](https://dbus.freedesktop.org/doc/dbus-specification.html), [Android bound services](https://developer.android.com/develop/background-work/services/bound-services), [AICore](https://developer.android.com/ai/gemini-nano), [App Intents](https://developer.apple.com/documentation/appintents), [Windows AI models](https://learn.microsoft.com/en-us/windows/ai/models), [OTP supervision](https://www.erlang.org/doc/system/sup_princ.html). Paper-level repertoire: [AOS](https://arxiv.org/abs/2606.01508), [AgentKernel](https://arxiv.org/abs/2609.29647), [AgentCgroup](https://arxiv.org/abs/2602.09345), Magentic-One, ADAS, AgentVerse, DyLAN, Gödel Agent, Darwin Gödel Machine and HyperAgents (links in domain documents). Further reading: [Polaris](https://arxiv.org/abs/2603.23129), subject to verification. No new source audit, reproduced results or adopted dependencies.

## Classical agents and operational contracts

See agent-computing.md and operational-semantics.md for FIPA/JADE, Jason/BDI, seL4 minimality, Orleans virtual actors, SCXML and Reactive Streams; concurrency-model.md for Akka and OTP. These are research leads and semantic analogies, not source audits or adopted dependencies.

## Agentic environment and human interaction repertoire

See the new environment research documents for JaCaMo/CArtAgO/MOISE, Brooks, Soar, LIDA, Weiser, Horvitz, Lumiere, App Intents, ARexx and MAPE-K. Pestinha and OpenPets are contrasting behavioral and assistant cases. References are research leads, not audited implementations or adopted dependencies.

## Situated and collective cognition repertoire

See situational-awareness.md (Endsley), collective-cognition.md (Hearsay-II, Distributed Hearsay-II, Linda), attention-engineering.md (Global Workspace/LIDA), intentional-hybrid-cognition.md (BDI/3T), and agent-coherence.md. These are research leads, not adopted dependencies or audited implementations.

## Comparative agent infrastructure

See [comparative agent infrastructure and terminology](comparative-agent-infrastructure.md) for Agent libOS, AIOS, AOS Core, JaCaMo, chonOS, AgentOS, Windows and historical Fuchsia Modular research leads. Verify primary sources before deriving requirements.

[Warp](warp-reference.md) is a comparative reference for incremental agentic interaction, surface independence and measured improvement; not a native OS architecture or dependency.

## Native agent-oriented programming

See [AOP](agent-oriented-programming.md), [minimal anatomy](minimal-agent-anatomy.md), [programming model](agent-programming-model.md), [developer experience](agent-developer-experience.md) and [computational proportionality](computational-proportionality.md). Classical AOP references are comparative leads, not adopted languages.
