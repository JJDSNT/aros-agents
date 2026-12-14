# SE2 protocol pin — AG-UI

Status: pin and client choice for owner review, [ISSUE-0001](../AI_context/issues/ISSUE-0001.md)
step B1. Read from primary source on 2026-12-13. Nothing implemented.

## Pinned specification

| Item | Pin |
|---|---|
| Protocol | AG-UI **1.0**; schema `$id` `https://ag-ui.com/spec/1.0/schema.json`; `PROTOCOL_VERSION = "1.0"` in the generated SDK source |
| Source | [ag-ui-protocol/ag-ui](https://github.com/ag-ui-protocol/ag-ui) tag `release/2026-11-17`, commit `c19baf7aa9423ebaf7ee5f5e8a6cb3379bab974d` |
| Packages | `@ag-ui/core` 1.0.5, `@ag-ui/client` 1.0.5, `@ag-ui/encoder` 1.0.5 |
| License | MIT (repository root `LICENSE`) |
| Normative types | `sdks/typescript/packages/core/src/generated/types.ts` at that commit, generated from the 1.0 JSON schema |

Prose on docs.ag-ui.com still labels the extended run lifecycle as
"draft" on the events page, while the 1.0 schema at the pinned commit
defines it. The pinned schema is authoritative for this adapter; the
documentation wording is recorded as a known inconsistency.

## Event subset

| Class | Events | SE2 |
|---|---|---|
| Lifecycle | `RUN_STARTED` (with `protocolVersion: "1.0"`), `RUN_FINISHED` (`outcome`: `success`, `interrupt`, `cancelled`), `RUN_ERROR` (`message`, `code`) | Required |
| Text | `TEXT_MESSAGE_START`, `TEXT_MESSAGE_CONTENT`, `TEXT_MESSAGE_END` | Required |
| Tools | `TOOL_CALL_START`, `TOOL_CALL_ARGS`, `TOOL_CALL_END`, `TOOL_CALL_RESULT` | Required |
| State | `STATE_SNAPSHOT`, `MESSAGES_SNAPSHOT` (both before an interrupt outcome) | Required |
| Later | `STATE_DELTA` (RFC 6902), `STEP_STARTED/FINISHED`, `CUSTOM` | Optional, not at the gate |
| Excluded | `*_CHUNK`, `REASONING_*`, `ACTIVITY_*`, `SUBAGENT_*`, `RAW`, binary/proto encoding | Out of Express |

Input (`RunAgentInput`): `threadId`, `runId`, `messages` (required on the
wire), `protocolVersion`, `state`, `resume`. `tools` from the client
(frontend tools) are refused at first: the agent's capabilities stay
native and explicitly authorized. `context` and `forwardedProps` are
accepted and ignored. `parentRunId` is recorded, not interpreted.

## Mapping to the SE1 session layer

| Native (SE1) | AG-UI |
|---|---|
| Session thread id / run id | `threadId` / `runId` |
| Run started | `RUN_STARTED` |
| Generation pieces (D3) | `TEXT_MESSAGE_START`, one `TEXT_MESSAGE_CONTENT` per new piece range, `TEXT_MESSAGE_END` at terminal. Pieces may split UTF-8; the adapter holds incomplete trailing bytes until the next piece or the end |
| Tool call request/result (D4 or native capability) | `TOOL_CALL_START/ARGS/END`, `TOOL_CALL_RESULT` after the native result. A request event grants no execution |
| Snapshot | `STATE_SNAPSHOT` (application serializer), `MESSAGES_SNAPSHOT` |
| Finished success / interrupt / cancelled | `RUN_FINISHED` with matching `outcome` |
| Error, unknown effect | `RUN_ERROR` with a stable `code`; unknown effect never reported as success |
| Interrupt record | `Interrupt` `{id, reason, message, toolCallId, responseSchema, expiresAt}`; reasons from the core set `tool_call`, `input_required`, `confirmation` |
| Resume | `RunAgentInput.resume[]` → SE1 resume (all interrupts, same thread, idempotent) |

## Transport

- HTTP/1.1 `POST` with `RunAgentInput` JSON, response
  `text/event-stream` (the encoder's SSE media type). Other `Accept`
  types are refused.
- **Temporary qualification transport** (owner refinement on R2): a
  minimal listener on bsdsocket in the owner task's wait set,
  loopback-first. Three separate layers: transport (listen, connection,
  HTTP framing, SSE framing), AG-UI codec (bounded JSON parse and event
  encoding), session binding. The transport interface is the only thing
  the codec sees, so shared HTTP infrastructure from AROS Sapience can
  replace it later without touching the codec or the session layer.
- JSON: bounded parser and encoder with explicit limits; choice between a
  vetted small MIT parser and a local one to be made with the transport
  increment and its license recorded.
- Disconnect ≠ cancel: a dropped SSE connection detaches the attachment;
  the run continues under its owner. Explicit cancel uses a separate
  adapter request bound to the same authentication. Whether AG-UI 1.0
  defines a standard cancel request is still to be verified; if it does,
  that path is used instead.
- Reconnect: a new attachment receives a snapshot then live events. No
  durable replay is claimed.

## Security boundaries (qualification profile)

Loopback or isolated host network only. A configured bearer token
authenticates the client; authentication is not authorization — every
action still passes the agent's `authorize`. Bounded request size,
connections, SSE queue per attachment and runs per session. The client's
identity is not forwarded to MCP.

## Independent clients

| Client | Role | Notes |
|---|---|---|
| `@ag-ui/client` 1.0.5 `HttpAgent` in a scripted host harness, validating every received event with `@ag-ui/core/schemas` 1.0.5 | **Primary qualification client** | Reference SDK, independent of this code, MIT. Deterministic and scriptable for failure paths (disconnect, cancel, overflow, malformed input, resume replay) |
| AG-UI Dojo (`apps/dojo` at the pinned commit) or a minimal CopilotKit page | Visual demonstration | License header in `apps/dojo/LICENSE` to be confirmed before use |
| [OpenBot](https://github.com/CopilotKit/OpenBot) at `a2c6f1d16eee2157ade1dbb8c8260e11ec154f09` | Optional interoperability peer, evaluated after the primary client passes | MIT (GitHub metadata). Needs PostgreSQL, Better Auth, an OAuth provider or `OPENBOT_SINGLE_USER`, Docker; private agent addresses require `AGENT_ENDPOINT_ALLOWED_HOSTS`; plain-HTTP agent endpoints not confirmed. Not a dependency |

## SE2 qualification scenarios

1. Streamed generation run: events validate against the 1.0 schema;
   text matches the native control.
2. State: snapshot before and after; reconnect mid-run receives snapshot
   then remaining events.
3. Cancellation: explicit cancel → `cancelled` outcome; disconnect alone
   does not cancel.
4. Human interaction: tool approval interrupt, approve / refuse / expire,
   duplicate resume with one native invocation.
5. Failure paths: malformed input, wrong protocol version, unauthorized
   client, queue overflow, provider failure and unknown effect, transport
   loss during the interrupt.
6. Regression of D1–D4 and SE1 suites with the adapter built and absent.

Hosted AROS networking to the host harness uses shared host resources
(TAP, fixed ports); register them in `~/aros-sdk/WORKSPACES.md` before use.
