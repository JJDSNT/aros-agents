/* SE1 A4.4: D3 output storage, retention and resource profiles on native
 * hosted AROS.
 *
 *   d3store ring       window unit checks and a seeded model-based fuzz
 *   d3store limits     profile validation, sizing query, budgets (no model)
 *   d3store gen        SYS:d3.model (GGUF): direct control, then 128-token
 *                      HOLD and WINDOW streams, wraparound under byte and
 *                      piece limits, oversize pieces, cancel while full,
 *                      sizing versus reservation and measured profiles
 *   d3store rollback   fault-stage library: failed reservation and failure
 *                      after every resource exists, then a clean open
 *   d3store wide       Agents-owned synthetic LIF models of 30x55, 64x64
 *                      and 65x65 (SYS:wide*.lif): D3 against direct control
 */
#include <exec/memory.h>
#include <proto/agents.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/inference.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cognitive_window.h"

#define CHECK(expr) do { if (!(expr)) { printf("FAIL line %d: %s\n", __LINE__, #expr); \
    fflush(stdout); return 20; } } while (0)

struct Library *AgentsBase, *InferenceBase;

static const char prompt[] = "The capital of France is";
enum { LONG_TOKENS = 128, PIECE_MAX = 256 };

/* Direct native control: the stream inference.library produces alone. */
static struct {
    ULONG count;
    ULONG token[LONG_TOKENS], bytes[LONG_TOKENS], offset[LONG_TOKENS];
    UBYTE data[LONG_TOKENS * PIECE_MAX];
} ref;

/* ---- ring ---------------------------------------------------------------- */

static ULONG seed = 12345;
static ULONG next_random(ULONG bound)
{
    seed = seed * 1103515245UL + 12345UL;
    return (seed >> 8) % bound;
}

static int ring(void)
{
    /* Byte limit reached before the piece limit, then the piece limit. */
    UBYTE bytes[7];
    struct CogIndex index[3];
    struct CogWindow w;
    UBYTE out[8];
    cog_window_init(&w, bytes, index, sizeof(bytes), 3);
    CHECK(cog_window_room(&w, 7) && !cog_window_room(&w, 8));
    cog_window_put(&w, (const UBYTE *)"abc", 3, 1);
    cog_window_put(&w, (const UBYTE *)"de", 2, 2);
    CHECK(cog_window_drop(&w) && w.floor == 2 && w.used == 2 && w.start == 3);
    cog_window_put(&w, (const UBYTE *)"WXYZ", 4, 3); /* offset 5: two bytes, then wraps */
    const struct CogIndex *e = cog_window_find(&w, 3);
    CHECK(e && e->offset == 5 && e->bytes == 4 && e->token == 3);
    cog_window_copy(&w, e, out);
    CHECK(!memcmp(out, "WXYZ", 4) && bytes[0] == 'Y' && bytes[1] == 'Z');
    CHECK(!cog_window_room(&w, 2) && cog_window_room(&w, 1)); /* bytes bind: 6 of 7 used */
    cog_window_put(&w, (const UBYTE *)"!", 1, 4);
    CHECK(!cog_window_room(&w, 0));                             /* pieces bind: 3 of 3 */
    CHECK(!cog_window_find(&w, 1) && !cog_window_find(&w, 5) && cog_window_find(&w, 2));
    while (cog_window_drop(&w))
        ;
    CHECK(!w.used && w.floor == 5 && !cog_window_count(&w) && cog_window_room(&w, 7));
    cog_window_put(&w, (const UBYTE *)"", 0, 5);                /* zero bytes: index only */
    CHECK(cog_window_count(&w) == 1 && !w.used);

    /* Seeded fuzz against a reference model: FIFO admission, drops, reads. */
    enum { CAP = 61, PIECES = 9, OPS = 200000 };
    static UBYTE fuzz_bytes[CAP], model[PIECES][32], scratch[32];
    static ULONG model_len[PIECES];
    static struct CogIndex fuzz_index[PIECES];
    ULONG used = 0, wraps = 0, byte_bound = 0, piece_bound = 0;
    cog_window_init(&w, fuzz_bytes, fuzz_index, CAP, PIECES);
    for (ULONG op = 0; op < OPS; ++op) {
        ULONG count = cog_window_count(&w);
        if (next_random(3)) {
            ULONG n = next_random(33);
            BOOL room = count < PIECES && n <= CAP - used;
            CHECK(cog_window_room(&w, n) == room);
            if (!room) {
                byte_bound += count < PIECES;
                piece_bound += count == PIECES;
                continue;
            }
            ULONG slot = (w.head + 1) % PIECES;
            for (ULONG i = 0; i < n; ++i)
                model[slot][i] = (UBYTE)next_random(256);
            model_len[slot] = n;
            ULONG offset = (w.start + w.used) % CAP;
            wraps += offset + n > CAP;
            cog_window_put(&w, model[slot], n, w.head + 1);
            used += n;
        } else if (count) {
            used -= model_len[w.floor % PIECES];
            CHECK(cog_window_drop(&w));
        }
        CHECK(w.used == used && cog_window_count(&w) <= PIECES && w.used <= CAP);
        for (ULONG seq = w.floor; seq <= w.head; ++seq) {
            const struct CogIndex *piece = cog_window_find(&w, seq);
            CHECK(piece && piece->token == seq && piece->bytes == model_len[seq % PIECES]);
            cog_window_copy(&w, piece, scratch);
            CHECK(!memcmp(scratch, model[seq % PIECES], piece->bytes));
        }
    }
    printf("METRIC ring ops=%u pieces=%lu wraps=%lu byte_bound=%lu piece_bound=%lu\n", OPS,
           (unsigned long)w.head, (unsigned long)wraps, (unsigned long)byte_bound,
           (unsigned long)piece_bound);
    CHECK(wraps > 1000 && byte_bound > 1000 && piece_bound > 1000);
    puts("PASS window: wraparound copies, byte and piece limits, FIFO reuse, seeded fuzz against a model");
    return 0;
}

