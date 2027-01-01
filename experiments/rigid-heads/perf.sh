#!/usr/bin/env bash
# Collect Ir on original PGO binaries, work counters in separate diagnostic builds.
set -euo pipefail
test "$(uname -s)" = Linux
here=$(cd "$(dirname "$0")" && pwd)
root=$(realpath -e "$1") # output directory of rigid-heads/run.sh
source_dir=$(realpath -e "$2") # includes <tag>-src and <tag>.sh
tag=$3
src="$source_dir/$tag-src"
flags=$(sed -n '/^exec "\$checker"/,$p' "$source_dir/$tag.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
[[ "$flags" == *"--spine-work=16384"* ]]
mkdir "$root/probe-$tag"
cd "$root/probe-$tag"
cp "$src"/*.{hpp,cpp} .
ulimit -s 8192
python3 "$here/probe.py"
g++ -O3 -std=c++20 -DSCOPECHECK_ARENA -DSCOPECHECK_GMP -DNDEBUG \
    -mssse3 $CPPFLAGS main.cpp $LDLIBS -o probe
for x in args-before-unfold discarded-argument beta-ladder args-before-unfold-tree church-numerals; do
    input="$CORPUS/good/perf/$x.ndjson"
    rc=0
    ./probe $flags --stats "$input" >"$x.log" 2>&1 || rc=$?
    echo "$tag $x $rc"
    grep '^probe ' "$x.log"
    if test "$rc" = 2; then continue; fi
    test "$rc" = 0
    valgrind --tool=callgrind --callgrind-out-file="$root/$tag-$x.cg" \
        "$source_dir/$tag" $flags --stats "$input" >"$root/$tag-$x-ir.log" 2>&1
    grep '^totals:' "$root/$tag-$x.cg"
done
