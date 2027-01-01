#!/usr/bin/env bash
# Linux only. Invoked inside a 15 GiB cgroup with a fixed physical CPU set.
set -euo pipefail
test "$(uname -s)" = Linux
tag=$1
exe=$(realpath -e "$2")
input=$(realpath -e "$3")
shift 3
case $tag in
  doppio) expected=ad803a392c206e5ace44983dac0fac5e2b6b59371b280e47b41e69c58fa17bfa; name=doppio;;
  lean-meat) expected=2a5cd32ed22b454a11c6af498ca45624dafe9fa3d8d47cded578a1b115c3774f; name=bee-lean;;
  ayu) expected=$(sha256sum < "$exe" |cut -d' ' -f1); name=ayu;;
  *) exit 3;;
esac
test "$(sha256sum < "$exe")" = "$expected  -"
ulimit -s 8192
exec bwrap --unshare-all --die-with-parent --new-session \
    --ro-bind /usr /usr --symlink usr/bin /bin --symlink usr/lib /lib \
    --symlink usr/lib64 /lib64 --proc /proc --dev /dev --tmpfs /tmp \
    --ro-bind "$input" /input.ndjson --ro-bind "$exe" "/$name" \
    --clearenv --setenv PATH /usr/bin:/bin --setenv LC_ALL C \
    /usr/bin/time -f 'user=%U sys=%S wall=%e rss_kib=%M exit=%x' \
    /usr/bin/perf stat -x ';' -e instructions:u -- "/$name" "$@" /input.ndjson
