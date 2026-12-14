/* SE1 A4.3 R1 probe: what inference.library v4 (814229f) delivers through
 * InfGetCompletion for unknown, already-terminal, cancelled and released
 * requests. Direct v4 client, no agents.library. SNN backend with the
 * synthetic LIF fixture at SYS:d3.model. Prints one OBSERVE line per fact. */
#include <exec/memory.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/inference.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { printf("FAIL line %d: %s\n", __LINE__, #expr); \
    fflush(stdout); return 20; } } while (0)

struct Library *InferenceBase;
static struct InfContext *context;
static struct InfSession *session;
static struct InfTensorInfo in;
static double value = 1;

enum { MAX_SEEN = 64 };
static struct { ULONG slot, generation, count; } seen[MAX_SEEN];
static ULONG seen_used, deliveries;

static void *artifact(ULONG *size)
{
    FILE *file = fopen("SYS:d3.model", "rb");
    if (!file)
        return NULL;
    unsigned char *bytes = malloc(65536);
    *size = bytes ? fread(bytes, 1, 65536, file) : 0;
    fclose(file);
    return bytes;
}

static LONG submit(ULONG ticks, struct InfRequestID *id)
{
    struct InfTensor tensor = {in, &value, sizeof(value)};
    struct InfRequest request = {.size = sizeof(request), .ticks = ticks, .input = &tensor};
    return InfSubmitA(context, session, INF_ASYNC_ADVANCE, &request, id);
}

static void record(const struct InfAsyncStatus *s)
{
    deliveries++;
    for (ULONG i = 0; i < seen_used; i++)
        if (seen[i].slot == s->id.slot && seen[i].generation == s->id.generation) {
            seen[i].count++;
            return;
        }
    if (seen_used < MAX_SEEN)
        seen[seen_used++] = (typeof(seen[0])){s->id.slot, s->id.generation, 1};
}

/* Next completion, waiting at most about two seconds; INF_EMPTY if none. */
static LONG next(struct InfAsyncStatus *s, BOOL wait)
{
    for (int i = 0; i < 100; i++) {
        LONG status = InfGetCompletion(context, s);
        if (status != INF_EMPTY) {
            if (status == INF_OK)
                record(s);
            return status;
        }
        if (!wait)
            return INF_EMPTY;
        Delay(1);
    }
    return INF_EMPTY;
}

static BOOL same(const struct InfRequestID *a, const struct InfRequestID *b)
{
    return a->slot == b->slot && a->generation == b->generation;
}

static LONG terminal(const struct InfRequestID *id)
{
    struct InfAsyncStatus s;
    for (int i = 0; i < 500; i++) {
        LONG status = InfPollRequest(context, id, &s);
        if (status != INF_OK || s.phase == INF_ASYNC_TERMINAL)
            return status;
        Delay(1);
    }
    return INF_BUSY;
}

#define OBSERVE(name, value) printf("OBSERVE %s=%ld\n", name, (long)(value))

