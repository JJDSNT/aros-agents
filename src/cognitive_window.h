#ifndef COGNITIVE_WINDOW_H
#define COGNITIVE_WINDOW_H

/* SE1 A4.4: bounded output window of one generation operation.
 *
 * Pieces are kept in sequence order in two rings reserved at open: a byte
 * ring of `capacity` bytes and an index ring of `pieces` entries. A piece
 * is admitted only when both a free index entry and its length in free
 * bytes exist. A piece may cross the end of the byte ring; readers copy
 * out, so they never see the split. Pieces leave only from the oldest
 * (consume, WINDOW eviction or reset), so free space is always one
 * contiguous logical range: no fragmentation, and every byte of the
 * capacity is usable.
 */

#include <exec/types.h>

struct CogIndex {
    ULONG offset, bytes, token;
};

struct CogWindow {
    UBYTE *bytes;
    struct CogIndex *index;
    ULONG capacity, pieces; /* window_bytes, window_pieces */
    ULONG floor, head;      /* oldest retained and newest stored sequence */
    ULONG first;            /* index entry of the oldest retained piece */
    ULONG start, used;      /* byte offset of the oldest piece, bytes in use */
};

static inline void cog_window_init(struct CogWindow *w, UBYTE *bytes, struct CogIndex *index,
                                   ULONG capacity, ULONG pieces)
{
    *w = (struct CogWindow){.bytes = bytes, .index = index, .capacity = capacity,
                            .pieces = pieces, .floor = 1};
}

static inline ULONG cog_window_count(const struct CogWindow *w)
{
    return w->head + 1 - w->floor;
}

static inline BOOL cog_window_room(const struct CogWindow *w, ULONG bytes)
{
    return cog_window_count(w) < w->pieces && bytes <= w->capacity - w->used;
}

static inline void cog_ring_copy(UBYTE *to, const UBYTE *from, ULONG bytes)
{
    while (bytes--)
        *to++ = *from++;
}

/* Caller checked cog_window_room. */
static inline void cog_window_put(struct CogWindow *w, const UBYTE *data, ULONG bytes, ULONG token)
{
    const ULONG offset = w->used ? (w->start + w->used) % w->capacity : w->start;
    const ULONG tail = w->capacity - offset;
    const ULONG first = bytes < tail ? bytes : tail;
    cog_ring_copy(w->bytes + offset, data, first);
    cog_ring_copy(w->bytes, data + first, bytes - first);
    w->index[(w->first + cog_window_count(w)) % w->pieces] =
        (struct CogIndex){offset, bytes, token};
    w->used += bytes;
    w->head++;
}

/* Remove the oldest retained piece; FALSE when empty. */
static inline BOOL cog_window_drop(struct CogWindow *w)
{
    if (!cog_window_count(w))
        return FALSE;
    const struct CogIndex *e = &w->index[w->first];
    w->used -= e->bytes;
    w->start = (e->offset + e->bytes) % w->capacity;
    w->first = (w->first + 1) % w->pieces;
    w->floor++;
    return TRUE;
}

static inline const struct CogIndex *cog_window_find(const struct CogWindow *w, ULONG sequence)
{
    if (sequence < w->floor || sequence > w->head)
        return NULL;
    return &w->index[(w->first + (sequence - w->floor)) % w->pieces];
}

static inline void cog_window_copy(const struct CogWindow *w, const struct CogIndex *e, UBYTE *to)
{
    const ULONG tail = w->capacity - e->offset;
    const ULONG first = e->bytes < tail ? e->bytes : tail;
    cog_ring_copy(to, w->bytes + e->offset, first);
    cog_ring_copy(to + first, w->bytes, e->bytes - first);
}

#endif