/* ---- shared D3 plumbing --------------------------------------------------- */

struct Policy { BOOL permitted; };

static enum AgentDecision decide(APTR data, const struct AgentObservation *obs, struct AgentAction *action)
{
    (void)data;
    *action = (struct AgentAction){1, obs->value};
    return AGENT_PROPOSE;
}

static BOOL allow(APTR data, const struct AgentAction *action)
{
    (void)action;
    return ((struct Policy *)data)->permitted;
}

static struct Policy permitted = {TRUE};

static struct AgentCognitivePolicy make_policy(void)
{
    return (struct AgentCognitivePolicy){.agent = {.objective = AGENT_MAINTENANCE,
        .decide = decide, .capability = 1, .validate = allow, .authorize = allow,
        .capability_context = &permitted}};
}

static LONG pump(struct AgentAsync *agents)
{
    LONG status;
    do {
        status = AgentAsyncPump(agents, 4);
    } while (status == AGENT_MORE);
    return status;
}

static int accounting(struct AgentCognitive *cog, struct AgentCognitiveAccounting *a)
{
    memset(a, 0, sizeof(*a));
    a->size = sizeof(*a);
    CHECK(AgentCogAccounting(cog, a) == AGENT_OK && a->size == sizeof(*a));
    return 0;
}

static void *load(const char *path, ULONG *size)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return NULL;
    unsigned char *bytes = malloc(1 << 20);
    *size = bytes ? fread(bytes, 1, 1 << 20, file) : 0;
    const int complete = feof(file) && !ferror(file);
    fclose(file);
    if (!complete || !*size) {
        free(bytes);
        return NULL;
    }
    return bytes;
}

/* ---- limits --------------------------------------------------------------- */

static int limits(void)
{
    const struct AgentCognitiveShape gen = {AGENT_COG_GENERATION, 0, 0};
    struct AgentCognitiveShape snn = {AGENT_COG_TEMPORAL, 30, 55};
    struct AgentCognitiveLimits l = {0};
    ULONG bytes = 1, defaults, zeroes;
    CHECK(AgentCogSize(NULL, NULL, &bytes) == AGENT_INVALID && !bytes);
    CHECK(AgentCogSize(&gen, NULL, NULL) == AGENT_INVALID);
    CHECK(AgentCogSize(&gen, NULL, &defaults) == AGENT_OK && defaults);
    CHECK(AgentCogSize(&gen, &l, &zeroes) == AGENT_OK && zeroes == defaults);
    struct AgentCognitiveShape bad = {7, 0, 0};
    CHECK(AgentCogSize(&bad, NULL, &bytes) == AGENT_INVALID);

    /* Every ceiling accepted at its edge and refused above it. */
    static const struct { ULONG field, edge; } edges[] = {
        {0, 8}, {1, 65536}, {2, 64}, {3, 1UL << 20}, {4, 65536}, {6, 4096}};
    for (ULONG i = 0; i < sizeof(edges) / sizeof(edges[0]); ++i) {
        struct AgentCognitiveLimits edge = {0};
        ULONG *field = &edge.slots;
        field[edges[i].field] = edges[i].edge;
        CHECK(AgentCogSize(&gen, &edge, &bytes) == AGENT_OK && bytes);
        field[edges[i].field] = edges[i].edge + 1;
        CHECK(AgentCogSize(&gen, &edge, &bytes) == AGENT_INVALID && !bytes);
    }
    struct AgentCognitiveLimits ceiling = {8, 65536, 64, 1UL << 20, 65536, 1UL << 20, 4096, 0, 0};
    ULONG largest;
    CHECK(AgentCogSize(&gen, &ceiling, &largest) == AGENT_OK);
    l = (struct AgentCognitiveLimits){.window_bytes = 128, .piece_bytes = 129};
    CHECK(AgentCogSize(&gen, &l, &bytes) == AGENT_INVALID);
    l.piece_bytes = 0; /* a small window admits pieces up to its own size */
    CHECK(AgentCogSize(&gen, &l, &bytes) == AGENT_OK);
    l.flags = 3;       /* never valid; 1 and 2 are fault-stage only */
    CHECK(AgentCogSize(&gen, &l, &bytes) == AGENT_INVALID);

    /* Budget: the size is reported with the refusal. */
    l = (struct AgentCognitiveLimits){.budget_bytes = defaults - 1};
    CHECK(AgentCogSize(&gen, &l, &bytes) == AGENT_COG_CAPACITY && bytes == defaults);
    l.budget_bytes = defaults;
    CHECK(AgentCogSize(&gen, &l, &bytes) == AGENT_OK && bytes == defaults);

    /* Temporal sizes depend on the widths, within the width ceiling. */
    ULONG wide, narrow;
    CHECK(AgentCogSize(&snn, NULL, &wide) == AGENT_OK);
    snn.input_elements = 1;
    snn.output_elements = 3;
    CHECK(AgentCogSize(&snn, NULL, &narrow) == AGENT_OK);
    CHECK(wide - narrow == 2 * (8 * ((30 + 55) - (1 + 3))));
    snn.output_elements = 65;
    CHECK(AgentCogSize(&snn, NULL, &bytes) == AGENT_COG_UNSUPPORTED);
    l = (struct AgentCognitiveLimits){.vector_elements = 65};
    CHECK(AgentCogSize(&snn, &l, &bytes) == AGENT_OK);
    snn.input_elements = 0;
    CHECK(AgentCogSize(&snn, &l, &bytes) == AGENT_COG_UNSUPPORTED);

    /* Formula table: per-slot generation storage is prompt + 16 x fragments
     * + 12 x pieces + window bytes, each rounded to 8. */
    static const struct { const char *name; struct AgentCognitiveLimits l; } profiles[] = {
        {"small", {1, 64, 1, 256, 16, 0, 0, 0, 0}},
        {"default", {0}},
        {"long-stream", {2, 256, 4, 4096, 256, 0, 0, 0, 0}},
        {"ceiling", {8, 65536, 64, 1UL << 20, 65536, 1UL << 20, 4096, 0, 0}},
    };
    for (ULONG i = 0; i < sizeof(profiles) / sizeof(profiles[0]); ++i) {
        const struct AgentCognitiveLimits *p = &profiles[i].l;
        CHECK(AgentCogSize(&gen, p, &bytes) == AGENT_OK);
        const ULONG slots = p->slots ? p->slots : 2;
        const ULONG slot = ((p->prompt_bytes ? p->prompt_bytes : 256) + 7) / 8 * 8 +
            16 * (p->fragments ? p->fragments : 4) +
            ((12 * (p->window_pieces ? p->window_pieces : 64)) + 7) / 8 * 8 +
            ((p->window_bytes ? p->window_bytes : 1024) + 7) / 8 * 8;
        printf("SIZE generation %s slots=%lu per_slot=%lu total=%lu fixed=%lu\n", profiles[i].name,
               (unsigned long)slots, (unsigned long)slot, (unsigned long)bytes,
               (unsigned long)(bytes - slots * slot));
    }
    printf("SIZE temporal 30x55 default=%lu 1x3=%lu\n", (unsigned long)wide, (unsigned long)narrow);
    puts("PASS profile ceilings at and above each edge, budgets, temporal widths, sizing table");
    return 0;
}

