#!/usr/bin/env bash
# The source directory is the output of ../record-reader/build.sh reader.
set -euo pipefail
test "$(uname -s)" = Linux
if (( $# != 5 )); then
    echo "usage: bash run.sh READER_DIR NEW_DIR FULL_NDJSON CLOSURE_NDJSON SAMPLE" >&2
    exit 2
fi
here=$(cd "$(dirname "$0")" && pwd)
reader=$(realpath -e "$1")
dest=$(realpath -m "$2")
full=$(realpath -e "$3")
closure=$(realpath -e "$4")
sample=$(realpath -e "$5")
mkdir "$dest"
cd "$dest"
cp "$reader"/*.hpp "$reader/main.cpp" "$here/costs.hpp" .
python3 "$here/instrument_costs.py"
g++ -std=c++20 -O3 -DNDEBUG -DSCOPECHECK_ARENA -DSCOPECHECK_GMP -mssse3 \
    ${CPPFLAGS:-} main.cpp ${LDLIBS:--lgmpxx -lgmp} -o trace
python3 -c 'import json,sys;print(*[x["original"] for x in json.load(open(sys.argv[1]))])' "$sample" > full.ids
python3 "$here/../universe-store/middle/select_middle.py" ids "$sample" "$closure" > closure.ids
flags=$(sed -n '/^exec "\$checker"/,$p' "$reader/run-arena.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
for mode in closure full; do
    export SCOPECHECK_COST_IDS="$dest/$mode.ids"
    for n in 4096 16384 1024 2048 8192; do
        if [[ $mode == full && $n != 4096 && $n != 16384 ]]; then continue; fi
        tag=$mode
        if [[ $n != 4096 ]]; then tag=$mode-$n; fi
        opts=${flags/--spine-work=4096/--spine-work=$n}
        [[ $opts == *"--spine-work=$n"* ]]
        ./trace $opts --bounded-spine-search --stats "${!mode}" 2>"$tag.log"
        python3 "$here/report_costs.py" "$tag.log" --save-roots "$tag.roots" > "$tag.txt"
        if [[ $mode == full ]]; then
            python3 "$here/by_theorem.py" "$sample" "$tag.log" > "$tag.tsv"
        fi
    done
done
