#!/usr/bin/env bash
# Shell paths may be relative. Caller supplies CPPFLAGS and LDLIBS for GMP.
set -euo pipefail
test "$(uname -s)" = Linux
if (( $# != 9 )); then
   echo 'usage: bash measure.sh DEPTH_DIR NEW_DIR PROBES REPORT INPUT461 INPUT20 CLOSURE FULL MODE' >&2
   exit 2
fi
here=$(cd "$(dirname "$0")" && pwd)
depth=$(realpath -e "$1")
out=$(realpath -m "$2")
probes=$(realpath -e "$3")
report=$(realpath -e "$4")
short=$(realpath -e "$5")
heavy=$(realpath -e "$6")
closure=$(realpath -e "$7")
math=$(realpath -e "$8")
mode=$9
mkdir -p "$out"
cd "$out"
mkdir "$mode-src"
cd "$mode-src"
cp "$depth"/*.{hpp,sh,cpp,py} "$here/form.hpp" "$here/observe.hpp" .
export CPPFLAGS="${CPPFLAGS:-} -mssse3"
export TMPDIR="$out"
ulimit -s 8192
ulimit -c 0
flags=$(sed -n '/^exec "\$checker"/,$p' "$depth/deep.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
[[ "$flags" == *"--spine-work=16384"* ]]
diag(){
   g++ -std=c++20 -O3 -DNDEBUG -DSCOPECHECK_ARENA -DSCOPECHECK_GMP $CPPFLAGS "$@" \
       main.cpp ${LDLIBS:--lgmpxx -lgmp} -o "$out/$mode"
}
case "$mode" in
  cost)
    python3 "$here/observe.py"
    python3 "$here/domain_cost.py"
    diag ;;
  expect|reuse|pair|direct|direct-check|oracle|confirm)
    python3 "$here/expect.py"
    if [[ "$mode" != expect && "$mode" != oracle ]]; then python3 "$here/reuse.py"; fi
    if [[ "$mode" == pair || "$mode" == confirm ]]; then python3 "$here/pair.py"; fi
    if [[ "$mode" == confirm ]]; then python3 "$here/confirm.py"; fi
    if [[ "$mode" == direct || "$mode" == direct-check ]]; then python3 "$here/direct.py"; fi
    if [[ "$mode" == oracle || "$mode" == confirm || "$mode" == direct-check ]]; then
       diag -DDOMAIN_ORACLE
    else
       python3 build_pgo.py --arena --output "$out/$mode" --probes "$probes" "$report"
    fi ;;
  trial) test -x "$depth/deep" ;;
  *) exit 2 ;;
esac
binary=$out/$mode
if [[ "$mode" == trial ]]; then binary=$depth/deep; fi
sha256sum "$binary"
run(){
  "$binary" $flags --stats "$2" > "$out/$mode-$1.log" 2>&1
  grep -E '^(domain|paired|normalized|cost|lines=)' "$out/$mode-$1.log"
}
ir(){
   valgrind --tool=callgrind --callgrind-out-file="$out/$mode-$1.cg" \
       "$binary" $flags --stats "$2" > "$out/$mode-$1-ir.log" 2>&1
   grep '^totals:' "$out/$mode-$1.cg"
}
case "$mode" in
  cost) run 461 "$short"; run 20 "$heavy"; run middle "$closure"; run full "$math" ;;
  oracle|confirm|direct-check) run middle "$closure"; run full "$math" ;;
  *) ir 461 "$short"; ir 20 "$heavy"; ir middle "$closure"
     if [[ "$mode" == expect || "$mode" == pair || "$mode" == direct ]]; then run full "$math"; fi ;;
esac
