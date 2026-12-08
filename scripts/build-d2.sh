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
mkdir -p "$out/probe/C"
compile "$root/tests/d2/port-probe.c" -o "$out/probe/C/d2probe"
compile "$root/tests/d2/client.c" -o "$out/stage/C/d2test"
compile -DAGENTS_TEST_ALLOCATOR "$root/tests/d2/client.c" -o "$out/fault/C/d2fault"
compile "$root/tests/d2/direct.c" -o "$out/stage/C/d2direct"
