#!/bin/sh
set -eu
if [ "$#" -ne 4 ]; then
    echo "Usage: $0 /path/x86_64-aros-gcc /path/bin/linux-x86_64 /path/aros-inference output-dir" >&2
    exit 2
fi
cc=$1 hosted=$2 inference=$3 out=$4
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
"$root/scripts/build-d1.sh" "$cc" "$hosted" "$out"
sdk=$out/inference-sdk
mkdir -p "$sdk/proto" "$sdk/clib" "$sdk/inline" "$sdk/defines" "$sdk/libraries"
git -C "$inference" show 814229f:include/libraries/inference.h > "$sdk/libraries/inference.h"
git -C "$inference" show 814229f:src/inference.conf > "$sdk/inference.conf"
git -C "$inference" show 814229f:LICENSE > "$sdk/LICENSE"
"$hosted/tools/genmodule" -c "$sdk/inference.conf" -d "$sdk" writeincludes inference library
gen=$out/probe-generated
mkdir -p "$gen"
for step in writefiles writelibdefs; do
    "$hosted/tools/genmodule" -c "$root/tests/d3/native-probe.conf" -d "$gen" "$step" d3probe library
done
"$hosted/tools/genmodule" -c "$root/tests/d3/native-probe.conf" -d "$out/include" writeincludes d3probe library
compile() {
    "$cc" -std=gnu11 -O2 -Wall -Wextra -fno-pie -fno-pic -Wa,-mrelax-relocations=no \
        -I"$out/include" -I"$sdk" -I"$hosted/AROS/Developer/include" -I"$gen" "$@"
}
for part in start end; do
    compile -include d3probe_libdefs.h -c "$gen/d3probe_$part.c" -o "$out/probe-$part.o"
done
compile -Werror -c "$root/tests/d3/native-probe.c" -o "$out/probe.o"
"$cc" -nostartfiles "$out/probe-start.o" "$out/probe.o" "$out/probe-end.o" \
    "$hosted/AROS/Developer/lib/libautoinit.a" -o "$out/stage/Libs/d3probe.library"
compile -Werror "$root/tests/d3/probe-client.c" -o "$out/stage/C/d3probe"
