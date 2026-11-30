# Native agent subsystem

OS-first research direction: agent computing is a native AROS capability, not an application-specific framework packaged as a library. Investigate agents.library as a coherent system API for agent abstractions. Applications specialize behavior; the subsystem supplies reusable mechanisms. Remote inference does not make a locally coordinated agent external. No kernel change, mandatory daemon, model or MCP dependency.

Compare library-centric, service-centric and hybrid hosting, preserving a minimal embedded path. Logical management, control, execution and cognitive planes with cross-cutting governance are responsibilities, not binary modules. System-wide visibility requires explicit registration and ownership; private embedded agents need not register. See agent-identity.md, agent-ipc.md, system-agent-services.md, agent-resource-management.md, desktop-integration.md and meta-agents.md.

References for investigation: [AIOS](https://github.com/agiresearch/AIOS), [Fuchsia components](https://fuchsia.dev/fuchsia-src/concepts/components/v2), [Android bound services](https://developer.android.com/develop/background-work/services/bound-services), [D-Bus](https://dbus.freedesktop.org/doc/dbus-specification.html). Analogies, not adopted architectures or audited implementations.
