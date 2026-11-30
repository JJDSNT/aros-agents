# Security

Treat model output, tool results, skills and discovery as untrusted. Host policy authorizes actions, not prompts. Scope credentials, tools, paths, destinations and budgets; deny absent authority and approve sensitive effects. No arbitrary shell/ARexx by default. Protect secrets in logs/history. Study prompt injection, confused deputy, cross-session leakage, replay and exhaustion. Shared address space limits isolation; accounting is not sandboxing. Authenticated protected remote transport or trusted gateway required for production. Discovery is not authorization.

## Harness boundaries

Keep internal execution/security context separate from model-visible data. Bind approvals to capability identity and scope, not names alone. Memory, skills and middleware cannot grant authority. Revalidate artifact access and delegated authority; account for cumulative budgets across child runs. See context-engineering.md and memory-engineering.md.

## Learning governance

Treat experience-derived knowledge and shared skills as untrusted until validated for their scope; validation is not authorization. Prevent poisoning, circular evidence, cross-scope leakage and silent policy changes. Preserve provenance and support revocation. See knowledge-engineering.md and collective-learning.md.

## Native management authority

Agent identity, registration and discovery are not authorization. Meta-agents have no inherent privilege; mediate introspection, creation, delegation and revision with explicit scope, cumulative budgets and deterministic enforcement. Shared providers do not imply shared credentials or memory. Generated definitions and skills are untrusted. No kernel isolation claim. See agent-management.md and agent-evolution.md.

## Seamless experience, explicit responsibility

Do not conceal consequential agency, collect indiscriminate context or expand authority through a unified interface. Preserve scoped consent, revocation, attribution, manual control and deterministic execution. See system-context.md and system-autonomy.md.

## Perception and collective state

Scoped subscriptions, provenance, freshness, revocation and bounded delivery are required research concerns. Shared observations, hypotheses, intentions or workspace claims do not confer authority. Keep private domain state private; avoid global monitoring and broadcast. See agent-perception.md and agent-coherence.md.
