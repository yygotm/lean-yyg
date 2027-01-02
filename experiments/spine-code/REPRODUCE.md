# Linux での再現

[wide の全構成の手順](../frontiers/REPRODUCE.md)で準備した入力、実行ファイル、コンパイラ、フラグ、変数を使う。Linux、外付けSSD上の作業場所、スワップなし、優先度を下げた専用の15 GiB制限の範囲で実行した。

```bash
set -euo pipefail
test "$(uname -s)" = Linux
ulimit -s 8192
export LC_ALL=C
unset AYU_BINARY SCOPECHECK_BINARY
exp="$repo/experiments/spine-code"
wide="$OUT/frontiers/wide"
prior="$OUT/rendezvous"
study="$repo/experiments/whole-compiler"
bench="$repo/experiments/parallel-vm"
mkdir "$OUT/spine-code"
cd "$OUT/spine-code"
export TMPDIR="$PWD"
flags=$(sed -n '/^exec "\$checker"/,$p' "$OUT/src/run-arena.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
for tag in packed joint online;do
  python3 "$exp/paircode.py" "$wide-src" "$tag-src" "$tag"
  python3 "$study/build_whole.py" "$tag-src" "$tag" "$PROBES" "$REPORT" "$study/rules.ayu" >"$tag.log" 2>&1
  cmp "$wide/checks.json" "$tag/checks.json"
done
for tag in wide packed joint orleans online;do
  src="$tag-src"
  bin="$PWD/$tag/ayu"
  if [[ $tag == wide ]];then src="$wide-src";bin="$wide/ayu";fi
  if [[ $tag != orleans ]];then
    python3 "$exp/nodes.py" "$src" "$tag-diag"
    clang --driver-mode=g++ $CPPFLAGS -std=c++20 -DSCOPECHECK_GMP -DSCOPECHECK_ARENA -DNDEBUG -march=x86-64-v3 -O2 "$tag-diag/main.cpp" $LDLIBS -o "$tag-diag/ayu"
  fi
  for data in short middle;do
    file="$SHORT"
    if [[ $data == middle ]];then file="$MIDDLE";fi
    if [[ $tag == orleans ]];then
      taskset -c 4,5,6,7 bash "$repo/experiments/rendezvous/bench-orleans.sh" "$prior/orleans-local/pkg/orleans" "$file" >"orleans.$data" 2>&1
    else
      taskset -c 4,5,6,7 bash "$bench/bench36.sh" ayu "$bin" "$file" $flags >"$tag.$data" 2>&1
      "./$tag-diag/ayu" $flags "$file" >"$tag-diag/$data" 2>&1
    fi
  done
done
mkdir tested
(
  cd tested
  for tag in joint packed online;do ln -s "../$tag-src" "$tag-src";done
  bash "$exp/test-plan.sh" >cases.log
)
python3 "$study/delta505.py" "$DELTA" "$LEAN_CHECKER" "$OUT/src/run-arena.sh" "$wide/ayu" packed/ayu joint/ayu online/ayu >all-delta.tsv
python3 "$repo/experiments/rendezvous/crosscheck.py" "$LEAN_CHECKER" "$OUT/src/run-arena.sh" "$wide/ayu" packed/ayu joint/ayu >joins.log
python3 "$repo/experiments/rendezvous/crosscheck.py" "$LEAN_CHECKER" "$OUT/src/run-arena.sh" "$wide/ayu" online/ayu >online-tests.log
python3 "$exp/summary.py" . "$wide" >results.tsv
```

結果表の vm_slots は実行した各命令列の長さの総和、skipped はその中で再利用できた枠数。nodes は検査全体で作った一時項、plan_nodes はそのうち命令列の実行中に作った個数。pairs はコンパイル時の結合回数、pair_calls と pair_hits は実行時の2引数命令呼び出し数と一括再利用の命中数。
