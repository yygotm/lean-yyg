#!/usr/bin/env bash
# Linux; each input path is resolved before any directory change.
set -euo pipefail
test "$(uname -s)" = Linux
if (( $# != 8 )); then
    echo 'usage: bash measure.sh DEPTH_DIR NEW_DIR PROBES REPORT CLOSURE FULL_SAMPLE_JSON LEAN_BIN CORPUS' >&2
    exit 2
fi
here=$(cd "$(dirname "$0")" && pwd)
repo=$(realpath "$here/../..")
region=$repo/experiments/universe-store/middle
src=$(realpath -e "$1")
out=$(realpath -m "$2")
probes=$(realpath -e "$3")
report=$(realpath -e "$4")
closure=$(realpath -e "$5")
sample=$(realpath -e "$6")
lean=$(realpath -e "$7")
corpus=$(realpath -e "$8")
mkdir "$out"
export LEAN_NUM_THREADS=1
ulimit -s 8192
export CPPFLAGS="${CPPFLAGS:-} -mssse3"
export SCOPECHECK_SAMPLE_IDS="$out/ids"
python3 "$region/select_middle.py" ids "$sample" "$closure" > "$out/ids"
flags=$(sed -n '/^exec "\$checker"/,$p' "$src/deep.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
[[ "$flags" == *"--spine-work=16384"* ]]
diag(){
    g++ -O3 -std=c++20 -DNDEBUG -DSCOPECHECK_ARENA -DSCOPECHECK_GMP -DVIEW_COUNTS \
       $CPPFLAGS "$@" main.cpp ${LDLIBS:--lgmpxx -lgmp} -o "$out/$name"
    "$out/$name" $flags --stats "$closure" 2>"$out/$name.log"
}
for tag in base views; do
    mkdir "$out/$tag-src"
    cd "$out/$tag-src"
    cp "$src"/*.{hpp,cpp,sh,py} "$region/sample_region.hpp" "$here/views.hpp" .
    python3 "$region/instrument.py"
    python3 "$here/attach.py" "$tag"
    python3 build_pgo.py --arena --output "$out/$tag" --probes "$probes" "$report"
    valgrind --tool=callgrind --collect-atstart=no --callgrind-out-file="$out/$tag.cg" \
        "$out/$tag" $flags --stats "$closure" 2>"$out/$tag-ir.log"
    test "$(grep -c '^sample ' "$out/$tag-ir.log")" = 24
    grep '^totals:' "$out/$tag.cg"
    mkdir "$out/$tag-count"
    cd "$out/$tag-count"
    cp "$src"/*.hpp "$src/main.cpp" "$region/sample_region.hpp" "$here/views.hpp" .
    python3 "$region/instrument.py"
    python3 "$here/attach.py" "$tag" counts
    name=$tag-count
    diag
done
name=oracle
diag -DVIEW_ORACLE
cd "$out"
python3 "$here/totals.py" > counts.tsv
unset SCOPECHECK_SAMPLE_IDS
python3 "$here/verify.py" "$out/tests" "$lean" ./base ./views ./oracle $flags
args=()
for opt in $flags; do args+=("--checker-arg=$opt"); done
for name in base views; do
    python3 "$repo/check_corpus.py" "./$name" "$corpus" --timeout 180 --filewise "${args[@]}" > "$name.json"
done
python3 - <<'PY'
import json
a,b=[json.load(open(name+'.json')) for name in ('base','views')]
def outcomes(d):
    return {k:v['status'] for k,v in d['files'].items()}
print(a['counts'],b['counts'])
assert len(a['files'])==493 and outcomes(a)==outcomes(b)
PY