/* ---- generation ---------------------------------------------------------- */

static int direct_reference(void)
{
    struct InfModel *model;
    struct InfContext *context;
    struct InfSession *session;
    CHECK(InfLoadModelFile(INF_BACKEND_LLAMA_CPU, INF_FORMAT_GGUF_V3, (CONST_STRPTR)"SYS:d3.model",
                           &model) == INF_OK);
    CHECK(InfCreateContext(&context) == INF_OK && InfCreateSession(model, &session, NULL) == INF_OK);
    struct InfGeneration options = {sizeof(options), prompt, sizeof(prompt) - 1, LONG_TOKENS};
    struct InfRequestID id;
    CHECK(InfSubmitGenerationA(context, session, &options, &id) == INF_OK);
    ULONG at = 0;
    for (;;) {
        struct InfPartial part;
        LONG status = InfGetPartial(context, &id, &part, ref.data + at, PIECE_MAX);
        if (status == INF_OK) {
            CHECK(part.sequence == ref.count + 1 && ref.count < LONG_TOKENS);
            ref.token[ref.count] = part.element_id;
            ref.bytes[ref.count] = part.bytes;
            ref.offset[ref.count++] = at;
            at += part.bytes;
            CHECK(InfAckPartial(context, &id, part.sequence) == INF_OK);
            continue;
        }
        CHECK(status == INF_EMPTY);
        struct InfAsyncStatus done;
        if (InfPollRequest(context, &id, &done) == INF_OK && done.phase == INF_ASYNC_TERMINAL) {
            ULONG last;
            CHECK(InfGetLastSequence(context, &id, &last) == INF_OK);
            if (last == ref.count) {
                CHECK(done.status == INF_OK);
                break;
            }
        }
        Wait(InfCompletionSignal(context));
    }
    struct InfAsyncStatus record;
    while (InfGetCompletion(context, &record) != INF_OK)
        Wait(InfCompletionSignal(context));
    CHECK(InfAckCompletion(context, &id) == INF_OK && InfReleaseRequest(context, &id) == INF_OK);
    CHECK(InfCloseContext(context) == INF_OK && InfReleaseSession(session) == INF_OK &&
          InfReleaseModel(model) == INF_OK);
    printf("REFERENCE direct tokens=%lu bytes=%lu\n", (unsigned long)ref.count, (unsigned long)at);
    CHECK(ref.count >= 64);
    return 0;
}

struct Gen {
    struct AgentAsync *agents;
    struct AgentCognitive *cog;
    struct AgentCognitiveBinding *a, *b;
};

static int gen_open(struct Gen *g, const struct AgentCognitiveLimits *l)
{
    struct AgentAsyncLimits limits = {4, 2, 1, 0, 0, 0, 0};
    struct AgentCognitiveModel model = {.mode = AGENT_COG_GENERATION,
                                        .path = (CONST_STRPTR)"SYS:d3.model", .limits = l};
    struct AgentCognitivePolicy policy = make_policy();
    memset(g, 0, sizeof(*g));
    CHECK(AgentAsyncOpen(&limits, &g->agents) == AGENT_OK);
    CHECK(AgentCogOpen(g->agents, &model, &g->cog) == AGENT_OK);
    CHECK(AgentCogBind(g->cog, &policy, &g->a) == AGENT_OK);
    if (!l || !l->slots || l->slots > 1)
        CHECK(AgentCogBind(g->cog, &policy, &g->b) == AGENT_OK);
    return 0;
}

