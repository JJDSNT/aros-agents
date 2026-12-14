#!/bin/sh
# Build agents.library v3 with the D3 clients (scripts/build-d3.sh), then the
# SE1 session layer, the shared session client and the streamed-generation
# client against the v3 SDK. The session layer itself uses only D2 vectors;
# only tests/session/cognitive.c calls the cognitive ones.
set -eu
if [ "$#" -ne 4 ]; then
    echo "Usage: $0 /path/x86_64-aros-gcc /path/bin/linux-x86_64 /path/aros-inference output-dir" >&2
    exit 2
fi
cc=$1
hosted=$2
inference=$3
out=$4
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
"$root/scripts/build-d3.sh" "$cc" "$hosted" "$inference" "$out"
cp "$root/include/libraries/agents_session.h" "$out/include/libraries/"
compile() {
    "$cc" -std=gnu11 -O2 -Wall -Wextra -Werror -fno-pie -fno-pic -Wa,-mrelax-relocations=no \
        -I"$out/include" -I"$out/inference-sdk" -I"$hosted/AROS/Developer/include" "$@"
}
mkdir -p "$out/session"
compile -fstack-usage -c "$root/src/session.c" -o "$out/session/session.o"
compile -c "$root/tests/session/client.c" -o "$out/session/client.o"
compile "$out/session/client.o" "$out/session/session.o" -o "$out/stage/C/se1test"
compile -fstack-usage -c "$root/tests/session/cognitive.c" -o "$out/session/cognitive.o"
compile "$out/session/cognitive.o" "$out/session/session.o" -o "$out/stage/C/se1cog"
# R1 probe: a direct inference.library v4 client, no agents.library.
compile "$root/tests/session/r1probe.c" -o "$out/stage/C/se1r1probe"
# SE1 A4.4: two cognitive contexts in one session (stage and fault stage).
compile -c "$root/tests/session/multi.c" -o "$out/session/multi.o"
compile "$out/session/multi.o" "$out/session/session.o" -o "$out/stage/C/se1multi"
cp "$out/stage/C/se1multi" "$out/fault/C/se1multi"
