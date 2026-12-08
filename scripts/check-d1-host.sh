#!/bin/sh
set -eu
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
mkdir "$scratch/exec" "$scratch/proto"
cat > "$scratch/exec/types.h" <<'EOF'
#ifndef TEST_EXEC_TYPES_H
#define TEST_EXEC_TYPES_H
#include <stddef.h>
#include <stdint.h>
typedef void *APTR;
typedef int32_t LONG;
typedef uint32_t ULONG;
typedef int BOOL;
#define TRUE 1
#define FALSE 0
#endif
EOF
cat > "$scratch/exec/memory.h" <<'EOF'
#define MEMF_ANY 0
EOF
cat > "$scratch/proto/exec.h" <<'EOF'
#include <exec/types.h>
struct Task *FindTask(const char *name);
APTR AllocVec(size_t bytes, ULONG flags);
void FreeVec(APTR allocation);
EOF

build() {
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -g \
        -I"$scratch" -I"$root/include" "$root/tests/d1/host.c" "$@"
}
build -fsanitize=address,undefined -fno-sanitize-recover=all -fno-pie -no-pie \
    "$root/src/agents.c" -o "$scratch/core"
"$scratch/core"
echo 'PASS host ASan/UBSan allocation, binding and objective assertions'

ulimit -c 0
cp "$root/src/agents.c" "$scratch/mutant.c"
check_mutant() {
    sed "$1" "$root/src/agent_private.h" > "$scratch/agent_private.h"
    build "$scratch/mutant.c" -o "$scratch/mutant"
    if "$scratch/mutant" > "$scratch/assertion" 2>&1; then
        echo "FAIL mutant survived: $2" >&2
        exit 1
    fi
    if ! grep -F "$3" "$scratch/assertion"; then
        echo "FAIL unexpected mutant failure: $2" >&2
        cat "$scratch/assertion" >&2
        exit 1
    fi
    echo "PASS mutant rejected: $2"
}
check_mutant 's/action->capability != config->capability ||/FALSE ||/' \
    'skip capability identity check' 'AGENT_INVALID && !calls'
check_mutant 's/agent->achieved = config->objective == AGENT_ACHIEVEMENT;/agent->achieved = TRUE;/' \
    'treat maintenance as terminal' 'AGENT_IDLE && !calls'