static int gen_close(struct Gen *g)
{
    CHECK(AgentCogUnbind(g->a) == AGENT_OK && (!g->b || AgentCogUnbind(g->b) == AGENT_OK));
    CHECK(AgentCogClose(g->cog) == AGENT_OK && AgentAsyncClose(g->agents) == AGENT_OK);
    return 0;
}

static int submit(struct Gen *g, struct AgentCognitiveBinding *b, ULONG tokens, ULONG retention, ULONG *id)
{
    struct AgentCognitiveFragment fragment = {prompt, sizeof(prompt) - 1, 1, 1};
    struct AgentCognitiveRequest request = {.observation = {1, 1}, .fragments = &fragment,
        .fragment_count = 1, .tokens = tokens, .retention = retention};
    CHECK(AgentCogSubmit(b, &request, id) == AGENT_PENDING);
    (void)g;
    return 0;
}

static int compare_piece(struct Gen *g, ULONG id, ULONG sequence)
{
    UBYTE bytes[PIECE_MAX];
    struct AgentCognitiveResult r = {.sequence = sequence, .data = bytes, .capacity = sizeof(bytes)};
    CHECK(sequence <= ref.count && AgentCogRead(g->cog, id, &r) == AGENT_OK);
    CHECK(r.token == ref.token[sequence - 1] && r.bytes == ref.bytes[sequence - 1] &&
          !memcmp(bytes, ref.data + ref.offset[sequence - 1], r.bytes));
    return 0;
}

struct Stream {
    ULONG read, pauses, max_pieces, max_bytes, pumps;
    struct AgentCognitiveResult last;
};

/* Read every piece as it appears; consume only when the producer pauses
 * (HOLD), so the window is exercised at its limits. */
static int drain(struct Gen *g, ULONG id, BOOL consume, struct Stream *s)
{
    memset(s, 0, sizeof(*s));
    for (;;) {
        CHECK(pump(g->agents) == AGENT_OK);
        s->pumps++;
        struct AgentCognitiveResult r = {0};
        CHECK(AgentCogRead(g->cog, id, &r) == AGENT_OK);
        if (r.available_pieces >= r.first_sequence) {
            ULONG pieces = r.available_pieces - r.first_sequence + 1, bytes = 0;
            for (ULONG seq = r.first_sequence; seq <= r.available_pieces; ++seq)
                bytes += ref.bytes[seq - 1];
            s->max_pieces = pieces > s->max_pieces ? pieces : s->max_pieces;
            s->max_bytes = bytes > s->max_bytes ? bytes : s->max_bytes;
        }
        while (s->read < r.available_pieces)
            CHECK(!compare_piece(g, id, ++s->read));
        if (r.terminal) {
            s->last = r;
            return 0;
        }
        if (r.paused && consume) {
            s->pauses++;
            CHECK(AgentCogConsume(g->cog, id, s->read) == AGENT_OK);
            continue;
        }
        CHECK(!r.paused || !consume);
        Wait(AgentAsyncSignal(g->agents));
    }
}

static int hold_stream(const char *name, const struct AgentCognitiveLimits *l, ULONG tokens)
{
    struct Gen g;
    struct Stream s;
    ULONG id;
    CHECK(!gen_open(&g, l));
    struct AgentCognitiveAccounting a;
    CHECK(!accounting(g.cog, &a));
    CHECK(!submit(&g, g.a, tokens, AGENT_COG_HOLD, &id));
    CHECK(!drain(&g, id, TRUE, &s));
    CHECK(s.last.native_status == INF_OK && s.last.last_sequence == (tokens < ref.count ? tokens : ref.count) &&
          s.read == s.last.last_sequence && !s.last.discarded && !s.last.evicted);
    CHECK(s.max_pieces <= a.limits.window_pieces && s.max_bytes <= a.limits.window_bytes);
    CHECK(AgentCogConsume(g.cog, id, s.read) == AGENT_OK && AgentCogConsume(g.cog, id, s.read + 1) == AGENT_INVALID);
    struct AgentCognitiveResult r = {.sequence = 1};
    CHECK(AgentCogRead(g.cog, id, &r) == AGENT_LOST);
    CHECK(AgentCogRelease(g.cog, id) == AGENT_OK);
    printf("STREAM %s tokens=%lu window=%lu/%lu pauses=%lu max_pieces=%lu max_bytes=%lu pumps=%lu\n",
           name, (unsigned long)s.read, (unsigned long)a.limits.window_pieces,
           (unsigned long)a.limits.window_bytes, (unsigned long)s.pauses,
           (unsigned long)s.max_pieces, (unsigned long)s.max_bytes, (unsigned long)s.pumps);
    CHECK(s.pauses > 0);
    CHECK(!gen_close(&g));
    return 0;
}

