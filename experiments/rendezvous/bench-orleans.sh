#!/usr/bin/env bash
set -euo pipefail
test "$(uname -s)" = Linux
exe=$(realpath -e "$1")
input=$(realpath -e "$2")
ulimit -s 8192
exec bwrap --unshare-all --die-with-parent --new-session \
    --ro-bind /usr /usr --symlink usr/bin /bin --symlink usr/lib /lib \
    --symlink usr/lib64 /lib64 --proc /proc --dev /dev --tmpfs /tmp \
    --ro-bind "$input" /input.ndjson --ro-bind "$exe" /orleans \
    --clearenv --setenv PATH /usr/bin:/bin --setenv LC_ALL C \
    /usr/bin/time -f 'user=%U sys=%S wall=%e rss_kib=%M exit=%x' \
    /usr/bin/perf stat -x ';' -e instructions:u -- /orleans check /input.ndjson 8 --lean=format
