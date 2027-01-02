# Linuxでの追試

対象は x86-64-v3、Clang/LLVM 23.1.8、GMP、Python 3、GNU time、perf 7.0.14、bubblewrap、zstd。大きな入力とコンパイラの出力は外付けSSDに置いた。[全体コンパイラの準備](../whole-compiler/REPRODUCE.md)に沿って、ayu-fixed、起動オプションを合わせた src、fullpass を作成する。Juliaのプロジェクトは[固定10位の再現手順](../parallel-vm/REPRODUCE.md)に従う。Orleansは[登録情報](https://github.com/leanprover/lean-kernel-arena/blob/b4b483e5/checkers/orleans.yaml)の固定リビジョン・ビルドコマンド・実行引数を使用した。外部のチェッカーはこのディレクトリの配布物に含まれない。

## stream だけを作る場合

リポジトリ直下から実行する。[ayu-fixed と独立51件の準備](../rigid-heads/options.md#linuxでの再現)で得たビルド先のディレクトリを FIXED、独立プローブと検証記録を PROBES、REPORT とする。NEW は未使用の出力先。GMPの設定と Clang、llvm-profdata の PATH は全体コンパイラに合わせる。

```bash
bash experiments/rendezvous/build-stream.sh "$FIXED" "$NEW" "$PROBES" "$REPORT"
sh "$NEW/bin/ayu.sh" "$INPUT"
```

この手順は起動スクリプトの設定も引き継ぎ、独立51件について学習用と配布用の一致、公式Leanの記録との矛盾の有無、ayu-fixedと配布用の判定の一致を確認する。結果は `$NEW/verified.json` に保存する。ビルドにはArenaの採点対象を使わない。

## 全案の準備とビルド

以下のパスは絶対パスとする。OUT は全体コンパイラの作業場所、repo はソースリポジトリ。study は全体コンパイラのディレクトリ。PROBES、REPORT は独立51件の入力と公式Leanの記録。DELTA は追加反例2件の入力ディレクトリ。各ソースは空のディレクトリへ出力する。GMPは全体コンパイラと同じ CPPFLAGS と LDLIBS を渡す。

```bash
set -euo pipefail
test "$(uname -s)" = Linux
exp="$repo/experiments/rendezvous"
study="$repo/experiments/whole-compiler"
bench="$repo/experiments/parallel-vm"
unset AYU_BINARY SCOPECHECK_BINARY
ulimit -s 8192
export LC_ALL=C TMPDIR="$OUT"
mkdir "$OUT/rendezvous"
cd "$OUT/rendezvous"
for tag in together direct paired stream;do
  if [[ $tag == stream ]];then
    python3 "$exp/stream.py" "$OUT/src" "$tag-src"
  else
    python3 "$exp/rendezvous.py" "$OUT/src" "$tag-src" "$tag"
  fi
  python3 "$study/build_whole.py" "$PWD/$tag-src" "$tag" "$PROBES" "$REPORT" "$study/rules.ayu" >"$tag.log" 2>&1
  cmp "$OUT/fullpass/checks.json" "$tag/checks.json"
done
bash "$exp/build-orleans.sh" orleans-local
```

[Orleansのビルド](build-orleans.sh)は登録先の公開手順で使用されるコンパイラの分割アーカイブを連結してSHAを検証。Rattle標準ライブラリと登録先ソースを固定コミットから取得し、ネットワークなしの専用領域に展開して出力を生成する。外部の検査コードをayuに組み込まない。配布元のアーカイブ再生成やビルド環境の差でハッシュが変わる可能性がある。

| 対象 | SHA-256 |
|---|---|
| Rattleコンパイラのアーカイブ | `61271a2f4dd96f98f664ed7c5f99656b859fc3d1ad75fe636ee6a3796291854f` |
| Rattleソースアーカイブ | `4e5d430bc3da0ac290af65d97899923e08cb2941e95258d198666c8b752446f0` |
| Orleansソースアーカイブ | `e4ef4adf5cc83bb000f99f572451490c579172d0e4b5e3734939f2e2c38223b4` |
| Orleans実行ファイル | `192669222ffa0818b961332cece4a78ff6e30d178aef0d9c2683a4c6bfe581a9` |
| 全体変換版 fullpass | `d0d418ea244d06508fac51e30b0bb7928566db53f3205e1acb2a6b51ec6410a7` |
| together | `c6e17c32f81655676ecbc2ec89c5e7b858fcb14a8e15acfc3525d2ee65db8088` |
| direct | `395a2e6371bf89693fa9960ab321b390eaf7d3a0674739ef6dd1fc60539de52b` |
| paired | `72802d3bbbf20e127f307c42864337206e73950bf3f32a51ea444a7dcb36ebf3` |
| stream | `041580a0db0c385c9272685c61d4a4973b67cd700a56ae19e3ae82242bf0a12b` |

## 比較

論理CPU 4–7（物理4コア）のシェルで順番に実行した。外側の制限は `systemd-run --user --scope -p MemoryMax=16106127360 -p MemorySwapMax=0 chrt -i 0 ionice -c3 taskset -c 4,5,6,7`。スタック上限8 MiB。大きなファイルは事前にハッシュ照合しており、ディスク読み出しのキャッシュ状態は制御していない。

```bash
flags=$(sed -n '/^exec "\$checker"/,$p' "$OUT/src/run-arena.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
sha256sum "$INPUT" "$OUT/fullpass/ayu"
bash "$bench/julia36.sh" run "$JULIA_DIR" "$INPUT" >jl.full 2>&1
measure() {
  local bin="$PWD/$1/ayu"
  if [[ $1 == base ]];then bin="$OUT/fullpass/ayu";fi
  timeout 750 bash "$bench/bench36.sh" ayu "$bin" "$2" $flags > "$1.$3" 2>&1
}
measure base "$SHORT" short
measure base "$MIDDLE" middle
measure base "$INPUT" full
for tag in together direct paired;do
  measure "$tag" "$SHORT" short
  measure "$tag" "$MIDDLE" middle
done
for tag in together direct paired;do measure "$tag" "$INPUT" full;done
measure stream "$SHORT" short
measure stream "$MIDDLE" middle
measure stream "$INPUT" full
bash "$exp/bench-orleans.sh" orleans-local/pkg/orleans "$INPUT" >orleans.full 2>&1
```

## 判定

FIXED_SMALL と FIXED_EXTRA は [ayu-fixedでの記録](../whole-compiler/REPRODUCE.md)。後者は正例10件の名前・入力ファイルの絶対パス・固定版の終了値をタブ区切りで持つ。小規模試験と追加の正例は別の物理コアで各1プロセスに固定した。全Mathlibは性能比較の成功ログを使う。

```bash
args=()
for flag in $flags;do args+=("--checker-arg=$flag");done
for tag in together direct paired stream;do
  python3 "$repo/check_corpus.py" "$PWD/$tag/ayu" "$CORPUS" --filewise --timeout 180 "${args[@]}" >"$tag/corpus.json"
  while IFS=$'\t' read -r name file ref;do
    [[ $name == mathlib ]] && continue
    rc=0
    timeout 480s "$PWD/$tag/ayu" $flags "$file" >/dev/null 2>"$tag/${name//\//-}.err" || rc=$?
    printf '%s\t%s\t%s\n' "$name" "$ref" "$rc"
  done < "$FIXED_EXTRA" > "$tag/extra.tsv"
done
python3 "$study/delta505.py" "$DELTA" "$LEAN_CHECKER" "$OUT/src/run-arena.sh" "$OUT/base/ayu" "$OUT/fullpass/ayu" {together,direct,paired,stream}/ayu > delta.tsv
python3 "$exp/crosscheck.py" "$LEAN_CHECKER" "$OUT/src/run-arena.sh" "$OUT/fullpass/ayu" {paired,direct,together,stream}/ayu > aliases.tsv
python3 "$exp/verify_runs.py" . "$FIXED_SMALL" "$FIXED_EXTRA" > results.tsv
```

[集計](verify_runs.py)は入力ごとの終了値、計測対象の実行ファイル、全量受理、計測記録の欠損を検査する。試験を識別するハッシュと固定パスは計測用であり、チェッカーには渡さない。