static int window_stream(void)
{
    struct AgentCognitiveLimits l = {.window_pieces = 8};
    struct Gen g;
    ULONG id;
    CHECK(!gen_open(&g, &l));
    CHECK(!submit(&g, g.a, LONG_TOKENS, AGENT_COG_WINDOW, &id));
    struct AgentCognitiveResult r = {0};
    for (;;) {
        CHECK(pump(g.agents) == AGENT_OK);
        CHECK(AgentCogRead(g.cog, id, &r) == AGENT_OK && !r.paused);
        if (r.terminal)
            break;
        Wait(AgentAsyncSignal(g.agents));
    }
    CHECK(r.native_status == INF_OK && r.last_sequence == ref.count && r.available_pieces == ref.count);
    CHECK(r.first_sequence == ref.count - 7 && r.evicted == ref.count - 8 && !r.discarded);
    for (ULONG seq = 1; seq < r.first_sequence; ++seq) {
        struct AgentCognitiveResult lost = {.sequence = seq};
        CHECK(AgentCogRead(g.cog, id, &lost) == AGENT_LOST);
    }
    for (ULONG seq = r.first_sequence; seq <= ref.count; ++seq)
        CHECK(!compare_piece(&g, id, seq));
    struct AgentCognitiveAccounting a;
    CHECK(!accounting(g.cog, &a) && a.evicted == ref.count - 8 && !a.paused);
    CHECK(AgentCogRelease(g.cog, id) == AGENT_OK);
    printf("STREAM window tokens=%lu retained=8 evicted=%lu\n", (unsigned long)ref.count,
           (unsigned long)r.evicted);
    CHECK(!gen_close(&g));
    puts("PASS WINDOW retention: producer never paused, oldest pieces evicted and LOST, newest retained with parity");
    return 0;
}

static int oversize(void)
{
    struct AgentCognitiveLimits l = {.window_bytes = 64, .piece_bytes = 4};
    struct Gen g;
    struct Stream s;
    ULONG id;
    ULONG first_large = 0;
    while (first_large < ref.count && ref.bytes[first_large] <= 4)
        first_large++;
    CHECK(first_large < ref.count);
    CHECK(!gen_open(&g, &l));
    CHECK(!submit(&g, g.a, 16, AGENT_COG_HOLD, &id));
    CHECK(!drain(&g, id, TRUE, &s));
    struct AgentCognitiveResult *r = &s.last;
    CHECK((r->native_flags & AGENT_COG_FLAG_CAPACITY) && r->available_pieces == first_large &&
          r->discarded >= 1 && r->last_sequence == r->available_pieces + r->discarded);
    CHECK(r->native_status == INF_CANCELED || r->native_status == INF_OK);
    struct AgentCognitiveAccounting a;
    CHECK(!accounting(g.cog, &a) && a.oversize == 1 && a.discarded == r->discarded);
    printf("CAPACITY oversize piece=%lu bytes>4 stored=%lu discarded=%lu status=%ld\n",
           (unsigned long)ref.bytes[first_large], (unsigned long)r->available_pieces,
           (unsigned long)r->discarded, (long)r->native_status);
    CHECK(AgentCogRelease(g.cog, id) == AGENT_OK);
    CHECK(!gen_close(&g));
    puts("PASS capacity: a piece over piece_bytes cancels the operation, is discarded and counted, "
         "earlier pieces stay readable; small caller buffers refused");
    return 0;
}

static int cancel_full(void)
{
    struct AgentCognitiveLimits l = {.window_pieces = 4};
    struct Gen g;
    ULONG id, peer;
    CHECK(!gen_open(&g, &l));
    CHECK(!submit(&g, g.a, 16, AGENT_COG_HOLD, &id));
    struct AgentCognitiveResult r = {0};
    for (;;) {
        CHECK(pump(g.agents) == AGENT_OK);
        CHECK(AgentCogRead(g.cog, id, &r) == AGENT_OK && !r.terminal);
        if (r.paused)
            break;
        Wait(AgentAsyncSignal(g.agents));
    }
    struct AgentCognitiveAccounting a;
    CHECK(!accounting(g.cog, &a) && a.paused == 1 && r.available_pieces == 4);
    /* The paused producer does not hold up its peer on the same context. */
    CHECK(!submit(&g, g.b, 2, AGENT_COG_HOLD, &peer));
    struct Stream s;
    CHECK(!drain(&g, peer, TRUE, &s) && s.last.native_status == INF_OK && s.read == 2);
    CHECK(AgentCogRelease(g.cog, peer) == AGENT_OK);
    CHECK(AgentCogRead(g.cog, id, &r) == AGENT_OK && r.paused && !r.terminal);
    CHECK(AgentCogRelease(g.cog, id) == AGENT_BUSY);
    /* A caller buffer smaller than the piece is refused, never truncated. */
    UBYTE small[1];
    struct AgentCognitiveResult piece = {.sequence = 1, .data = small, .capacity = sizeof(small)};
    CHECK(ref.bytes[0] > 1 && AgentCogRead(g.cog, id, &piece) == AGENT_INVALID);
    CHECK(AgentAsyncCancel(g.agents, id) == AGENT_OK);
    for (;;) {
        CHECK(pump(g.agents) == AGENT_OK);
        CHECK(AgentCogRead(g.cog, id, &r) == AGENT_OK);
        if (r.terminal)
            break;
        Wait(AgentAsyncSignal(g.agents));
    }
    CHECK(r.native_status == INF_CANCELED && r.available_pieces == 4 && r.discarded == 1 &&
          r.last_sequence == 5 && !r.paused && r.effect == AGENT_EFFECT_APPLIED);
    for (ULONG seq = 1; seq <= 4; ++seq)
        CHECK(!compare_piece(&g, id, seq));
    struct AgentAsyncResult state;
    CHECK(AgentAsyncInspect(g.agents, id, &state) == AGENT_OK && state.quiescent &&
          state.outcome == AGENT_CANCELLED);
    CHECK(!accounting(g.cog, &a) && a.discarded == 1 && !a.paused);
    CHECK(AgentCogRelease(g.cog, id) == AGENT_OK);
    CHECK(!gen_close(&g));
    puts("PASS cancel while a HOLD window is full: peer progressed, pending piece discarded and counted, "
         "retained pieces readable, cancelled after quiescence");
    return 0;
}

