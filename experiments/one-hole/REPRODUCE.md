# Linuxでの再現

[wideの手順](../frontiers/REPRODUCE.md)に沿って変数、ビルド済みのwide、独立入力と公式Leanの判定、固定したOrleansを用意する。作業場所は外付けSSD。低優先度、メモリ上限15 GiB、スワップなしで実行した。

```bash
set -euo pipefail
test "$(uname -s)" = Linux
ulimit -s 8192
export LC_ALL=C
unset AYU_BINARY SCOPECHECK_BINARY
exp="$repo/experiments/one-hole"
wide="$OUT/frontiers/wide"
prior="$OUT/rendezvous"
study="$repo/experiments/whole-compiler"
bench="$repo/experiments/parallel-vm"
mkdir "$OUT/one-hole"
cd "$OUT/one-hole"
export TMPDIR="$PWD"
flags=$(sed -n '/^exec "\$checker"/,$p' "$OUT/src/run-arena.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
for tag in linear forks;do
  python3 "$exp/make_one.py" "$wide-src" "$tag-src" "$tag"
  python3 "$study/build_whole.py" "$tag-src" "$tag" "$PROBES" "$REPORT" "$study/rules.ayu" >"$tag.log" 2>&1
  cmp "$wide/checks.json" "$tag/checks.json"
done
for tag in wide linear forks orleans;do
  bin="$PWD/$tag/ayu"
  if [[ $tag == wide ]];then bin="$wide/ayu";fi
  for data in short middle;do
    file="$SHORT"
    if [[ $data == middle ]];then file="$MIDDLE";fi
    if [[ $tag == orleans ]];then
      taskset -c 4,5,6,7 bash "$repo/experiments/rendezvous/bench-orleans.sh" "$prior/orleans-local/pkg/orleans" "$file" >"orleans.$data" 2>&1
    else
      taskset -c 4,5,6,7 bash "$bench/bench36.sh" ayu "$bin" "$file" $flags >"$tag.$data" 2>&1
    fi
  done
done
for tag in linear forks;do
  python3 "$exp/cost_one.py" "$tag-src" "$tag-diag"
  clang --driver-mode=g++ $CPPFLAGS -std=c++20 -DSCOPECHECK_GMP -DSCOPECHECK_ARENA -DNDEBUG -march=x86-64-v3 -O2 "$tag-diag/main.cpp" $LDLIBS -o "$tag-diag/ayu"
  "./$tag-diag/ayu" $flags "$SHORT" >"$tag-diag/short" 2>&1
  "./$tag-diag/ayu" $flags "$MIDDLE" >"$tag-diag/middle" 2>&1
done
bash "$exp/test-one.sh"
python3 "$study/delta505.py" "$DELTA" "$LEAN_CHECKER" "$OUT/src/run-arena.sh" "$wide/ayu" linear/ayu forks/ayu >extras.tsv
python3 "$repo/experiments/rendezvous/crosscheck.py" "$LEAN_CHECKER" "$OUT/src/run-arena.sh" "$wide/ayu" linear/ayu forks/ayu >joins.log
python3 "$exp/report_one.py" "$wide" >results.tsv
```

SHA-256

```text
short    863143e506fe8b1c1ddca997fb28daac008b808dff2ac90a867cd3628ec5c2c8
middle   b97e1af435eaf87bbf262977c7da31f34a1a6399ac76997f196fb800430ce23d
wide     1191688ce644913a3fd1774d02cf14d0100929f887652fa4c99a50572e6dbb55
linear   735965bd6c5e70324580ed5c52217d34880de33ad447ebaa7fd610377b4748d4
forks    d296317c11b8012b54a3ffef28bab00a3f188e65be8e26d1ebef6f62a0fd786f
orleans  192669222ffa0818b961332cece4a78ff6e30d178aef0d9c2683a4c6bfe581a9
```