static int probe(void)
{
    struct InfRequestID a, b, stale;
    struct InfAsyncStatus s;

    /* P1: normal completion is delivered once. */
    CHECK(submit(4, &a) == INF_OK && next(&s, TRUE) == INF_OK && same(&s.id, &a));
    OBSERVE("p1.phase", s.phase);
    OBSERVE("p1.status", s.status);
    OBSERVE("p1.second_get", next(&s, TRUE));
    CHECK(InfAckCompletion(context, &a) == INF_OK);
    /* P6: a second acknowledgement. */
    OBSERVE("p6.second_ack", InfAckCompletion(context, &a));
    CHECK(InfReleaseRequest(context, &a) == INF_OK);
    stale = a;

    /* P2: cancel after terminal, before and after retrieval, after release. */
    CHECK(submit(4, &a) == INF_OK && terminal(&a) == INF_OK);
    OBSERVE("p2.cancel_terminal_unretrieved", InfCancel(context, &a));
    CHECK(next(&s, TRUE) == INF_OK && same(&s.id, &a));
    OBSERVE("p2.status_after_late_cancel", s.status);
    OBSERVE("p2.flags_after_late_cancel", s.flags);
    OBSERVE("p2.cancel_retrieved_unacked", InfCancel(context, &a));
    OBSERVE("p2.extra_get", next(&s, TRUE));
    CHECK(InfAckCompletion(context, &a) == INF_OK && InfReleaseRequest(context, &a) == INF_OK);
    OBSERVE("p2.cancel_released", InfCancel(context, &a));
    OBSERVE("p2.get_after_release", next(&s, TRUE));

    /* P3: double cancel of a request queued behind another on the session. */
    CHECK(submit(400, &a) == INF_OK && submit(4, &b) == INF_OK);
    OBSERVE("p3.cancel_queued_1", InfCancel(context, &b));
    OBSERVE("p3.cancel_queued_2", InfCancel(context, &b));
    ULONG got = 0, cancelled = 0;
    while (next(&s, TRUE) == INF_OK) {
        got++;
        if (same(&s.id, &b))
            cancelled = s.status;
        CHECK(InfAckCompletion(context, &s.id) == INF_OK && InfReleaseRequest(context, &s.id) == INF_OK);
    }
    OBSERVE("p3.completions", got);
    OBSERVE("p3.queued_status", cancelled);

    /* P4: release the handle before its completion is retrieved. */
    CHECK(submit(4, &a) == INF_OK && terminal(&a) == INF_OK);
    OBSERVE("p4.release_before_get", InfReleaseRequest(context, &a));
    OBSERVE("p4.poll_after_release", InfPollRequest(context, &a, &s));
    LONG got4 = next(&s, TRUE);
    OBSERVE("p4.get_after_release", got4);
    if (got4 == INF_OK) {
        OBSERVE("p4.delivered_matches_released_id", same(&s.id, &a));
        OBSERVE("p4.delivered_phase", s.phase);
        OBSERVE("p4.delivered_status", s.status);
        /* P4b: an unacknowledged record keeps the context busy. */
        OBSERVE("p4b.close_with_unacked", InfCloseContext(context));
        OBSERVE("p4.ack_released", InfAckCompletion(context, &a));
    }
    OBSERVE("p4.extra_get", next(&s, TRUE));

    /* P5: unknown and stale ids. */
    struct InfRequestID unknown = {0x7fff, 0};
    OBSERVE("p5.cancel_unknown", InfCancel(context, &unknown));
    OBSERVE("p5.release_unknown", InfReleaseRequest(context, &unknown));
    OBSERVE("p5.ack_unknown", InfAckCompletion(context, &unknown));
    OBSERVE("p5.poll_unknown", InfPollRequest(context, &unknown, &s));
    OBSERVE("p5.cancel_stale", InfCancel(context, &stale));
    OBSERVE("p5.ack_stale", InfAckCompletion(context, &stale));
    OBSERVE("p5.release_stale", InfReleaseRequest(context, &stale));
    OBSERVE("p5.get_after_unknown", next(&s, TRUE));

    ULONG duplicates = 0;
    for (ULONG i = 0; i < seen_used; i++)
        duplicates += seen[i].count > 1;
    OBSERVE("all.requests_delivered", seen_used);
    OBSERVE("all.deliveries", deliveries);
    OBSERVE("all.requests_with_more_than_one_delivery", duplicates);
    CHECK(duplicates == 0);
    return 0;
}

int main(void)
{
    puts("SE1 A4.3 R1 probe: inference.library v4 completion delivery");
    InferenceBase = OpenLibrary((CONST_STRPTR)"inference.library", INF_E4_VERSION);
    CHECK(InferenceBase);
    ULONG size;
    APTR bytes = artifact(&size);
    struct InfModel *model;
    CHECK(bytes && InfLoadModel(INF_BACKEND_SNN_CPU, INF_FORMAT_LIF_BINARY64, bytes, size,
                                &model, NULL) == INF_OK);
    free(bytes);
    CHECK(InfGetTensorInfo(model, INF_INPUT, &in) == INF_OK);
    CHECK(InfCreateContext(&context) == INF_OK);
    CHECK(InfCreateSession(model, &session, NULL) == INF_OK);
    CHECK(!probe());
    CHECK(InfCloseContext(context) == INF_OK);
    CHECK(InfReleaseSession(session) == INF_OK && InfReleaseModel(model) == INF_OK);
    CloseLibrary(InferenceBase);
    puts("SE1 COMPLETE");
    return 0;
}