static ULONG granule(ULONG bytes)
{
    ULONG top = 31;
    while (top && !(bytes >> top))
        top--;
    return top > 5 ? 1UL << (top - 5) : 16;
}

/* Reservation reported equals the sizing query; two profiles differ in
 * measured free memory by the difference of their reservations. */
static int sizing(void)
{
    /* Same slot count: D2 endpoint credits, which follow slots, stay equal. */
    static const struct AgentCognitiveLimits large = {2, 1024, 8, 65536, 1024, 0, 0, 0, 0};
    const struct AgentCognitiveShape shape = {AGENT_COG_GENERATION, 0, 0};
    ULONG expect_default, expect_large;
    CHECK(AgentCogSize(&shape, NULL, &expect_default) == AGENT_OK &&
          AgentCogSize(&shape, &large, &expect_large) == AGENT_OK);
    struct AgentAsyncLimits limits = {4, 2, 1, 0, 0, 0, 0};
    struct AgentAsync *agents;
    CHECK(AgentAsyncOpen(&limits, &agents) == AGENT_OK);
    struct AgentCognitiveModel model = {.mode = AGENT_COG_GENERATION,
                                        .path = (CONST_STRPTR)"SYS:d3.model"};
    struct AgentCognitive *cog;
    LONG delta[2];
    ULONG reserved[2], native[2];
    for (int pass = 0; pass < 3; ++pass) { /* pass 0 warms the backend */
        int i = pass == 2;
        model.limits = i ? &large : NULL;
        ULONG before = AvailMem(MEMF_ANY);
        CHECK(AgentCogOpen(agents, &model, &cog) == AGENT_OK);
        ULONG after = AvailMem(MEMF_ANY);
        struct AgentCognitiveAccounting a;
        CHECK(!accounting(cog, &a));
        CHECK(AgentCogClose(cog) == AGENT_OK);
        delta[i] = (LONG)(before - after);
        reserved[i] = a.reserved;
        native[i] = a.native;
    }
    /* Budget refusal before anything is loaded: no memory moves. */
    struct AgentCognitiveLimits tight = {.budget_bytes = expect_default - 1};
    model.limits = &tight;
    ULONG before = AvailMem(MEMF_ANY);
    CHECK(AgentCogOpen(agents, &model, &cog) == AGENT_COG_CAPACITY && !cog);
    CHECK(AvailMem(MEMF_ANY) == before);
    CHECK(AgentAsyncClose(agents) == AGENT_OK);
    CHECK(reserved[0] == expect_default && reserved[1] == expect_large);
    LONG measured = delta[1] - delta[0];
    LONG expected = (LONG)(expect_large - expect_default);
    /* AllocVec rounds to the allocator's size classes: AROS rom/kernel/tlsf.c
     * (MAX_LOG2_SLI 5) splits each power of two into 32 classes. */
    const LONG rounding = (LONG)(granule(expect_large) + granule(expect_default));
    printf("SIZE measured default=%lu large=%lu open_delta=%ld/%ld measured_difference=%ld "
           "expected=%ld native_informational=%lu/%lu\n", (unsigned long)expect_default,
           (unsigned long)expect_large, (long)delta[0], (long)delta[1], (long)measured,
           (long)expected, (unsigned long)native[0], (unsigned long)native[1]);
    printf("SIZE allocator rounding bound=%ld deviation=%ld\n", (long)rounding, (long)(measured - expected));
    CHECK(measured >= expected - rounding && measured <= expected + rounding);
    puts("PASS sizing: query equals reservation; measured profile difference equals the computed one "
         "within allocator rounding; budget refused before loading");
    return 0;
}

static int gen(void)
{
    InferenceBase = OpenLibrary((CONST_STRPTR)"inference.library", INF_E4_VERSION);
    CHECK(InferenceBase);
    CHECK(!direct_reference());
    struct AgentCognitiveLimits small = {.window_pieces = 16};
    CHECK(!hold_stream("hold-128-through-16", &small, LONG_TOKENS));
    puts("PASS 128-token stream through a 16-piece HOLD window: byte and token parity with the direct "
         "control, producer paused and resumed by consumption");
    CHECK(!window_stream());
    struct AgentCognitiveLimits bytes_bound = {.window_bytes = 32, .window_pieces = 64};
    struct AgentCognitiveLimits pieces_bound = {.window_bytes = 1024, .window_pieces = 3};
    CHECK(!hold_stream("bytes-bound-32", &bytes_bound, 48));
    CHECK(!hold_stream("pieces-bound-3", &pieces_bound, 48));
    puts("PASS wraparound under the byte limit and under the piece limit with parity");
    CHECK(!oversize());
    CHECK(!cancel_full());
    CHECK(!sizing());
    CloseLibrary(InferenceBase);
    return 0;
}

/* ---- rollback (fault stage) ---------------------------------------------- */

