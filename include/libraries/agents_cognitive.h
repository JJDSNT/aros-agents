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

#endif
