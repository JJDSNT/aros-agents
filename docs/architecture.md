# Architecture hypotheses

Separate runtime, context, model adapter, tool adapter, policy and storage. Applications may embed agents or use optional agentsd. MCP is optional; native callbacks and ARexx are valid tool paths. A2A is a candidate delegation adapter. Reuse DNS-SD and MCP infrastructure rather than duplicating protocols. Investigate portable C and native Exec tasks, ports, signals, DOS and timer.device. No mandatory boot dependency or public ABI. Shared address space is not isolation. aros-mcp, MidiHub and OpenPets remain independent.