static int rollback(void)
{
    struct AgentAsyncLimits limits = {4, 2, 3, 0, 0, 0, 2};
    struct AgentAsync *agents;
    struct AgentCognitive *cog, *second;
    CHECK(AgentAsyncOpen(&limits, &agents) == AGENT_OK);
    struct AgentCognitiveModel model = {.mode = AGENT_COG_GENERATION,
                                        .path = (CONST_STRPTR)"SYS:d3.model"};
    { /* warm the temporal backend too, so the pair below is measured warm */
        ULONG bytes;
        void *warm = load("SYS:wide30x55.lif", &bytes);
        struct AgentCognitiveModel t = {.mode = AGENT_COG_TEMPORAL, .artifact = warm, .artifact_bytes = bytes};
        CHECK(warm && AgentCogOpen(agents, &t, &cog) == AGENT_OK && AgentCogClose(cog) == AGENT_OK);
        free(warm);
    }
    CHECK(AgentCogOpen(agents, &model, &cog) == AGENT_OK && AgentCogClose(cog) == AGENT_OK);
    /* Control: what one successful open and close leaves. inference.library
     * starts a context worker process at InfCreateContext; an exited process
     * leaves a fixed residual on this host (see docs/se1-proposal.md). */
    ULONG before = AvailMem(MEMF_ANY);
    CHECK(AgentCogOpen(agents, &model, &cog) == AGENT_OK && AgentCogClose(cog) == AGENT_OK);
    const LONG cycle = (LONG)(before - AvailMem(MEMF_ANY));
    LONG delta[3];
    for (ULONG flags = 1; flags <= 2; ++flags) {
        struct AgentCognitiveLimits fail = {.flags = flags};
        model.limits = &fail;
        before = AvailMem(MEMF_ANY);
        CHECK(AgentCogOpen(agents, &model, &cog) == AGENT_NO_MEMORY && !cog);
        delta[flags] = (LONG)(before - AvailMem(MEMF_ANY));
        printf("ROLLBACK flags=%lu free_delta=%ld control_cycle=%ld\n", (unsigned long)flags,
               (long)delta[flags], (long)cycle);
    }
    CHECK(delta[1] == 0 && delta[2] == cycle);
    ULONG size;
    void *lif = load("SYS:wide30x55.lif", &size); /* outside the measured window */
    CHECK(lif);
    before = AvailMem(MEMF_ANY);
    model.limits = NULL;
    CHECK(AgentCogOpen(agents, &model, &cog) == AGENT_OK);
    /* inference.library v4 loads one language model at a time
     * (src/language/llama.cpp, inf_llama_load): a second generation context
     * is refused BUSY by the provider, without effect. */
    ULONG mid = AvailMem(MEMF_ANY);
    CHECK(AgentCogOpen(agents, &model, &second) == AGENT_BUSY && !second);
    CHECK(AvailMem(MEMF_ANY) == mid);
    struct AgentCognitiveModel temporal = {.mode = AGENT_COG_TEMPORAL, .artifact = lif,
                                           .artifact_bytes = size};
    CHECK(AgentCogOpen(agents, &temporal, &second) == AGENT_OK);
    struct AgentCognitive *third;
    CHECK(AgentCogOpen(agents, &temporal, &third) == AGENT_FULL && !third);
    CHECK(AgentAsyncClose(agents) == AGENT_BUSY);
    CHECK(AgentCogClose(cog) == AGENT_OK && AgentCogClose(second) == AGENT_OK);
    const LONG pair = (LONG)(before - AvailMem(MEMF_ANY));
    CHECK(AgentAsyncClose(agents) == AGENT_OK);
    free(lif);
    printf("ROLLBACK two contexts open and closed: free_delta=%ld\n", (long)pair);
    CHECK(pair == 2 * cycle);
    puts("PASS open rollback after a failed reservation and after every resource existed; "
         "two contexts then the ceiling; each path leaves exactly what a successful open and close leaves");
    return 0;
}

/* ---- wide temporal models -------------------------------------------------- */

static double inputs[72], direct_rates[72], d3_rates[72];

static int wide_direct(const void *bytes, ULONG size, ULONG in, ULONG out, ULONG step)
{
    struct InfModel *model;
    struct InfContext *context;
    struct InfSession *session;
    struct InfTensorInfo info_in, info_out;
    CHECK(InfLoadModel(INF_BACKEND_SNN_CPU, INF_FORMAT_LIF_BINARY64, bytes, size, &model, NULL) == INF_OK);
    CHECK(InfGetTensorInfo(model, INF_INPUT, &info_in) == INF_OK &&
          InfGetTensorInfo(model, INF_OUTPUT, &info_out) == INF_OK &&
          info_in.dimensions[0] == in && info_out.dimensions[0] == out);
    CHECK(InfCreateContext(&context) == INF_OK && InfCreateSession(model, &session, NULL) == INF_OK);
    for (ULONG k = 0; k <= step; ++k) {
        struct InfTensor tensor = {info_in, inputs, in * sizeof(double)};
        struct InfRequest request = {.size = sizeof(request), .ticks = 50, .input = &tensor};
        struct InfRequestID id;
        struct InfAsyncStatus done;
        CHECK(InfSubmitA(context, session, INF_ASYNC_ADVANCE, &request, &id) == INF_OK);
        LONG status;
        while ((status = InfGetCompletion(context, &done)) == INF_EMPTY)
            Wait(InfCompletionSignal(context));
        if (status != INF_OK || done.status != INF_OK)
            printf("direct in=%lu status=%ld record=%ld\n", (unsigned long)in, (long)status,
                   (long)done.status);
        CHECK(status == INF_OK && done.status == INF_OK);
        CHECK(InfCopyResult(context, &id, direct_rates, out * sizeof(double)) == INF_OK);
        CHECK(InfAckCompletion(context, &id) == INF_OK && InfReleaseRequest(context, &id) == INF_OK);
    }
    CHECK(InfCloseContext(context) == INF_OK && InfReleaseSession(session) == INF_OK &&
          InfReleaseModel(model) == INF_OK);
    return 0;
}

