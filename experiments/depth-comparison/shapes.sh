#!/usr/bin/env bash
set -euo pipefail
test "$(uname -s)" = Linux
if (( $# != 5 )); then
    echo "usage: bash shapes.sh SOURCE NEW_DIR FULL_NDJSON SAMPLE_JSON SPINE_BUDGET" >&2
    exit 2
fi
here=$(cd "$(dirname "$0")" && pwd)
prev="$here/../conversion-cost"
input=$(realpath -e "$3")
sample=$(realpath -e "$4")
mkdir "$2"
cp "$1"/*.hpp "$1"/{main.cpp,run-arena.sh} "$prev/costs.hpp" "$2/"
cd "$2"
python3 "$prev/instrument_costs.py"
python3 "$here/instrument_shapes.py"
g++ -std=c++20 -O3 -DNDEBUG -DSCOPECHECK_NODE_PROFILE -DSCOPECHECK_ARENA -DSCOPECHECK_GMP \
    -mssse3 ${CPPFLAGS:-} main.cpp ${LDLIBS:--lgmpxx -lgmp} -o shape
python3 -c 'import json,sys;print(*[x["original"] for x in json.load(open(sys.argv[1]))])' "$sample" >full.ids
export SCOPECHECK_COST_IDS="$PWD/full.ids"
flags=$(sed -n '/^exec "\$checker"/,$p' run-arena.sh | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
flags="${flags/--spine-work=4096/--spine-work=$5}"
[[ $flags == *"--spine-work=$5"* ]]
ulimit -s 8192
./shape $flags --bounded-spine-search --stats "$input" 2>full.log
python3 "$prev/report_costs.py" full.log > costs.txt
python3 "$here/report_shapes.py" full.log "$input" > top.tsv
