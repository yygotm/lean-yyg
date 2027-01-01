#!/usr/bin/env bash
# Usage: bash run.sh EARLY_DIR OUTPUT_DIR MODE
set -euo pipefail
test "$(uname -s)" = Linux
test "$#" = 3
here=$(cd "$(dirname "$0")" && pwd)
early=$(realpath -e "$1")
out=$(realpath -m "$2")
tag=$3
case "$tag" in count|split|rigid|marked|oracle|covered|frames|selector) ;; *) exit 2;; esac
mkdir -p "$out"
mkdir "$out/$tag-src"
cd "$out/$tag-src"
cp "$early"/early-src/*.{hpp,cpp,py,sh} "$here/head.hpp" .
export TMPDIR="$out"
export CPPFLAGS="${CPPFLAGS:-} -mssse3"
ulimit -c 0
ulimit -s 8192
flags=$(sed -n '/^exec "\$checker"/,$p' "$early/early.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
[[ "$flags" == *"--spine-work=16384"* ]]
exe="$out/$tag"
extra=()
case "$tag" in
    count|split) python3 "$here/$tag.py" ;;
    *)
        python3 "$here/rigid.py"
        if test "$tag" != rigid; then python3 "$here/marked.py"; fi
        if test "$tag" = oracle; then extra+=(-DCHECK_RIGID); fi
        if [[ $tag == frames || $tag == selector ]]; then python3 "$here/frames.py"; fi
        if test "$tag" = selector; then python3 "$here/selector.py"; fi
        if test "$tag" = covered; then python3 "$here/covered.py"; fi
        ;;
esac
case "$tag" in
    count|split|oracle)
        g++ -O3 -std=c++20 -DSCOPECHECK_ARENA -DSCOPECHECK_GMP -DNDEBUG "${extra[@]}" $CPPFLAGS main.cpp $LDLIBS -o "$exe" ;;
    *)
        python3 build_pgo.py --arena --output "$exe" --probes "$PROBES" "$REPORT" ;;
esac
sha256sum "$exe"
sed "s|/early\"|/$tag\"|" "$early/early.sh" > "$out/$tag.sh"
grep -q "/$tag\"" "$out/$tag.sh"
if [[ "${BUILD_ONLY:-0}" == 1 ]]; then exit; fi

run(){
    /usr/bin/time -o "$out/$tag-$1.time" -f 'user=%U sys=%S wall=%e rss_kib=%M exit=%x' \
        "$exe" $flags --stats "$2" >"$out/$tag-$1.log" 2>&1
}
ir(){
    valgrind --tool=callgrind --callgrind-out-file="$out/$tag-$1.cg" \
        "$exe" $flags --stats "$2" >"$out/$tag-$1-ir.log" 2>&1
    grep '^totals:' "$out/$tag-$1.cg"
}
case "$tag" in
    count)
        run middle "$CLOSURE"
        run full "$FULL"
        python3 "$here/report.py" "$out/count-middle.log" "$out/count-full.log" > "$out/counts.tsv" ;;
    split)
        ir middle "$CLOSURE"
        python3 "$here/split_ir.py" "$out/split-middle.cg" ;;
    oracle) run full "$FULL" ;;
    *)
        ir 461 "$PREFIX461"
        ir middle "$CLOSURE"
        run full "$FULL"
        if [[ "${FULL_IR:-0}" == 1 ]]; then ir whole "$FULL"; fi ;;
esac
