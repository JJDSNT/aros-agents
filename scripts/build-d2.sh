#!/bin/sh
set -eu
if [ "$#" -ne 3 ]; then
    echo "Usage: $0 /path/x86_64-aros-gcc /path/bin/linux-x86_64 output-dir" >&2
    exit 2
fi
cc=$1
hosted=$2
out=$3
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
"$root/scripts/build-d1.sh" "$cc" "$hosted" "$out"
compile() {
    "$cc" -std=gnu11 -O2 -Wall -Wextra -Werror -fno-pie -fno-pic -Wa,-mrelax-relocations=no \
        -I"$out/include" -I"$hosted/AROS/Developer/include" "$@"
}
gen=$out/generated-async
sdk=$out/include
dev=$hosted/AROS/Developer
mkdir -p "$out/probe/C" "$gen"
cp "$root/include/libraries/agents_async.h" "$sdk/libraries/"
generate() {
    "$hosted/tools/genmodule" -c "$root/src/agentsasync.conf" -d "$1" "$2" agentsasync library
}
generate "$gen" writefiles
generate "$gen" writelibdefs
generate "$sdk" writeincludes
for part in start end; do
    "$cc" -std=gnu11 -O2 -I"$sdk" -I"$dev/include" -I"$gen" \
        -include agentsasync_libdefs.h -c "$gen/agentsasync_$part.c" -o "$out/async-$part.o"
done
for stage in stage fault; do
    set --
    if [ "$stage" = fault ]; then
        set -- -DAGENTS_TEST_ALLOCATOR
    fi
    compile -fstack-usage "$@" -c "$root/src/async.c" -o "$out/async-$stage.o"
    "$cc" -nostartfiles "$out/async-start.o" "$out/async-$stage.o" "$out/async-end.o" \
        "$dev/lib/libautoinit.a" "-Wl,-Map,$out/agentsasync-$stage.map" \
        -o "$out/$stage/Libs/agentsasync.library"
done
compile "$root/tests/d2/port-probe.c" -o "$out/probe/C/d2probe"
compile "$root/tests/d2/client.c" -o "$out/stage/C/d2test"
compile -DAGENTS_TEST_ALLOCATOR "$root/tests/d2/client.c" -o "$out/fault/C/d2fault"
compile "$root/tests/d2/direct.c" -o "$out/stage/C/d2direct"
