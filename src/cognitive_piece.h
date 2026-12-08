#ifndef COGNITIVE_PIECE_H
#define COGNITIVE_PIECE_H

#include <libraries/inference.h>
#include <proto/exec.h>

enum { COG_PIECE_BYTES = 256 };

struct CogPiece {
    struct InfPartial info;
    unsigned char bytes[COG_PIECE_BYTES];
};

static inline BOOL cog_copy_piece(struct CogPiece *pieces, ULONG *count, ULONG max,
                                  const struct CogPiece *piece)
{
    if (piece->info.type != INF_PARTIAL_UTF8_BYTES || *count >= max ||
        piece->info.sequence != *count + 1 || piece->info.bytes > sizeof(piece->bytes))
        return FALSE;
    struct CogPiece *retained = &pieces[(*count)++];
    retained->info = piece->info;
    CopyMem(piece->bytes, retained->bytes, piece->info.bytes);
    return TRUE;
}

#endif
