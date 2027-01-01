#!/usr/bin/env bash
# Replay the pinned Arena binary as an isolated black box on Linux.
# Inputs: path to checker/bin/doppio, NDJSON, a *new* output directory.
set -euo pipefail
test "$(uname -s)" = Linux
if (( $# != 3 )); then
    echo "usage: $0 DOPPIO INPUT OUTPUT_DIRECTORY" >&2
    exit 2
fi
binary=$(realpath -e -- "$1")
input=$(realpath -e -- "$2")
expected=ad803a392c206e5ace44983dac0fac5e2b6b59371b280e47b41e69c58fa17bfa
test -x "$binary"
test "$(sha256sum < "$binary")" = "$expected  -"
# Default to the system package, or use an extracted Valgrind 3.26.0 tree.
vg=$(realpath -e -- "${VG_PREFIX:-/usr}")
test -x "$vg/bin/valgrind.bin"
test -d "$vg/libexec/valgrind"
mkdir -- "$3"
out=$(realpath -e -- "$3")
sha256sum -- "$binary" "$input" > "$out/inputs.sha256"
: > "$out/run.cg"
# Use just the one pinned executable. Keep the input and runtime read-only.
bwrap --unshare-all --die-with-parent --new-session \
    --ro-bind /usr /usr --symlink usr/bin /bin --symlink usr/lib /lib \
    --symlink usr/lib64 /lib64 --proc /proc --dev /dev --tmpfs /tmp \
    --ro-bind "$input" /input.ndjson --ro-bind "$binary" /doppio \
    --ro-bind "$vg" /vg --bind "$out/run.cg" /out.cg --clearenv \
    --setenv PATH /usr/bin:/bin --setenv VALGRIND_LIB /vg/libexec/valgrind \
    /usr/bin/time -f 'user=%U sys=%S wall=%e rss_kib=%M exit=%x' \
    /vg/bin/valgrind.bin --tool=callgrind --callgrind-out-file=/out.cg \
    /doppio /input.ndjson > "$out/run.log" 2>&1
grep -Fx 'verdict 0' "$out/run.log"
grep -F 'Valgrind-3.26.0' "$out/run.log"
ir=$(awk '/^totals:/{print $2}' "$out/run.cg")
[[ $ir =~ ^[1-9][0-9]*$ ]]
test "$ir" = "$(awk '/Collected *:/{print $NF}' "$out/run.log")"
echo "Ir=$ir"
