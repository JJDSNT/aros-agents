#ifndef LIBRARIES_AGENTS_COGNITIVE_H
#define LIBRARIES_AGENTS_COGNITIVE_H

#include <libraries/agents_async.h>

struct AgentCognitive;
struct AgentCognitiveBinding;

enum AgentCognitiveMode { AGENT_COG_GENERATION = 1, AGENT_COG_TEMPORAL };
enum AgentCognitiveCode { AGENT_COG_UNAVAILABLE = 64, AGENT_COG_UNSUPPORTED, AGENT_COG_ARTIFACT };

struct AgentCognitiveModel {
    enum AgentCognitiveMode mode;
    CONST_STRPTR path; /* GGUF file for generation. */
    CONST_APTR artifact; /* LIF bytes for temporal cognition. */
    ULONG artifact_bytes;
};

struct AgentCognitiveFragment {
    CONST_APTR bytes;
    ULONG length, source, observation;
};

struct AgentCognitiveOrigin {
    ULONG source, observation, offset, length;
};

struct AgentCognitiveRequest {
    struct AgentObservation observation;
    const struct AgentCognitiveFragment *fragments;
    ULONG fragment_count, tokens;
    const double *inputs;
    ULONG input_count, ticks;
    BOOL reward;
    double reward_value, learning_rate;
};

struct AgentCognitivePolicy {
    struct AgentConfig agent;
    BOOL (*authorize_reward)(APTR context, double reward, double learning_rate);
};

/* Specify a partial sequence for a generation piece, or zero for the
 * status and terminal temporal tensor. Data is copied into caller storage.
 * A NULL destination queries metadata without copying bytes.
 */
struct AgentCognitiveResult {
    ULONG sequence;
    APTR data;
    ULONG capacity;
    ULONG available_pieces, token, bytes, last_sequence;
    LONG native_status;
    ULONG native_flags;
    enum AgentEffect effect;
    BOOL terminal;
    ULONG origin_count;
    struct AgentCognitiveOrigin origins[4];
};

/* Diagnostic accounting (SE1 R1, experimental). D3 reconciles native
 * completion records at a boundary: every live request is polled, then the
 * completion queue is drained to empty. A request whose poll was terminal
 * before the drain and whose record was not delivered is finished from the
 * poll. A missing record is an observation at that boundary, not proof that
 * it cannot arrive later: a late record is still acknowledged and counted.
 */
enum AgentCognitiveState { AGENT_COG_NORMAL = 0, AGENT_COG_DISABLED };
enum AgentCognitiveReason {
    AGENT_COG_REASON_NONE = 0,
    AGENT_COG_REASON_TABLE,   /* reconciliation table exhausted */
    AGENT_COG_REASON_LIBRARY, /* the native queue returned an unexpected status */
    AGENT_COG_REASON_CLOSE    /* the native context refused close and stopped admission */
};

/* D3 flags in AgentCognitiveResult.native_flags, above the native ones. */
#define AGENT_COG_FLAG_RECOVERED   0x40000000UL /* finished from a terminal poll */
#define AGENT_COG_FLAG_UNCONFIRMED 0x80000000UL /* library did not confirm the request */

struct AgentCognitiveAccounting {
    ULONG size;            /* set by the caller: bytes it can receive */
    ULONG state, reason;
    ULONG stray;           /* records for no live request (acknowledged) */
    ULONG orphan;          /* records for a live request D3 does not track */
    ULONG duplicate;       /* second record for one operation (never acknowledged) */
    ULONG mismatched;      /* records refused: phase or poll disagree */
    ULONG recovered;       /* operations finished from a terminal poll */
    ULONG unconfirmed;     /* operations finished with unknown effect, poll invalid */
    ULONG residue;         /* released requests whose record is unacknowledged, now */
    ULONG healed;          /* residue acknowledged by a late record */
    ULONG untracked;       /* anomalies the table could not hold */
    ULONG pending;         /* table entries in use, now */
    ULONG capacity;        /* table entries */
    ULONG acknowledged, refused; /* completion acknowledgements issued and refused */
    ULONG checks_failed;   /* fault-stage self-checks; always 0 in production */
};

#endif
