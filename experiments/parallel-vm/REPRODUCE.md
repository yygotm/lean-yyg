# Linuxでの追試

対象は独立実装ayuの実験。リポジトリ直下から作業する。固定した [ayu-fixed](../rigid-heads/options.md) の設定、x86-64 Linux、GCC/G++ 15.2.0、GMP、SSSE3、Python 3.14、GNU time、perf 7.0.14、bubblewrap を使用した。新しい空の作業領域を使い、大きな入力とビルド出力の置き場所を分ける。ファイルのSHAは入力確認と検証記録にだけ使う。

## ビルドと検査

`OUT` は作業ディレクトリ、`PROBES` は独立に作った51件、`REPORT` はその検査記録。いずれも絶対パス。`INPUT` は固定したMathlib、`LEAN_CHECKER` は Lean 4.38.0-rc1 の leanchecker。

```bash
set -euo pipefail
unset AYU_BINARY SCOPECHECK_BINARY
study="$PWD/experiments/parallel-vm"
mkdir -p "$OUT"
bash experiments/rigid-heads/build.sh ayu-fixed "$OUT/base" "$PROBES" "$REPORT"
for mode in workers vm native only; do
  bash "$study/build36.sh" "$mode" "$OUT/base/ayu-src" "$OUT/$mode" "$PROBES" "$REPORT"
done
main="$OUT/base/ayu"
launcher="$OUT/base/ayu.sh"
workers="$OUT/workers/workers"
python3 "$study/verify36.py" "$launcher" "$main" "$workers" "$OUT/vm/vm" \
  "$OUT/only/only" "$OUT/native/native" "$PROBES" "$REPORT"
python3 "$study/ownership.py" "$launcher" "$main" "$workers" "$LEAN_CHECKER" "$INPUT"
```

再試験で同じオプションを渡すための例。`CORPUS` は展開済みの493件を含むディレクトリ。小規模入力は1件ごとに180秒まで、1コアに固定した。複数スレッドの判定確認とスケーリングの計測は別実行。

```bash
flags=$(sed -n '/^exec "\$checker"/,$p' "$launcher" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
args=()
for a in $flags; do args+=("--checker-arg=$a"); done
taskset -c "$CORE" python3 check_corpus.py "$workers" "$CORPUS" --filewise \
  --timeout 180 --checker-arg=--proof-workers=2 "${args[@]}" > "$OUT/w2.json"
for mode in vm only native; do
  taskset -c "$CORE" python3 check_corpus.py "$OUT/$mode/$mode" "$CORPUS" \
    --filewise --timeout 180 "${args[@]}" > "$OUT/$mode.json"
done
```

## 上位実装

