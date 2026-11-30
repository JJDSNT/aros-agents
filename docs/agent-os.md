# Agent infrastructure and operating systems

[AIOS](https://github.com/agiresearch/AIOS) README describes an agent resource layer above the host kernel and Cerebrum SDK, including scheduling, context, memory, storage and tools. Its associated papers on semantic filesystems and computer-use are further reading, not audited implementations. Investigate what belongs in a native library, optional hosting service or application; avoid boot dependencies and kernel modifications absent evidence. Exec provides tasks, ports and signals, not security isolation. DOS provides storage; bsdsocket communication; dnssd discovery; mcp.library optional tool interoperability. Discovery is not authorization. A2A delegation is separate. Compare local embedded execution with remote hosting and model services. Preserve independent deployment of aros-mcp and aros-agents.

## OS-first distinction

A native subsystem supplies agent abstractions to applications rather than requiring each application to embed its own framework. Compare Fuchsia component lifecycle, D-Bus activation, Android bound services, Apple App Intents and shared inference services. See native-agent-subsystem.md, agent-identity.md and desktop-integration.md. No claim of equivalent kernel isolation.