static int wide_model(const char *path, ULONG in, ULONG out)
{
    ULONG size;
    void *bytes = load(path, &size);
    CHECK(bytes);
    for (ULONG i = 0; i < in; ++i)
        inputs[i] = (double)(i % 5) / 4;
    const ULONG steps = 3;
    CHECK(!wide_direct(bytes, size, in, out, steps - 1));

    struct AgentAsyncLimits limits = {2, 2, 1, 0, 0, 0, 0};
    struct AgentAsync *agents;
    struct AgentCognitive *cog;
    CHECK(AgentAsyncOpen(&limits, &agents) == AGENT_OK);
    struct AgentCognitiveLimits ceiling = {.vector_elements = out > 64 ? out : 0};
    struct AgentCognitiveModel model = {.mode = AGENT_COG_TEMPORAL, .artifact = bytes,
                                        .artifact_bytes = size};
    if (out > 64) {
        CHECK(AgentCogOpen(agents, &model, &cog) == AGENT_COG_UNSUPPORTED && !cog);
        model.limits = &ceiling;
    }
    CHECK(AgentCogOpen(agents, &model, &cog) == AGENT_OK);
    struct AgentCognitiveAccounting a;
    CHECK(!accounting(cog, &a) && a.input_elements == in && a.output_elements == out);
    const struct AgentCognitiveShape shape = {AGENT_COG_TEMPORAL, in, out};
    ULONG expected;
    CHECK(AgentCogSize(&shape, model.limits, &expected) == AGENT_OK && expected == a.reserved);
    struct AgentCognitivePolicy policy = make_policy();
    struct AgentCognitiveBinding *binding;
    CHECK(AgentCogBind(cog, &policy, &binding) == AGENT_OK);
    struct AgentCognitiveRequest request = {.observation = {1, 1}, .inputs = inputs,
                                            .input_count = in, .ticks = 50};
    for (ULONG k = 0; k < steps; ++k) {
        ULONG id;
        struct AgentCognitiveResult r = {.data = d3_rates, .capacity = sizeof(d3_rates)};
        CHECK(AgentCogSubmit(binding, &request, &id) == AGENT_PENDING);
        for (;;) {
            CHECK(pump(agents) == AGENT_OK && AgentCogRead(cog, id, &r) == AGENT_OK);
            if (r.terminal)
                break;
            Wait(AgentAsyncSignal(agents));
        }
        CHECK(r.native_status == INF_OK && r.bytes == out * sizeof(double));
        CHECK(AgentCogRelease(cog, id) == AGENT_OK);
    }
    CHECK(!memcmp(d3_rates, direct_rates, out * sizeof(double)));
    double sum = 0;
    for (ULONG i = 0; i < out; ++i)
        sum += d3_rates[i];
    request.input_count = in - 1;
    ULONG id = 7;
    CHECK(AgentCogSubmit(binding, &request, &id) == AGENT_INVALID && !id);
    CHECK(AgentCogUnbind(binding) == AGENT_OK && AgentCogClose(cog) == AGENT_OK &&
          AgentAsyncClose(agents) == AGENT_OK);
    free(bytes);
    printf("WIDE %s in=%lu out=%lu reserved=%lu native=%lu rate_sum=%.17g\n", path,
           (unsigned long)in, (unsigned long)out, (unsigned long)a.reserved,
           (unsigned long)a.native, sum);
    CHECK(sum > 0);
    return 0;
}

static int wide(void)
{
    InferenceBase = OpenLibrary((CONST_STRPTR)"inference.library", INF_E4_VERSION);
    CHECK(InferenceBase);
    CHECK(!wide_model("SYS:wide30x55.lif", 30, 55));
    CHECK(!wide_model("SYS:wide64.lif", 64, 64));
    CHECK(!wide_model("SYS:wide65.lif", 65, 65));
    CloseLibrary(InferenceBase);
    puts("PASS variable widths 30x55, 64x64 (default ceiling) and 65x65 (raised ceiling, refused by "
         "default): rates identical to the direct native control, reservation equals the sizing query");
    return 0;
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    puts("D3 storage client (SE1 A4.4)");
    AgentsBase = OpenLibrary((CONST_STRPTR)"agents.library", 3);
    CHECK(AgentsBase);
    printf("LIBRARY agents.library %u.%u\n", AgentsBase->lib_Version, AgentsBase->lib_Revision);
    int result = 20;
    if (!strcmp(argv[1], "ring"))
        result = ring();
    else if (!strcmp(argv[1], "limits"))
        result = limits();
    else if (!strcmp(argv[1], "gen"))
        result = gen();
    else if (!strcmp(argv[1], "sizing")) {
        InferenceBase = OpenLibrary((CONST_STRPTR)"inference.library", INF_E4_VERSION);
        result = InferenceBase ? sizing() : 20;
        CloseLibrary(InferenceBase);
    } else if (!strcmp(argv[1], "rollback"))
        result = rollback();
    else if (!strcmp(argv[1], "wide"))
        result = wide();
    CHECK(!result);
    CloseLibrary(AgentsBase);
    puts("D3 STORAGE COMPLETE");
    return 0;
}
