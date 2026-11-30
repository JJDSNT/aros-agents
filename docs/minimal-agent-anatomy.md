# Minimal agent anatomy

Separate semantic properties from runtime representation. Candidate semantic anatomy: identifiable entity, purpose, situated state, decision behavior, possible action and lifetime. Perception and relations may be absent or implicit in a minimal private agent. Objectives can be encoded in deterministic behavior rather than stored as explicit goal objects. State may be application-owned, transient or implicit. Identity need not be globally registered or persistent. An agent need not have a dedicated task, model, memory store, run loop or user interface.

Test the boundary using counterexamples: a passive data object, unconditional event forwarder, fixed procedure, goal-directed reactive controller, persistent maintenance behavior and delegated task. The distinction is semantic, not a claim that code can automatically classify agency. Avoid adding fields solely to satisfy a conceptual diagram.

Candidate runtime responsibilities remain ownership, lifecycle, correlation, bounded event/operation handling and capability mediation where needed. Compare embedded private handles with direct callbacks and Exec messages before adding shared identity or hosting. See agent-core.md and operational-semantics.md.
