#!/usr/bin/env bash
# Run only in a fresh diagnostic directory with the same build as results.tsv.
set -euo pipefail
test "$(uname -s)" = Linux
test "$#" = 5
ulimit -s 8192
mkdir samples
launcher=src/run-arena.sh
flags=$(sed -n '/^exec "\$checker"/,$p' "$launcher" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
sample() {
 local tag=$1 file=$2 period=$3
 test ! -e "samples/$tag.data"
 timeout 580 perf record --no-buildid-cache --no-buildid -e instructions:u -c "$period" --all-user --no-bpf-event --no-switch-events -o "samples/$tag.data" -- "$PWD/fullpass/ayu" $flags "$file" > "samples/$tag.out" 2>"samples/$tag.err" || { tail -c 410 "samples/$tag.err";exit 1; }
 tail -c 260 "samples/$tag.err";echo
 perf script -i "samples/$tag.data" -F comm,ip,sym --no-demangle >"samples/$tag.trace" 2>"samples/$tag.report"
 head -10 "samples/$tag.trace" |cut -c1-110
}


sample short "$1" 251017
sample h70 "$2" 510007
sample h80 "$3" 410009
sample middle "$4" 590011
sample math "$5" 2500009
