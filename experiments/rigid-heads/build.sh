#!/usr/bin/env bash
# Assemble one independent checker in a fresh directory and compile only once.
set -euo pipefail
if [[ $(uname -s) != Linux ]] || (( $# != 2 && $# != 4 )); then
    echo 'usage (Linux): bash build.sh {early|marked|frames|selector|ayu|ayu-control|ayu-fixed} NEW_DIR [PROBES REPORT]' >&2
    exit 2
fi
variant=$1
tag=$variant
case "$tag" in early|marked|frames|selector|ayu|ayu-control|ayu-fixed) ;; *) exit 2;; esac
# Both numeric-option experiments produce an executable named ayu.
case "$variant" in ayu-control|ayu-fixed) tag=ayu;; esac
grep -qw ssse3 /proc/cpuinfo || { echo 'SSSE3 required' >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
study=$(dirname "$here")
repo=$(dirname "$study")
out=$(realpath -m -- "$2")
train=()
if (( $# == 4 )); then
    train=(--probes "$(realpath -e "$3")" "$(realpath -e "$4")")
fi
mkdir -- "$out"
mkdir "$out/$tag-src"
cd "$out/$tag-src"
cp "$repo"/*.hpp "$repo"/{main.cpp,bench_fragment.py,build_pgo.py,run-arena.sh} .
sed -i 's/\r$//' *.hpp *.cpp *.py *.sh
for patch in layout dual shared group both trial cold app plan delta manifest; do
    tr -d '\r' < "$study/universe-store/$patch.patch" | git apply --no-index -
done
tr -d '\r' < "$study/record-reader/record.patch" | git apply --no-index --unidiff-zero -
tr -d '\r' < "$study/record-reader/record.hpp" > record.hpp
test "$(grep -c 'static constexpr unsigned max_depth = 512;' kernel.hpp)" = 1
sed -i 's/static constexpr unsigned max_depth = 512;/static constexpr unsigned max_depth = 1024;/' kernel.hpp
python3 "$study/conversion-paths/names.py"
python3 "$study/conversion-paths/congruent.py"
if [[ $tag != early ]]; then
    tr -d '\r' < "$here/head.hpp" > head.hpp
    python3 "$here/rigid.py"
    python3 "$here/marked.py"
    if [[ $tag != marked ]]; then python3 "$here/frames.py"; fi
    if [[ $tag == selector || $tag == ayu ]]; then python3 "$here/selector.py"; fi
    if [[ $tag == ayu ]]; then python3 "$here/binder-reader.py"; fi
fi
case "$variant" in
    ayu-control) python3 "$here/fixed-numbers.py" --train-only ;;
    ayu-fixed) python3 "$here/fixed-numbers.py" ;;
esac
ulimit -s 8192
export CPPFLAGS="${CPPFLAGS:-} -mssse3" TMPDIR="$out"
if (( $# == 4 )); then
    python3 build_pgo.py --arena --output "$out/$tag" "${train[@]}"
else
    # Unprofiled build for local use without training fixtures.
    ${CXX:-g++} $CPPFLAGS -DSCOPECHECK_ARENA -DSCOPECHECK_GMP -O3 -DNDEBUG \
        -std=c++20 main.cpp ${LDLIBS:--lgmpxx -lgmp} -o "$out/$tag"
fi
sed "s/--spine-work=4096/--bounded-spine-search --spine-work=16384/;s|/ayu\"|/$tag\"|" \
    run-arena.sh > "$out/$tag.sh"
grep -q -- "--spine-work=16384" "$out/$tag.sh"
grep -q -- "/$tag\"" "$out/$tag.sh"
if [[ $tag == ayu ]]; then
    sed -i 's/--batch-open-after=64 /--batch-open-after=0 /' "$out/$tag.sh"
    grep -q -- '--batch-open-after=0 ' "$out/$tag.sh"
fi
sha256sum "$out/$tag"
