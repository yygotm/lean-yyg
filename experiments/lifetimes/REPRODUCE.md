# wide の一時項を計測する手順

[wide の再現手順](../frontiers/REPRODUCE.md)を実行し、同じ作業場所、入力、起動引数、Clang、GMP、独立51件の判定記録を使用する。計測先は Linux 上の外付け SSD。メモリ上限15 GiB、スワップなし、低優先度、性能実験に使用した論理CPU 4–7で実行した。ここでは計数を目的とし、診断版の命令数と経過時間は競争力の指標に含めない。

```bash
set -euo pipefail
test "$(uname -s)" = Linux
exp="$repo/experiments/lifetimes"
control="$OUT/frontiers"
study="$repo/experiments/whole-compiler"
mkdir "$OUT/lifetimes"
cd "$OUT/lifetimes"
ulimit -s 8192
ulimit -c 0
export TMPDIR="$PWD" LC_ALL=C
unset AYU_BINARY SCOPECHECK_BINARY
flags=$(sed -n '/^exec "\$checker"/,$p' "$OUT/src/run-arena.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
python3 "$exp/trace.py" "$control/wide-src" trace-src
python3 "$study/build_whole.py" trace-src trace "$PROBES" "$REPORT" "$study/rules.ayu" >trace.log 2>&1
cmp trace/checks.json "$control/wide/checks.json"
for tag in short middle full;do
  case "$tag" in
    short) file="$SHORT";;
    middle) file="$MIDDLE";;
    full) file="$INPUT";;
  esac
  timeout 850s ./trace/ayu $flags "$file" >"trace.$tag" 2>&1
done
python3 "$exp/summarize.py" . "$control" > counts.tsv
bash "$exp/test-reuse.sh" "$control/wide-src" fault
```

[集計器](summarize.py)は基準の終了値とチェッカー出力を検査し、診断行を除く統計が全て一致しない場合や、全量の個数が独立した witness の計数と異なる場合は異常終了する。正常終了した場合だけ表を使う。構成ごとの試行回数や投機的な処理を含むので、入力の宣言数・式数とは区別する。

[寿命の単体試験](reuse.cpp)は、宣言検査用の作業領域を直接使う。テスト用に private メソッドへの friend アクセスを与え、宣言を受理する判断は行わない。[試験スクリプト](test-reuse.sh)は各構成のヘッダーを独立にコピーする。意図的に壊した3構成は異常を検出する試験の負の対照だけに使う。