[leanerの登録情報](https://github.com/leanprover/lean-kernel-arena/blob/af4cbec9706232708f9f113970d0c1cf4160cef3/checkers/leaner.yaml)と[公開ビルド手順](https://github.com/CarterT27/leaner-public/blob/7b656ced26a41915cd0eadff3c23afc8c1c6c947/arena-build.sh)を使用した。外部のカーネル実装は参照・移植せず、隔離した作業場所でビルドして実行ファイルだけを渡した。対象は0.2.0、ソースの固定コミットは `7b656ced26a41915cd0eadff3c23afc8c1c6c947`。Nixの代わりにLinuxのシステムライブラリを使用した。外部のアーカイブは同梱していない。

| 配布物 | SHA-256 |
|---|---|
| leanerのGitHubソースアーカイブ | `a81bbd74fec0ca9dc6d73a89da30a638aef0697370bfb6dd49234f6743f031af` |
| Blood 0.0.28 | `6722f48ec0407017595c0539682077132385607710f1657e3766884a6483365b` |
| LLVM 23.1.8 | `d14d3b1a4aa77813d489e79ea27c9dd8f9d560f6be416ece307dffaf8e3a4c0b` |
| PGOのInit用 Lean 4.37.1 | `dd354d8f12414de3ca9c53290c70c38f4272bd6d6c9b659da24fd3438873bea1` |

外部ビルドのディレクトリは書き込み可能な専用領域、ツール類は隔離内で展開したものを使用した。ネットワークなし、専用の一時ホーム、1コアで次の公開ビルドコマンドを実行。対象CPUで自動選択されたのはAVX2。

```bash
export PATH=/work/llvm/bin:/work/lean/bin:/usr/bin:/bin
export LEAN_NUM_THREADS=1
python3 scripts/build_optimized.py --auto-isa --blood "$BLOOD" --clang /work/llvm/bin/clang -o leaner
```

lean-meatとdoppioは[既存の外部比較](../rigid-heads/hardware.md)と同じバイナリ。lean-meatは公開PGOデータの一部のみを適用できたローカルビルド。この3実装はランチャーで実行ファイルのSHAを照合する。別ビルドはハッシュが変わり得るので、同じ実行ファイルとして扱えない。

10位[lean-jlの登録情報](https://github.com/leanprover/lean-kernel-arena/blob/af4cbec9706232708f9f113970d0c1cf4160cef3/checkers/lean-jl.yaml)にあるビルドと実行コマンドを使用。Juliaは[公式環境](https://github.com/leanprover/lean-kernel-arena/blob/af4cbec9706232708f9f113970d0c1cf4160cef3/flake.nix)と同じ1.14.0-rc1配布物（SHA-256 `381c224e8aa3ae57eb19bd60cf47e1887aacf4d1b9f5ae927255916b1ba6425d`）。Lean.jlの固定コミットは `f260c26a1a7b90f531a42fd9d7eaae32f9c9c41d`、アーカイブは `03aa4f418ee7022b6b0dd93c40b49f6a79105e9dfb8e9b427ef4790b8e45c22b`。隔離して事前コンパイルしたプロジェクトとランタイムを実行時に読み取り専用でマウントした。再現には [julia36.sh](julia36.sh) の `build` を新規ディレクトリで1回実行する。

## 計測

主試験は物理コアの異なる論理CPU 4–7。親スコープは `systemd-run --user --scope -p MemoryMax=16106127360 -p MemorySwapMax=0`、優先度は `chrt -i 0 ionice -c3`。一度に走る計測プロセスはこのCPU集合で1つ。別のCPU集合でビルド、回帰試験、補足計測も行った。外側のCPUとメモリ制約を維持したシェル内で次のように実行する。

```bash
ulimit -s 8192
bench() { taskset -c 4-7 bash "$study/bench36.sh" "$@"; }
bench ayu "$main" "$INPUT" $flags
bench lean-meat "$MEAT" "$INPUT"
bench doppio "$DOPPIO" "$INPUT"
taskset -c 4-7 bash "$study/julia36.sh" run "$JULIA_DIR" "$INPUT"
for n in 1 2 3 4; do bench ayu "$workers" "$INPUT" --proof-workers=$n $flags; done
for mode in vm only native; do bench ayu "$OUT/$mode/$mode" "$INPUT" $flags; done
for n in 8 4; do taskset -c 4-7 bash "$study/leader36.sh" "$LEADER" "$INPUT" "$n"; done
# 読み込み単体は検査をしない。終了値2を確認する。
bench ayu "$main" "$INPUT" $flags --load-only || test "$?" = 2
```

補足試験の物理8コアは論理CPU 1–3、8、9、12、14、15。公式leanerと同じスタック上限128 MiBを全プログラムに適用した。別シェルで `ulimit -s 131072` とし、ayu用には `bench36.sh` の `ulimit -s 8192` を `ulimit -s 131072` に変更したコピーを使用する。leanerの8スレッドで開始し、ayuの固定版、3スレッド版、leanerの8スレッドの順で全体を測定した。

#10位[lean-jlの登録情報](https://github.com/leanprover/lean-kernel-arena/blob/af4cbec9706232708f9f113970d0c1cf4160cef3/checkers/lean-jl.yaml)にあるビルドと実行コマンドを使用。Juliaは[公式環境](https://github.com/leanprover/lean-kernel-arena/blob/af4cbec9706232708f9f113970d0c1cf4160cef3/flake.nix)と同じ1.14.0-rc1配布物（SHA-256 `381c224e8aa3ae57eb19bd60cf47e1887aacf4d1b9f5ae927255916b1ba6425d`）。Lean.jlの固定コミットは `f260c26a1a7b90f531a42fd9d7eaae32f9c9c41d`、アーカイブは `03aa4f418ee7022b6b0dd93c40b49f6a79105e9dfb8e9b427ef4790b8e45c22b`。隔離して事前コンパイルしたプロジェクトとランタイムを実行時に読み取り専用でマウントした。再現には [julia36.sh](julia36.sh) の `build` を新規ディレクトリで1回実行する。

## 計測バイナリのSHA-256

| 実装 | SHA-256 |
|---|---|
| leaner | `dbe6daaed839b84128ab004cb149268074c8ef56b3be32fb9a21c0b329d2f0c1` |
| lean-meat | `2a5cd32ed22b454a11c6af498ca45624dafe9fa3d8d47cded578a1b115c3774f` |
| doppio | `ad803a392c206e5ace44983dac0fac5e2b6b59371b280e47b41e69c58fa17bfa` |
| ayu-fixed | `c6589e06f194ac0023839d92b6c8b7a5f5a0c4950dca5fe8833b25596a4f7997` |
| workers | `6b717ca4772116fab1c3a8620eaefd1487f55b6d4ba95c1ad466642bec51d51e` |
| vm | `308c0f4fcddfcc93d84199e49aa9f1d73665eb13325e047825af144f8921cda7` |
| only | `4dd79f704b5308cf7717b94a1b6cda21cc9bf9eb2477ed8d453970217bc48514` |
| native | `999c352b44836ab1f325db5c8fb5d29099b44654a5ae491763d6932796ea88fc` |
