#ifndef LIBRARIES_AGENTS_COGNITIVE_H
#define LIBRARIES_AGENTS_COGNITIVE_H

#include <libraries/agents_async.h>

struct AgentCognitive;
struct AgentCognitiveBinding;

enum AgentCognitiveMode { AGENT_COG_GENERATION = 1, AGENT_COG_TEMPORAL };
enum AgentCognitiveCode {
    AGENT_COG_UNAVAILABLE = 64,
    AGENT_COG_UNSUPPORTED,
    AGENT_COG_ARTIFACT,
    AGENT_COG_CAPACITY /* the reservation would exceed budget_bytes */
};

/* Resource profile of one cognitive context (SE1 A4.4). Everything is
 * reserved once at open; submit, pump, read and consume never allocate.
 * A zero field takes its default; a NULL profile takes every default.
 * Defaults are an initial profile, not architectural limits.
 *
 *   field            default  range
 *   slots                  2  1..8      concurrent operations
 *   prompt_bytes         256  1..65536  generation prompt per slot
 *   fragments              4  1..64     prompt fragments per request
 *   window_bytes        1024  ..1 MiB   retained output bytes per slot
 *   window_pieces         64  1..65536  retained output pieces per slot
 *   piece_bytes          256  1..window_bytes  largest admitted piece
 *   vector_elements       64  1..4096   temporal input/output width ceiling
 *   budget_bytes           0  0: only the ceilings bound the reservation
 *
 * window_bytes must be at least piece_bytes. D3 also reserves one read
 * buffer of AGENT_COG_READ_BYTES (or piece_bytes, if larger): the largest
 * partial inference.library v4 publishes. It is derived from that
 * provider's implementation, not from a public contract; see
 * docs/se1-a44-storage-proposal.md, 7.2. */
struct AgentCognitiveLimits {
    ULONG slots;
    ULONG prompt_bytes;
    ULONG fragments;
    ULONG window_bytes;
    ULONG window_pieces;
    ULONG piece_bytes;
    ULONG vector_elements;
    ULONG budget_bytes;
    ULONG flags; /* 0; nonzero values are fault-stage only */
};
#define AGENT_COG_READ_BYTES 256

struct AgentCognitiveModel {
    enum AgentCognitiveMode mode;
    CONST_STRPTR path; /* GGUF file for generation. */
    CONST_APTR artifact; /* LIF bytes for temporal cognition. */
    ULONG artifact_bytes;
    const struct AgentCognitiveLimits *limits; /* NULL: defaults */
};

/* What AgentCogSize needs to know about a model: generation storage does
 * not depend on it; temporal storage depends on the two vector widths. */
struct AgentCognitiveShape {
    enum AgentCognitiveMode mode;
    ULONG input_elements, output_elements; /* temporal only */
};

/* Output retention of one generation request. HOLD (default): output is
 * kept until consumed; a full window pauses this request's native
 * producer, never another one. WINDOW: the oldest retained pieces are
 * discarded to make room; the producer never waits, and reads below the
 * window return AGENT_LOST. */
enum AgentCognitiveRetention { AGENT_COG_HOLD = 0, AGENT_COG_WINDOW };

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
    ULONG retention; /* enum AgentCognitiveRetention */
};

struct AgentCognitivePolicy {
    struct AgentConfig agent;
    BOOL (*authorize_reward)(APTR context, double reward, double learning_rate);
};

/* Specify a partial sequence for a generation piece, or zero for the
 * status and terminal temporal tensor. Data is copied into caller storage;
 * a NULL destination queries metadata without copying bytes. A piece below
 * first_sequence was consumed or discarded: AGENT_LOST. Up to
 * origin_capacity origins are copied to origins; origin_count is the total.
 */
struct AgentCognitiveResult {
    ULONG sequence;
    APTR data;
    ULONG capacity;
    ULONG available_pieces; /* last retained sequence: pieces received and kept */
    ULONG token, bytes, last_sequence;
    LONG native_status;
    ULONG native_flags;
    enum AgentEffect effect;
    BOOL terminal;
    ULONG origin_count, origin_capacity;
    struct AgentCognitiveOrigin *origins;
    ULONG first_sequence; /* oldest retained piece */
    ULONG discarded;      /* pending pieces discarded at cancellation or capacity failure */
    ULONG evicted;        /* pieces discarded by WINDOW retention */
    BOOL paused;          /* HOLD window full: the native producer waits */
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
#define AGENT_COG_FLAG_CAPACITY    0x20000000UL /* a piece exceeded piece_bytes: cancelled, never truncated */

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
    /* SE1 A4.4 resources. reserved is exactly what AgentCogSize computes
     * for this shape and profile, excluding allocator overhead. native is
     * informational: free memory consumed by inference.library's model and
     * context at open, measured, not owned by D3. */
    ULONG reserved, native;
    ULONG input_elements, output_elements;
    ULONG oversize;        /* pieces larger than piece_bytes (operation cancelled) */
    ULONG discarded;       /* pending pieces discarded, all operations */
    ULONG evicted;         /* pieces discarded by WINDOW retention */
    ULONG paused;          /* operations whose window is full, now */
    struct AgentCognitiveLimits limits; /* effective profile */
};

#endif
