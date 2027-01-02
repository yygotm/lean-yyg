# Linux での再現手順

[比較用バイナリと入力](../parallel-vm/REPRODUCE.md)を準備する。以下はリポジトリ直下のシェルから実行する。入力は同じエクスポートでそろえる。大きなデータ、実行ファイル、PGOのプロファイルはリポジトリに含まない。Clang 23.1.8 と llvm-profdata を PATH に置く。GMPのヘッダに追加の指定が必要な場合は CPPFLAGS に、静的GMPのライブラリ指定は LDLIBS に設定する。対象は x86-64-v3 Linux。

```bash
set -euo pipefail
test "$(uname -s)" = Linux
unset AYU_BINARY SCOPECHECK_BINARY
study="$PWD/experiments/whole-compiler"
bench="$PWD/experiments/parallel-vm"
repo="$PWD"
# OUT は空の作業場所。PROBES、REPORT は独立51件と公式Leanの記録。
# OUT、PROBES、REPORT、CORPUS、INPUT、SHORT、MIDDLE は全て絶対パス。
mkdir -p "$OUT"
bash experiments/rigid-heads/build.sh ayu-fixed "$OUT/base" "$PROBES" "$REPORT"
cd "$OUT"
cp -R base/ayu-src src
cp base/ayu.sh src/run-arena.sh
ulimit -s 8192
export LC_ALL=C TMPDIR="$OUT" CPPFLAGS="${CPPFLAGS:-} -mssse3"
python3 "$study/test_compiler.py"
python3 "$study/build_whole.py" src control "$PROBES" "$REPORT" control
python3 "$study/build_whole.py" src fullpass "$PROBES" "$REPORT" "$study/rules.ayu"
cmp control/input.ll fullpass/input.ll
python3 "$study/verify.py" src/run-arena.sh "$PROBES" "$REPORT" base/ayu control/ayu fullpass/ayu > verified.json
python3 "$study/packet.py" src packet-src
python3 "$study/build_whole.py" packet-src packet "$PROBES" "$REPORT" control
cmp control/checks.json packet/checks.json
```

`control` は独自変換なし。`fullpass/report.json` の versions は実際の専用関数名と元関数・束縛した引数、edges は書き換えた呼び出し元と関数内の行オフセットと行き先。入力IRを外部から任意に与える用途には対応しない。規則を変える場合は新しい出力場所を使う。

## 計測と回帰試験

測定シェルは物理4コアに割り当て、同時に1本だけ実行する。使用した外側の設定は `systemd-run --user --scope -p MemoryMax=16106127360 -p MemorySwapMax=0 chrt -i 0 ionice -c3 taskset -c 4,5,6,7`。外部プログラムは固定済みの実行ファイルを使う。ランチャーの詳細と Julia の実行環境は[上位実装の追試](../parallel-vm/REPRODUCE.md)を参照。

```bash
flags=$(sed -n '/^exec "\$checker"/,$p' src/run-arena.sh | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
args=()
for a in $flags;do args+=("--checker-arg=$a");done
# LEADER、JL、MEAT、DOPPIO は各ランチャーが要求する実行ファイルまたは環境の場所。
bash "$bench/leader36.sh" "$LEADER" "$INPUT" 8 >l8.full 2>&1
bash "$bench/julia36.sh" run "$JL" "$INPUT" >jl.full 2>&1
measure() { bash "$bench/bench36.sh" ayu "$1" "$2" $flags > "$3" 2>&1; }
measure "$OUT/base/ayu" "$INPUT" fixed.full
for m in control fullpass;do
  measure "$OUT/$m/ayu" "$SHORT" "$m.short"
  measure "$OUT/$m/ayu" "$MIDDLE" "$m.middle"
  measure "$OUT/$m/ayu" "$INPUT" "$m.full"
done
for m in fixed control fullpass;do
  bin="$OUT/$m/ayu"
  if [[ $m == fixed ]];then bin="$OUT/base/ayu";fi
  bash "$bench/bench36.sh" ayu "$bin" "$INPUT" --load-only $flags > "$m.load" 2>&1 || test $? = 2
done
for m in control packet;do measure "$OUT/$m/ayu" "$SHORT" "$m.packet.short";done
for m in control packet;do measure "$OUT/$m/ayu" "$MIDDLE" "$m.packet.middle";done
bash "$bench/bench36.sh" lean-meat "$MEAT" "$INPUT" >lean-meat.full 2>&1
bash "$bench/bench36.sh" doppio "$DOPPIO" "$INPUT" >doppio.full 2>&1
```

回帰試験は計測用CPUの外で各試験を1コアに固定する。固定版の照合用記録を使用した。再生成するなら以下のようにする。`EXTRA` は残る正例10件の名前と絶対パスをタブで区切ったヘッダなしファイル。Mathlibの行名は `mathlib`、他は [判定表](README.md) を参照。

```bash
for mode in base control fullpass;do
  python3 "$repo/check_corpus.py" "$OUT/$mode/ayu" "$CORPUS" --filewise --timeout 180 "${args[@]}" > "$mode/corpus.json"
done
while IFS=$'\t' read -r name file; do
  rc=0
  timeout 480s "$OUT/base/ayu" $flags "$file" >/dev/null 2>&1 || rc=$?
  printf '%s\t%s\t%s\n' "$name" "$file" "$rc"
done < "$EXTRA" > fixed-extra.tsv
for m in control fullpass; do
  while IFS=$'\t' read -r name file ref; do
    [[ $name == mathlib ]] && continue
    rc=0
    timeout 480s "$OUT/$m/ayu" $flags "$file" >/dev/null 2>&1 || rc=$?
    printf '%s\t%s\t%s\n' "$name" "$ref" "$rc"
  done < fixed-extra.tsv > "$m/extra.tsv"
done
python3 "$study/audit.py" . base/corpus.json fixed-extra.tsv > results.tsv
```

判定用の終了値は受理0、拒否1、保留2。読み込み診断の終了値2は検査試験に含めない。SHA照合は入力と計測環境の識別だけに用いる。
