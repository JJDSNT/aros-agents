# Current state

The D1 native core proposal was approved on 2026-12-08. The reviewed baseline was main at `c7e8d15`. The approved aros-inference E4 handoff is recorded at `814229f`, with ISSUE-0020 closed.

The owner accepted D1 and closed E1 on 2026-12-08. D1 qualification gaps for m68k, constrained hardware and whole-path stack high-water remain recorded. [D1 acceptance](../docs/d1-acceptance.md) · [Evidence provenance](evidence/d1/provenance.md)

The owner accepted D1 and D2 within the hosted x86_64 scope, including the unified `agents.library` v2 consolidation at `b561590`. D2 acceptance is closed. The accepted direction is one operational core and public interface, internal modularity and on-demand asynchronous allocation. The split prototype is historical evidence. The ABI remains experimental. Preserve the m68k, constrained-hardware and stack high-water gaps and the provider-quiescence recovery limits. [Unified packaging evidence](../docs/d2-consolidation.md) · [D2 functional evidence](../docs/d2-acceptance.md)

The owner approved the revised internal D3 direction at `8619506`. The native loading probe passed at `b0fa9e5`, and the unified cognition implementation landed at `fa6141a`. The hosted x86_64 generative and adaptive examples, absence and failure controls, cancellation tests and measured resource costs were accepted by the owner at the qualification scope documented in `2a69946`. D3 acceptance is closed. The original client-side prototype was preserved locally and its correlation and receipt logic informed the internal implementation. [D3 acceptance](../docs/d3-acceptance.md) · [Raw logs and provenance](evidence/d3/README.md) · [Build and verify](../docs/build-d3.md)

D4 is on hold pending aros-mcp investigation of its blocking outbound calls and their completion and quiescence contract. The draft is retained for review after that investigation. Inference E5 remains pending. [MCP investigation handoff](../docs/d4-mcp-outbound-handoff.md) · [Suspended D4 draft](../docs/d4-mcp-integration-proposal.md)
