#!/usr/bin/env bash
# Build in a new directory with the registered Julia archive and project.
set -euo pipefail
test "$(uname -s)" = Linux
cmd=$1
cd "$2"
common=(--unshare-all --die-with-parent --new-session --ro-bind /usr /usr
   --symlink usr/bin /bin --symlink usr/lib /lib --symlink usr/lib64 /lib64
   --proc /proc --dev /dev --tmpfs /tmp --clearenv --setenv PATH /usr/bin:/bin
   --setenv HOME /work/home --setenv LC_ALL C)
if [[ "$cmd" == build ]]; then
    curl -fsSL --max-time 120 -o src.tar.gz https://codeload.github.com/tani/Lean.jl/tar.gz/f260c26a1a7b90f531a42fd9d7eaae32f9c9c41d
    curl -fsSL --max-time 280 -o runtime.tar.gz https://julialang-s3.julialang.org/bin/linux/x64/1.14/julia-1.14.0-rc1-linux-x86_64.tar.gz
    sha256sum *.tar.gz
    test "$(openssl dgst -sha256 -binary runtime.tar.gz|base64)" = OBwiToqjrlfrGb1gz0fhiHqs9NG59a6SclWRaxumQl0=
    mkdir out
    exec bwrap "${common[@]}" --ro-bind "$PWD" /src --bind "$PWD/out" /work --chdir /work bash -se <<'BUILD'
mkdir pkg runtime home
tar -xzf /src/src.tar.gz --strip-components=1 -C pkg
tar -xzf /src/runtime.tar.gz --strip-components=1 -C runtime
cd pkg
/work/runtime/bin/julia -O3 --min-optlevel=3 --inline=yes --startup-file=no --threads=1 --project=. -e 'using Lean'
BUILD
fi
test "$cmd" = run
exec bwrap "${common[@]}" --ro-bind "$PWD/out" /work --ro-bind "$(realpath -e "$3")" /input.ndjson \
   --chdir /work/pkg /usr/bin/time -f 'user=%U sys=%S wall=%e rss_kib=%M exit=%x' \
   /usr/bin/perf stat -x ';' -e instructions:u -- /work/runtime/bin/julia -O3 \
   --min-optlevel=3 --inline=yes --startup-file=no --threads=1 --project=. bin/check.jl /input.ndjson
