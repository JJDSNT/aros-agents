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

generate() {
    "$hosted/tools/genmodule" -c "$root/src/agents.conf" -d "$1" "$2" agents library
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
    compile -Wall -Wextra -Werror -fstack-usage "$@" -c "$root/src/async.c" -o "$output/async-$stage.o"
    "$cc" -nostartfiles "$output/start.o" "$output/agents-$stage.o" "$output/async-$stage.o" "$output/end.o" \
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
