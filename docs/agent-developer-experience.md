# Agent developer experience

Evaluate progressive adoption: private deterministic agent, specialized strategy, deferred capability, shared agent and bounded team. A developer should not need to learn shared hosting, inference, persistence or collective cognition for the private case. Provide conceptual examples first, then runnable examples after internal contracts are tested.

Compare equivalent direct Exec/application implementations and candidate library implementations. Record setup and teardown steps, required concepts, error paths, ownership mistakes, duplicated code, diagnostics, dependency count and source size. Lines of code alone are not evidence of usability. Include cancellation and failure paths in examples, not just happy paths.

Proposed vertical examples: behavioral desktop agent inspired by Pestinha (local perception and continuous behavior), MIDI specialist (event-driven native capabilities, no timing-critical inference), agentic shell (explicit command path versus delegated objective, optional inference). Start with isolated mocks; do not modify those projects or assume their integration. A successful shared contract across examples is evidence of generality, not a mandate to merge their cognition.
