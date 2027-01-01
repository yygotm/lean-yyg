#!/usr/bin/env bash
# Pinned binaries only. Neither source nor a build directory is exposed.
set -euo pipefail
test "$(uname -s)" = Linux
if (( $# != 3 )); then
    echo "usage: bash perf-external.sh {doppio|lean-meat} BINARY NDJSON" >&2
    exit 2
fi
case $1 in
  doppio) exe=/doppio
    expected=ad803a392c206e5ace44983dac0fac5e2b6b59371b280e47b41e69c58fa17bfa ;;
  lean-meat) exe=/bee-lean
    expected=2a5cd32ed22b454a11c6af498ca45624dafe9fa3d8d47cded578a1b115c3774f ;;
  *) exit 2 ;;
esac
binary=$(realpath -e -- "$2")
input=$(realpath -e -- "$3")
test -x "$binary"
test "$(sha256sum < "$binary")" = "$expected  -"
ulimit -s 8192
exec bwrap --unshare-all --die-with-parent --new-session \
    --ro-bind /usr /usr --symlink usr/bin /bin --symlink usr/lib /lib \
    --symlink usr/lib64 /lib64 --proc /proc --dev /dev --tmpfs /tmp \
    --ro-bind "$input" /input.ndjson --ro-bind "$binary" "$exe" \
    --clearenv --setenv PATH /usr/bin:/bin --setenv LC_ALL C \
    /usr/bin/time -f 'user=%U sys=%S wall=%e rss_kib=%M exit=%x' \
    /usr/bin/perf stat -x ';' -e instructions:u -- "$exe" /input.ndjson
