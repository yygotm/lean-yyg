# Linux での再現

[stream の全案の準備とビルド](../rendezvous/REPRODUCE.md)と同じ固定入力・同じツールを使う。親ディレクトリ OUT は全体コンパイラの作業場所とする。rendezvous の stream-src、stream/ayu、stream/checks.json、stream/corpus.json、stream/extra.tsv と、stream.full の完走記録を保持しておく。比較対象の登録版Orleansとstreamは同じ環境で部分標本と全体に対して再実行する。

入力の SHA-256

- SHORT 先頭461,789行 `863143e506fe8b1c1ddca997fb28daac008b808dff2ac90a867cd3628ec5c2c8`
- MIDDLE 24定理の依存閉包7,589,002行 `b97e1af435eaf87bbf262977c7da31f34a1a6399ac76997f196fb800430ce23d`
- INPUT Mathlib全体118,667,316行 `69b9d2463f562f5aef126a74b64629fe55922370edccbbf00540c9c25a46c290`

## wide 単独ビルド

リポジトリ直下で実行する。[ayu-fixed のビルド先](../rigid-heads/options.md#linuxでの再現)を FIXED、未使用の出力先を NEW、学習用の独立51件と公式Leanの判定を PROBES と REPORT に設定する。GMPとLLVMの設定は全体コンパイラに合わせる。

```bash
bash experiments/frontiers/build-wide.sh "$FIXED" "$NEW" "$PROBES" "$REPORT"
sh "$NEW/bin/ayu.sh" "$INPUT"
```

## 全構成のコンパイル

Linux、Clang 23.1.8、x86-64-v3、LLVMの全体変換、GMP。環境変数の定義、独立した51件の学習と公式Leanの判定記録は上記手順と共通。生成したディレクトリは実験ごとに分ける。通常ビルドのソースは書き換えない。

```bash
set -euo pipefail
test "$(uname -s)" = Linux
exp="$repo/experiments/frontiers"
prior="$OUT/rendezvous"
study="$repo/experiments/whole-compiler"
bench="$repo/experiments/parallel-vm"
mkdir "$OUT/frontiers"
cd "$OUT/frontiers"
ulimit -s 8192
export LC_ALL=C TMPDIR="$PWD"
unset AYU_BINARY SCOPECHECK_BINARY
flags=$(sed -n '/^exec "\$checker"/,$p' "$OUT/src/run-arena.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
for tag in lazy audit keys both edges wide witness;do
  python3 "$exp/scopegen.py" "$prior/stream-src" "$tag-src" "$tag"
  python3 "$study/build_whole.py" "$PWD/$tag-src" "$tag" "$PROBES" "$REPORT" "$study/rules.ayu" > "$tag.log" 2>&1
  cmp "$tag/checks.json" "$prior/stream/checks.json"
done
```

## 測定と照合

実行時は15 GiB、スワップなし、低優先度、スタック8 MiB。性能測定のCPUは4–7。別コアにビルドや回帰試験が同居する区間があった。全量の性能測定は他の性能測定と重ねていない。各1回の実行時間は参考値。回帰試験と性能測定の並列実行は必須ではない。

```bash
for tag in stream lazy keys both audit edges wide;do
  bin="$PWD/$tag/ayu"
  if [[ $tag == stream ]];then bin="$prior/stream/ayu";fi
  for data in short middle;do
    file="$SHORT"
    if [[ $data == middle ]];then file="$MIDDLE";fi
    taskset -c 4,5,6,7 bash "$bench/bench36.sh" ayu "$bin" "$file" $flags > "$tag.$data" 2>&1
  done
done
for data in short middle;do
  file="$SHORT"
  if [[ $data == middle ]];then file="$MIDDLE";fi
  taskset -c 4,5,6,7 bash "$repo/experiments/rendezvous/bench-orleans.sh" "$prior/orleans-local/pkg/orleans" "$file" > "orleans.$data" 2>&1
done
bins=("$prior"/stream/ayu {audit,lazy,keys,both,edges,wide}/ayu)
python3 "$study/delta505.py" "$DELTA" "$LEAN_CHECKER" "$OUT/src/run-arena.sh" "${bins[@]}" >extras.tsv
python3 "$repo/experiments/rendezvous/crosscheck.py" "$LEAN_CHECKER" "$OUT/src/run-arena.sh" "${bins[@]}" >joins.log
taskset -c 4,5,6,7 bash "$bench/bench36.sh" ayu "$PWD/wide/ayu" "$INPUT" $flags >wide.full 2>&1
taskset -c 4,5,6,7 bash "$bench/bench36.sh" ayu "$prior/stream/ayu" "$INPUT" $flags >stream.full 2>&1
taskset -c 4,5,6,7 bash "$repo/experiments/rendezvous/bench-orleans.sh" "$prior/orleans-local/pkg/orleans" "$INPUT" >orleans.full 2>&1
"$PWD/witness/ayu" $flags "$INPUT" >witness.full 2>&1
python3 "$exp/collide.py" witness-src collide-src
clang --driver-mode=g++ $CPPFLAGS -std=c++20 -DSCOPECHECK_GMP -DSCOPECHECK_ARENA -DNDEBUG -march=x86-64-v3 -O2 collide-src/main.cpp $LDLIBS -o collide
./collide $flags "$SHORT" >collide.short 2>&1
python3 "$repo/experiments/rendezvous/crosscheck.py" "$LEAN_CHECKER" "$OUT/src/run-arena.sh" wide/ayu ./collide >collision-test.log
args=()
for flag in $flags;do args+=("--checker-arg=$flag");done
python3 "$repo/check_corpus.py" "$PWD/wide/ayu" "$CORPUS" --filewise --timeout 180 "${args[@]}" >wide/corpus.json
while IFS=$'\t' read -r name file ref;do
  [[ $name == mathlib ]] && continue
  rc=0
  timeout 480s "$PWD/wide/ayu" $flags "$file" >/dev/null 2>"wide/${name//\//-}.err" || rc=$?
  printf '%s\t%s\t%s\n' "$name" "$ref" "$rc"
done < "$FIXED_EXTRA" > wide/extra.tsv
python3 "$exp/summarize.py" . > results.tsv
```

`summarize.py` は部分標本、全体、回帰試験、追加反例、独立試験の記録を照合する。終了値が0のときだけ結果表を使用する。witnessは検証用であり、計測対象に含めない。
