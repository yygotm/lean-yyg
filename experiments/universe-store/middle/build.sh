#!/usr/bin/env bash
# Build into an unused directory using the source and probes from the experiment.
set -euo pipefail
test "$(uname -s)" = Linux
if (( $# != 4 )); then
    echo "usage: $0 {visits|short_pass|region-manifest|region-head|region-joint} NEW_DIR PROBES REPORT" >&2
    exit 2
fi
mode=$1
here=$(cd "$(dirname "$0")" && pwd)
study=$(dirname "$here")
root=$(cd "$study/../.." && pwd)
work=$(realpath -m -- "$2")
probes=$(realpath -e -- "$3")
report=$(realpath -e -- "$4")
case $mode in
    visits|short_pass|region-manifest|region-head|region-joint) ;;
    *) echo "unknown diagnostic mode" >&2; exit 2 ;;
esac
mkdir -- "$work"
git -C "$root" archive a72684b | tar -x -C "$work"
cd "$work"
sed -i 's/\r$//' kernel.hpp inductive.hpp
for name in layout dual shared group both trial cold app plan delta manifest; do
    git apply --no-index "$study/$name.patch"
done
case $mode in
    visits|short_pass)
        cp "$here/$mode.hpp" .
        git apply --no-index "$here/$mode.patch"
        ;;
    region-*)
        if [ "$mode" = region-head ]; then
            git apply --no-index "$study/head.patch"
            cp "$study/head_open.hpp" .
        elif [ "$mode" = region-joint ]; then
            git apply --no-index "$study/joint.patch"
            cp "$study/joint.hpp" .
        fi
        cp "$here/sample_region.hpp" .
        python3 "$here/instrument.py"
        ;;
esac
unset SCOPECHECK_SHORT_PASS SCOPECHECK_SAMPLE_IDS SCOPECHECK_VISIT_IDS
if [ "$mode" = visits ]; then
    g++ -std=c++20 -O3 -DNDEBUG -DSCOPECHECK_GMP -DSCOPECHECK_ARENA \
        ${CPPFLAGS:-} main.cpp ${LDLIBS:--lgmpxx -lgmp} -o checker
else
    python3 build_pgo.py --arena --probes "$probes" "$report" --output "$work/checker"
fi
