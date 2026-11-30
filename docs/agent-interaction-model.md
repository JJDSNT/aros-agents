# Agent interaction model

Distinguish observations, requests, objectives, proposed actions, results and commitments by semantics, not mandatory message classes. Direct invocation may suffice for private synchronous agents. For deferred or shared interaction, compare native Exec message ports and explicit callbacks; ownership, correlation, ordering, capacity and cancellation must be documented. A port name is not identity or authority.

An observation can be stale or lost; a request can be refused; an objective need not prescribe a procedure; a commitment is not proof of effect. Do not imply reliable delivery of all events. Define overflow and resynchronization for subscriptions separately from terminal operation outcomes. Avoid global broadcasts, mandatory directories or universal message envelopes. E1 uses direct observations and results; later experiments introduce bounded queues, attachments and delegation only as needed. See agent-ipc.md and agent-perception.md.
