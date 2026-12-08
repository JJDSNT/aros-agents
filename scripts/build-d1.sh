#!/bin/sh
set -eu

if [ "$#" -ne 3 ]; then
    echo "Usage: $0 /path/x86_64-aros-gcc /path/bin/linux-x86_64 output-dir" >&2
    exit 2
fi
cc=$1
hosted=$2
output=$3
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
dev=$hosted/AROS/Developer
gen=$output/generated
sdk=$output/include
mkdir -p "$gen" "$sdk/proto" "$sdk/clib" "$sdk/inline" "$sdk/defines" "$sdk/libraries" \
    "$output/stage/Libs" "$output/stage/C" "$output/fault/Libs" "$output/fault/C"
cp "$root/include/libraries/agents.h" "$root/include/libraries/agents_async.h" "$sdk/libraries/"
conf=$root/src/agents.conf
if [ -n "${AGENTS_COGNITIVE_SDK:-}" ]; then
    cp "$root/include/libraries/agents_cognitive.h" "$sdk/libraries/"
    conf=$gen/agents-cognitive.conf
    sed -e 's/^version 2\.0$/version 3.0/' \
        -e 's@#include <libraries/agents_async.h>@#include <libraries/agents_cognitive.h>@' \
        -e '/^##end cfunctionlist$/,$d' "$root/src/agents.conf" > "$conf"
    cat "$root/src/cognitive-vectors.inc" >> "$conf"
    printf '##end cfunctionlist\n' >> "$conf"
fi

if [ -n "${AGENTS_MCP_SDK:-}" ]; then
    test -n "${AGENTS_COGNITIVE_SDK:-}" || {
        echo "D4 uses the D3 vector prefix" >&2
        exit 2
    }
    cp "$root/include/libraries/agents_mcp.h" "$sdk/libraries/"
    mcp_conf=$gen/agents-mcp.conf
    sed -e 's/^version 3\.0$/version 4.0/' \
        -e '/^##end cdef$/i #include <libraries/agents_mcp.h>' \
        -e '/^##end cfunctionlist$/,$d' "$conf" > "$mcp_conf"
    cat "$root/src/mcp-vectors.inc" >> "$mcp_conf"
    printf '##end cfunctionlist\n' >> "$mcp_conf"
    conf=$mcp_conf
fi

generate() {
    "$hosted/tools/genmodule" -c "$conf" -d "$1" "$2" agents library
}
generate "$gen" writefiles
generate "$gen" writelibdefs
generate "$sdk" writeincludes

compile() {
    "$cc" -std=gnu11 -O2 -fno-pic -fno-pie -Wa,-mrelax-relocations=no \
        -I"$sdk" -I"$dev/include" -I"$gen" "$@"
}
for part in start end; do
    compile -include agents_libdefs.h -c "$gen/agents_$part.c" -o "$output/$part.o"
done

for stage in stage fault; do
    set --
    if [ "$stage" = fault ]; then
        set -- -DAGENTS_TEST_ALLOCATOR
    fi
    compile -Wall -Wextra -Werror -fstack-usage "$@" -c "$root/src/agents.c" -o "$output/agents-$stage.o"
    cognition_object=
    if [ -n "${AGENTS_COGNITIVE_SDK:-}" ]; then
        set -- "$@" -DAGENTS_COGNITION
        cognition_object=$output/cognition-$stage.o
        compile -Wall -Wextra -Werror -fstack-usage "$@" -I"$AGENTS_COGNITIVE_SDK" \
            -c "$root/src/cognition.c" -o "$cognition_object"
    fi
    mcp_object=
    if [ -n "${AGENTS_MCP_SDK:-}" ]; then
        set -- "$@" -DAGENTS_MCP
        mcp_object=$output/mcp-$stage.o
        compile -Wall -Wextra -Werror -Wno-pointer-sign -fstack-usage -I"$AGENTS_MCP_SDK" \
            -c "$root/src/mcp.c" -o "$mcp_object"
    fi
    compile -Wall -Wextra -Werror -fstack-usage "$@" -c "$root/src/async.c" -o "$output/async-$stage.o"
    "$cc" -nostartfiles "$output/start.o" "$output/agents-$stage.o" "$output/async-$stage.o" \
        ${cognition_object:+"$cognition_object"} ${mcp_object:+"$mcp_object"} "$output/end.o" \
        "$dev/lib/libautoinit.a" "-Wl,-Map,$output/agents-$stage.map" \
        -o "$output/$stage/Libs/agents.library"
    compile -Wall -Wextra -Werror -fstack-usage "$@" \
        -c "$root/tests/d1/client.c" -o "$output/client-$stage.o"
    "$cc" "$output/client-$stage.o" "-Wl,-Map,$output/client-$stage.map" \
        -o "$output/$stage/C/agentstest"
done

compile -Wall -Wextra -Werror -fstack-usage -DD1_DIRECT \
    -c "$root/tests/d1/client.c" -o "$output/client-direct.o"
compile -Wall -Wextra -Werror -fstack-usage \
    -c "$root/tests/d1/direct.c" -o "$output/direct.o"
"$cc" "$output/client-direct.o" "$output/direct.o" \
    "-Wl,-Map,$output/direct.map" -o "$output/stage/C/agentsdirect"
