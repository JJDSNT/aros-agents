#!/bin/sh
# Build agents.library v2 with the D1/D2 clients (scripts/build-d2.sh) and
# the SE1 session client, linked with the session layer as an object.
set -eu
if [ "$#" -ne 3 ]; then
    echo "Usage: $0 /path/x86_64-aros-gcc /path/bin/linux-x86_64 output-dir" >&2
    exit 2
fi
cc=$1
hosted=$2
out=$3
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
"$root/scripts/build-d2.sh" "$cc" "$hosted" "$out"
cp "$root/include/libraries/agents_session.h" "$out/include/libraries/"
compile() {
    "$cc" -std=gnu11 -O2 -Wall -Wextra -Werror -fno-pie -fno-pic -Wa,-mrelax-relocations=no \
        -I"$out/include" -I"$hosted/AROS/Developer/include" "$@"
}
mkdir -p "$out/session"
compile -fstack-usage -c "$root/src/session.c" -o "$out/session/session.o"
compile -fstack-usage -c "$root/tests/session/client.c" -o "$out/session/client.o"
compile "$out/session/client.o" "$out/session/session.o" -o "$out/stage/C/se1test"
