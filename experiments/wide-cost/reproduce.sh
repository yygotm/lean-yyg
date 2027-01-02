#!/usr/bin/env bash
# Run on the isolated Linux host after the frontiers measurements.
set -euo pipefail
test "$(uname -s)" = Linux
ulimit -s 8192
export LC_ALL=C
unset AYU_BINARY SCOPECHECK_BINARY
exp="$repo/experiments/wide-cost"
wide="$OUT/frontiers/wide"
prior="$repo/experiments/rendezvous"
study="$repo/experiments/whole-compiler"
bench="$repo/experiments/parallel-vm"
mkdir "$OUT/wide-cost"
cd "$OUT/wide-cost"
export TMPDIR="$PWD"
flags=$(sed -n '/^exec "\$checker"/,$p' "$OUT/src/run-arena.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
record() {
  local tag=$1 period=$2 exe=$3
  timeout 120 perf record --no-buildid-cache --no-buildid -e instructions:u -c "$period" \
    --all-user --no-bpf-event --no-switch-events -o "$tag.data" -- "$exe" $flags "$MIDDLE" >"$tag.out" 2>"$tag.err"
  perf script -i "$tag.data" -F comm,ip,sym --no-demangle >"$tag.trace" 2>"$tag.report"
}
build_diag() {
  clang --driver-mode=g++ $CPPFLAGS -std=c++20 -DSCOPECHECK_GMP -DSCOPECHECK_ARENA \
    -DNDEBUG -march=x86-64-v3 -O2 "$@" $LDLIBS
}
for tag in split events;do
  python3 "$exp/isolate.py" "$wide-src" "$tag-new" "$tag"
  build_diag "$tag-new/main.cpp" -o "$tag-new/ayu"
done
for p in 200003 317227;do record "$p" "$p" "$wide/ayu";done
record split 240007 "$PWD/split-new/ayu"
./events-new/ayu $flags "$MIDDLE" >events.out 2>events.err
for tag in wide split;do
  exe="$wide/ayu"
  if [[ $tag == split ]];then exe="$PWD/split-new/ayu";fi
  timeout 520 valgrind --tool=callgrind --callgrind-out-file="$tag.cg" "$exe" $flags "$MIDDLE" >"$tag.cg.out" 2>"$tag.cg.log"
done
python3 "$exp/attribute.py" "$wide" >info.tsv
for tag in first latest;do
  python3 "$exp/parent_index.py" "$wide-src" "$tag-src" "$tag"
  python3 "$study/build_whole.py" "$tag-src" "$tag" "$PROBES" "$REPORT" "$study/rules.ayu" >"$tag.log" 2>&1
  cmp "$tag/checks.json" "$wide/checks.json"
  build_diag -DVERIFY_PARENT "$tag-src/main.cpp" -o "$tag-verify"
  "./$tag-verify" $flags "$SHORT" >"$tag-verify.short" 2>&1
  "./$tag-verify" $flags "$MIDDLE" >"$tag-verify.middle" 2>&1
done
rc=0
taskset -c 4,5,6,7 bash "$bench/bench36.sh" ayu "$wide/ayu" "$MIDDLE" $flags --load-only >load.middle 2>&1 || rc=$?
test "$rc" = 2
for data in short middle;do
  file="$SHORT"
  if [[ $data == middle ]];then file="$MIDDLE";fi
  taskset -c 4,5,6,7 bash "$prior/bench-orleans.sh" "$OUT/rendezvous/orleans-local/pkg/orleans" "$file" >"orleans.$data" 2>&1
  for tag in full first latest;do
    bin="$PWD/$tag/ayu"
    if [[ $tag == full ]];then bin="$wide/ayu";fi
    taskset -c 4,5,6,7 bash "$bench/bench36.sh" ayu "$bin" "$file" $flags >"$tag.$data" 2>&1
  done
done
python3 "$study/delta505.py" "$DELTA" "$LEAN_CHECKER" "$OUT/src/run-arena.sh" "$wide/ayu" first/ayu latest/ayu >extras.tsv
python3 "$prior/crosscheck.py" "$LEAN_CHECKER" "$OUT/src/run-arena.sh" "$wide/ayu" first/ayu latest/ayu >joins.log
python3 "$exp/compare_cost.py" "$wide" >results.tsv 2>budget.txt
