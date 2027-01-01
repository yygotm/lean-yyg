#!/usr/bin/env bash
# Same runtime flags as the benchmark. Paths may be relative.
set -euo pipefail
test "$(uname -s)" = Linux
if (( $# != 5 )); then
    echo 'usage: bash check.sh DEPTH_DIR MEASURED_DIR LEAN_BIN CORPUS BASELINE_JSON' >&2
    exit 2
fi
here=$(cd "$(dirname "$0")" && pwd)
depth=$(realpath -e "$1")
out=$(realpath -e "$2")
lean=$(realpath -e "$3")
corpus=$(realpath -e "$4")
control=$(realpath -e "$5")
flags=$(sed -n '/^exec "\$checker"/,$p' "$depth/deep.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
[[ "$flags" == *"--spine-work=16384"* ]]
ulimit -s 8192
ulimit -c 0
cd "$out"
mkdir checks
cd checks
cp "$here/../scope-views/LexicalExamples.lean" .
sed "s/b'views '/b'domain '/" "$here/../scope-views/verify.py" >verify.py
g++ -std=c++20 -O2 -DSCOPECHECK_GMP -mssse3 -I"$out/expect-src" ${CPPFLAGS:-} \
    "$here/boundary.cpp" ${LDLIBS:--lgmpxx -lgmp} -o boundary
./boundary
args=()
for f in $flags; do args+=("--checker-arg=$f");done
for tag in expect pair direct; do
    case "$tag" in
        expect) oracle=oracle ;;
        pair) oracle=confirm ;;
        direct) oracle=direct-check ;;
    esac
    python3 verify.py "$PWD/$tag" "$lean" "$depth/deep" "$out/$tag" "$out/$oracle" $flags
    python3 "$here/../../check_corpus.py" "$out/$tag" "$corpus" --timeout 180 --filewise \
        "${args[@]}" > "$tag.json"
    python3 - "$control" "$tag.json" <<'PY'
import json,sys
a,b=[json.load(open(filename)) for filename in sys.argv[1:]]
print(b['counts'])
def outcomes(batch): return {k:v['status'] for k,v in batch['files'].items()}
assert len(a['files'])==493 and outcomes(a)==outcomes(b)
PY
done
