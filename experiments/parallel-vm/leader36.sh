#!/usr/bin/env bash
# External executable only. Arguments match the af4cbec9 recipe.
set -euo pipefail
test "$(uname -s)" = Linux
binary=$(realpath -e "$1")
input=$(realpath -e "$2")
expected=dbe6daaed839b84128ab004cb149268074c8ef56b3be32fb9a21c0b329d2f0c1
test "$(sha256sum < "$binary")" = "$expected  -"
case $3 in 4|8) threads=$3;; *) exit 3;; esac
exec bwrap --unshare-all --die-with-parent --new-session \
    --ro-bind /usr /usr --symlink usr/bin /bin --symlink usr/lib /lib \
    --symlink usr/lib64 /lib64 --proc /proc --dev /dev --tmpfs /tmp \
    --ro-bind "$input" /input.ndjson --ro-bind "$binary" /leaner \
    --clearenv --setenv PATH /usr/bin:/bin --setenv LC_ALL C \
    /usr/bin/time -f 'user=%U sys=%S wall=%e rss_kib=%M exit=%x' \
    /usr/bin/perf stat -x ';' -e instructions:u -- /leaner check /input.ndjson \
    --threads "$threads" --whole --max-depth 20000 --allow-all-axioms
