#!/usr/bin/env bash
# Run each mode in a new directory on Linux, with CPPFLAGS/LDLIBS for GMP.
set -euo pipefail
test "$(uname -s)" = Linux
if (( $# != 3 )); then echo 'usage: bash run.sh DEPTH_DIR OUTPUT_DIR MODE' >&2; exit 2; fi
here=$(cd "$(dirname "$0")" && pwd)
src=$(realpath -e "$1")
out=$(realpath -m "$2")
tag=$3
mkdir -p "$out"
mkdir "$out/$tag-src"
cd "$out/$tag-src"
cp "$src"/*.{cpp,hpp,py,sh} .
ulimit -c 0
ulimit -s 8192
export CPPFLAGS="${CPPFLAGS:-} -mssse3"
export TMPDIR="$out"
flags=$(sed -n '/^exec "\$checker"/,$p' "$src/deep.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
[[ "$flags" == *"--spine-work=16384"* ]]
exe="$out/$tag"
run(){
   local rc=0
   "$exe" $flags --stats "$2" >"$out/$tag-$1.log" 2>&1 || rc=$?
   echo "$tag-$1 exit=$rc"
   test "$rc" = "$3"
}
ir(){
   valgrind --tool=callgrind --callgrind-out-file="$out/$tag-$1.cg" \
      "$exe" $flags --stats "$2" >"$out/$tag-$1-ir.log" 2>&1
   grep '^totals:' "$out/$tag-$1.cg"
}
case "$tag" in
    totals) cp "$here/meter.hpp" .; python3 "$here/instrument.py" ;;
    last) python3 "$here/tail.py" ;;
    names|right|congruent|early)
        python3 "$here/names.py"
        if [[ "$tag" == early ]]; then
            python3 "$here/congruent.py"
        elif [[ "$tag" != names ]]; then
            python3 "$here/$tag.py"
        fi ;;
    *) exit 2 ;;
esac
if [[ "$tag" == names || "$tag" == early ]]; then
   python3 build_pgo.py --arena --output "$exe" --probes "$PROBES" "$REPORT"
   sha256sum "$exe"
   sed "s|/deep\"|/$tag\"|" "$src/deep.sh" > "$out/$tag.sh"
   grep -q "/$tag\"" "$out/$tag.sh"
   if [[ "${BUILD_ONLY:-0}" == 1 ]]; then exit 0; fi
   cp "$here/dag.cpp" .
   g++ -std=c++20 -O2 -DSCOPECHECK_GMP $CPPFLAGS dag.cpp ${LDLIBS:--lgmpxx -lgmp} -o "$out/dag"
   "$out/dag"
else
   opts=()
   if [[ "$tag" == right ]]; then opts+=(-DPATH_INSPECT); fi
   g++ -std=c++20 -O3 -DNDEBUG -DSCOPECHECK_GMP -DSCOPECHECK_ARENA $CPPFLAGS \
      "${opts[@]}" main.cpp ${LDLIBS:--lgmpxx -lgmp} -o "$exe"
fi
case "$tag" in
    totals)
        run 461 "$PREFIX461" 0
        run middle "$CLOSURE" 0
        run full "$FULL" 0 ;;
    names|early)
        ir 461 "$PREFIX461"
        ir middle "$CLOSURE"
        if [[ "${FULL_IR:-0}" == 1 ]]; then ir whole "$FULL"; fi
        run full "$FULL" 0
        if [[ "$tag" == names ]]; then run navier "$NAVIER" 2; else run navier "$NAVIER" 0; fi ;;
    last)
        run navier "$NAVIER" 2
        run reach "$REACH" 2
        run con "$CON" 2 ;;
    right) run navier "$NAVIER" 2 ;;
    congruent) run navier "$NAVIER" 0 ;;
esac
