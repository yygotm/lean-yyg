#!/usr/bin/env bash
# Build a standalone experiment without modifying the checkout or the default reader.
set -euo pipefail
test "$(uname -s)" = Linux
if (( $# != 4 )); then
    echo "usage: bash build.sh {baseline|sse|simd|reader} NEW_DIRECTORY PROBES REPORT" >&2
    exit 2
fi
tag=$1
here=$(cd "$(dirname "$0")" && pwd)
study=$(dirname "$here")/universe-store
root=$(cd "$study/../.." && pwd)
work=$(realpath -m -- "$2")
probes=$(realpath -e -- "$3")
report=$(realpath -e -- "$4")
case $tag in
    baseline) ;;
    reader|sse|simd)
        grep -qw ssse3 /proc/cpuinfo || { echo "SSSE3 required" >&2; exit 2; }
        export CPPFLAGS="${CPPFLAGS:-} -mssse3"
        ;;
    *) exit 2 ;;
esac
mkdir -- "$work"
git -C "$root" archive a72684b | tar -x -C "$work"
cd "$work"
sed -i 's/\r$//' kernel.hpp inductive.hpp main.cpp
for name in layout dual shared group both trial cold app plan delta manifest; do
    tr -d '\r' < "$study/$name.patch" | git apply --no-index -
done
case $tag in
    reader)
        tr -d '\r' < "$here/record.patch" | git apply --no-index --unidiff-zero -
        tr -d '\r' < "$here/record.hpp" > record.hpp
        cp "$here"/verify_{record,stream}.cpp .
        ;;
    simd) export CPPFLAGS="$CPPFLAGS -DSCOPECHECK_SIMD_READER" ;;
esac
python3 build_pgo.py --arena --output "$work/checker" --probes "$probes" "$report"
