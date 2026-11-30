# Agent capability model

Separate a capability description, its implementation/provider, authority to invoke it and the lifetime of that authority. A strategy may propose an action but cannot grant itself authority. In E1, compare a directly bound native function with an explicitly scoped binding and deterministic admission check. No global registry, generic JSON invocation or MCP requirement. Typed domain contracts remain distinct.

Investigate binding validity, argument validation, effect classification, revocation, provider removal and outstanding references. Recheck relevant authority at admission; define what revocation means for already accepted work and do not promise rollback. Record known applied, known not applied or unknown effects when applicable. Delegation cannot amplify rights or bypass aggregate budgets. Shared-address-space checks are cooperative enforcement, not hard isolation against arbitrary native code.

Keep the synchronous private case small; add deferred provider lifetime and correlation in E2/E3. Compare direct native invocation and measure overhead. No public capability object layout selected.
