#!/bin/sh
set -eu
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
mkdir "$scratch/exec" "$scratch/proto"
cat > "$scratch/exec/types.h" <<'TYPES'
#ifndef TEST_TYPES_H
#define TEST_TYPES_H
#include <stdint.h>
#include <stddef.h>
typedef void *APTR;
typedef int32_t LONG;
typedef uint32_t ULONG;
typedef uint64_t UQUAD;
typedef int BOOL;
#define TRUE 1
#define FALSE 0
#endif
TYPES
cat > "$scratch/exec/ports.h" <<'PORTS'
#ifndef TEST_PORTS_H
#define TEST_PORTS_H
#include <exec/types.h>
enum { NT_REPLYMSG = 7 };
struct MsgPort;
struct Message {
    struct { int ln_Type; } mn_Node;
    struct Message *next;
    struct MsgPort *mn_ReplyPort;
    size_t mn_Length;
};
struct MsgPort { struct Message *head, *tail; unsigned mp_SigBit; };
#endif
PORTS
cat > "$scratch/exec/memory.h" <<'MEMORY'
#define MEMF_ANY 0
#define MEMF_CLEAR 1
MEMORY
cat > "$scratch/proto/exec.h" <<'EXEC'
#include <exec/ports.h>
struct Task *FindTask(const char *name);
APTR AllocVec(size_t size, ULONG flags);
void FreeVec(APTR block);
struct MsgPort *CreateMsgPort(void);
void DeleteMsgPort(struct MsgPort *port);
void PutMsg(struct MsgPort *port, struct Message *message);
struct Message *GetMsg(struct MsgPort *port);
void ReplyMsg(struct Message *message);
EXEC
build() {
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -g -I"$scratch" -I"$root/include" \
        -I"$root/src" "$root/tests/d2/host.c" "$@"
}
build -fsanitize=address,undefined -fno-sanitize-recover=all -fno-pie -no-pie \
    "$root/src/async.c" -o "$scratch/check"
"$scratch/check"
ulimit -c 0
mutant() {
    sed "$1" "$root/src/async.c" > "$scratch/mutant.c"
    build "$scratch/mutant.c" -o "$scratch/mutant"
    if "$scratch/mutant" > "$scratch/result" 2>&1; then
        echo "FAIL mutant survived: $2" >&2
        exit 1
    fi
    grep -F "$3" "$scratch/result"
    echo "PASS mutant rejected: $2"
}
mutant 's/if (!slot->work_out \&\& !slot->cancel_out)/if (!slot->cancel_out)/' \
    'quiescence on cancel acknowledgement' 'quiescent == FALSE'
mutant 's/if (slot->result.outcome == AGENT_PENDING) {/if (TRUE) {/' \
    'late work overwrites cancellation' 'outcome == AGENT_CANCELLED'
