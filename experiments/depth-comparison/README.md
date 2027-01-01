# 深さ上限と先行比較の組合せ

2027/1/1。Scopecheckの実験。通常ビルドには反映していない。[読み取り実験版](../record-reader/README.md)と同じmanifest、SSSE3、GCC 15.2.0、GMP、51件の独自入力でPGOを行い、再帰上限だけを512から1,024にした。先行比較は実行時に16,384 workを指定した。学習では両方とも4,096を維持した。上限変更は半分や4分の3で切り替わる処理、保存できる代入結果の条件にも影響する。

## 検査と外部比較

**全Mathlibの検査込みのCallgrind Irは1,056,088,094,752 → 957,869,481,336（9.30%減）。** 比較対象は旧読み取り・深さ512・先行比較4,096のmanifest。今回の3変更を合わせた差で、深さだけの効果には分解できない。新しい読み取り・深さ1,024・先行比較16,384を実験用の比較基準とする。射影試作は含まない。

対象はLean 4.38.0-rc1、lean4export 3.2.0、Mathlib `59eeb892afd065d2c2235b764388c2ea2f47e00b`、SHA-256 `69b9d2463f562f5aef126a74b64629fe55922370edccbbf00540c9c25a46c290`。118,667,316行・820,355宣言を受理。実行ファイルのSHA-256は `d0fe31b05c6ff10d7110f834f7ddb88a74ec5657a6413fcdccd3e8c9cb62c442`。再ビルドでも一致した。

通常の全件実行はuser 236.37秒、sys 3.17秒、経過239.56秒、最大RSS 3,927,348 KiB。深さ512・先行比較16,384のCPU 237.66秒、経過237.67秒、最大RSS 3,918,820 KiBに対して時間短縮は確認できない。各1回、Linuxの単一論理CPU、アイドル優先、メモリ上限15 GiB、スワップなし、スタック8 MiB。他コアの計測と並行。

読み取りから検査終了までのCallgrind 3.26.0 Ir。[固定6位doppio](../record-reader/README.md#検査込みの比較)は同じLinuxホストの別計測。バイナリの実装は参照していない。

| 入力 | 512・16,384 | 1,024・16,384 | 増減 | 6位doppio | 新構成 / doppio |
|---|---:|---:|---:|---:|---:|
| 先頭461,789行 | 1,758,006,760 | 1,754,381,179 | −0.21% | 333,652,447 | 5.26倍 |
| 20代表1 | 4,091,207,486 | 4,078,684,729 | −0.31% | 235,539,901 | 17.32倍 |
| 24定理の依存閉包 | 45,317,294,145 | 43,631,859,838 | −3.72% | 5,675,260,798 | 7.69倍 |
| Mathlib全体 | 未測定 | 957,869,481,336 | — | 99,095,738,329 | 9.67倍 |

### 全体の内訳

2027/1/1、Linux CPU 8でCallgrind 3.26.0を実行した。終了値0。経過3,679.07秒、最大RSS 4,465,116 KiBは計測器込み。通常実行と時間以外の終了統計が一致した。Valgrindはメモリ確保時に `brk segment overflow` を報告したが、最終行まで処理し、終了時のCollectedとプロファイルのtotals、自己Irの総和も一致した。全体プロファイル `whole.cg` のSHA-256は `36af5a4477fdcd801cb8c0694a8ef27413bb0fa47d1cfb1b335fb8508ec1373a`。

| 重ならない処理範囲 | manifestのIr | 新構成のIr |
|---|---:|---:|
| Kernel::check | 995,536,096,731 | 910,543,636,999 |
| Export::inductive | 3,282,525,238 | 3,280,397,859 |
| Export::quotient | 56,763 | 56,763 |
| 読み取りや項登録など上記以外 | 57,269,416,020 | 44,045,389,715 |

削減した98,218,613,416 Irの86.53%はKernel::check内だった。上記以外の部分は読み取り専用の測定と範囲が異なる。新構成でもこの部分だけで[固定した公式首位](../../README.md#上位実装との比較)の全体33,442,591,389命令を数値上超えている。公式値はハードウェア命令数で、Callgrind Irとの比は参考値に限る。同方式のdoppioに並ぶには、他の費用が変わらなければKernel::checkに使えるのは51,769,893,992 Ir。新構成の自己Ir上位はopen_batch_uncachedの再帰側16.49%、planned_open 11.08%、whnf_uncachedの再帰側8.33%だった。

小規模493件は正例246受理・12保留、反例166拒否・69保留。誤受理・誤拒否・エラー・時間切れ各0件（1件180秒）。512・16,384から変わったのは `good/perf/args-before-unfold` と `good/perf/shared-subterm` の保留から受理のみ。採点対象503件の結果は[全件集計](#採点対象503件)を参照。

独自51件は26受理・7拒否・18保留、証明引数の対照24件は10受理・3拒否・11保留で、深さ1,024で先行比較4,096と16,384の判定が一致。確定した判定は固定Leanの記録に一致。リテラルの矛盾10件をArenaの期待どおり拒否し、修正対照21件を固定Leanと共に受理した。

## 8 MiBでの境界

[直接呼び出し試験](stack_probe.cpp)はLinux x86-64、GCC -O3、PGOなし、診断用に最大深さと処理名を記録した。ページ保護した両端の間に8 MiBのスレッドスタックを確保し、既知の値を詰め、終了後に下端から連続して変化のない範囲を測定した。これは観測した書き込み位置に基づく近似であり、全入力の最悪値やPGO版の保証ではない。

| 入口 | 入力 | 成功時の最大深さ | 上限の発動 | 最大使用推定（バイト） |
|---|---|---:|---:|---:|
| infer | 命題から命題への関数の右入れ子 | 1,022 | 1,024 | 188,520 |
| whnf | 中立な局所関数の左適用列 | 1,023 | 1,024 | 318,680 |
| compare | 同形・別IDのΠ列 | 1,023 | 1,024 | 383,688 |

上限で必ず `Decline("kernel recursion depth limit")` を観測。各入口で1,500段の入力も試した。[12件の全記録](stack.tsv)。パーサや宣言単位の再試行はこの試験に含まれない。

## 本体検査のwork

[型照合の集計](../conversion-cost/README.md)を使い、同じ固定Mathlib内で計測した。宣言本体の成功試行812,809件を含む。読み取りや帰納型検査は含めない。

| 深さ・先行比較 | 成功試行work | 失敗試行work | 合計 |
|---|---:|---:|---:|
| 512・4,096 | 6,921,428,725 | 715,877,280 | 7,637,306,005 |
| 512・16,384 | 6,693,603,285 | 719,224,936 | 7,412,828,221 |
| 1,024・16,384 | 6,693,482,490 | 545,387,072 | 7,238,869,562 |

16,384に固定して深さを変更すると総workは2.35%減った。失敗試行が3,389件から1,920件になり、削減量の99.93%を占めた。成功試行のworkは0.0018%減。新構成の診断版と通常版で処理時間以外の終了統計が一致した。

## 簡約して成功した比較

元の深さ512・先行比較4,096で[948件の上位10件](origin.tsv)を調べた。全比較のcost行は既存の診断と一致した。上位10件は46,560 / 250,653 work（18.58%）。δ展開495回、射影266回、ιの課金は0回。一時項は13,400個中3,369個（25.14%）が参照された。上位4件が同じ定理のTrueとTop.topの比較で、Bのworkの9.55%を占めた。これらはOrderTop.toTopなどの射影の連鎖を含む。1,024・4,096で得た947件の別の実行はこの対照から除外した。

[同じ24定理](../universe-store/middle/sample.json)を全体の中で観測し、簡約した失敗枝を記録せず成功した比較（B）をwork順に集計した。[新構成の上位10件](top.tsv)は969件・406,997 workのうち95,693 work（23.51%）。両辺がEqの5件だけでも、和の展開、整数計算、関数の合成などが混在する。

- ιの課金がない6件は58,120 work。新規代入項12,388個中4,273個（34.49%）が検査処理から参照された。
- ιの課金がある4件は37,573 work。同じ比は6,182個中4,024個（65.09%）。
- 新構成の全Mathlibの成功試行ではBが8,211,988件、2,516,480,688 work（比較内68.576%）。上位10件は24定理内の標本であり、全体の上位10件ではない。

[診断](instrument_shapes.py)は比較の開始から終了までに代入・リフト・宇宙具体化で新規に作った一時項を追跡する。元の項に当たった場合、宣言をまたぐ保存領域、ID比較だけに使った場合は含まない。既存のInspect区間（頭部簡約、比較、推論など）で、同じ試行の終了までに配列を参照した個数を数える。読まれなかった項にも別の代入への入力や共有の役割がある。省ける費用の測定とは異なる。betaとiotaはstepの課金数で、iotaには引数の走査も含む。projectionは成功した射影、deltaはdelta_eventの回数。名前は終了後に[集計側](report_shapes.py)で解決する。

## Linuxでの再現

[readerの作成](../record-reader/README.md#linuxでの再現)に用いたGMP用CPPFLAGSとLDLIBSを使う。入力と出力ディレクトリには絶対パスを渡す。生成する診断用ソースと実行ファイルは別のディレクトリに置く。

```bash
set -euo pipefail
REPO=$PWD
study=$PWD/experiments/depth-comparison
sample=$PWD/experiments/universe-store/middle/sample.json
work=$(mktemp -d)
bash "$study/build.sh" "$READER_DIR" "$work/deep" "$PROBES" "$REPORT"
bash "$study/stack.sh" "$work/deep" "$work/stack"
bash "$study/shapes.sh" "$READER_DIR" "$work/old" "$IN" "$sample" 4096
bash "$study/shapes.sh" "$work/deep" "$work/new" "$IN" "$sample" 16384
cd "$work/deep"
ulimit -s 8192
flags=$(sed -n '/^exec "\$checker"/,$p' deep.sh | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
./deep $flags --stats "$IN"
args=()
for flag in $flags; do args+=("--checker-arg=$flag"); done
python3 "$REPO/check_corpus.py" ./deep "$CORPUS" --filewise --timeout 180 "${args[@]}" >corpus.json
valgrind --tool=callgrind --callgrind-out-file=whole.cg ./deep $flags --stats "$IN" 2>whole.log
grep '^lines=' whole.log
grep '^totals:' whole.cg
python3 "$study/whole_ir.py" whole.cg
```

上のREPOはチェックアウトの絶対パス。実測時の引数順は異なる。ログはLinuxの `profile/depth-twentynine/` に保存した。

## 射影をたどり、必要なフィールドだけに代入する試作

[射影の診断](field_profile.py)では、最も外側の `Kernel::project` の実行区間だけを計上した。全体で14,891,721回、1,815,897,635 work。[集計表](fields.tsv)の46.018%は、射影される項の頭を定義として調べ、その定義の先頭のλを除くと束縛変数の射影が現れる場合。25.050%はλの後で別の定義を呼ぶ場合。内部の簡約や引数の検査、失敗、上限での中断を含む。最も外側の比較や本体検査と費用が重なるため加算はできない。

[試作](select_path.hpp)は、検査済みの定義の本体が引数の射影であれば、その引数を選んで必要なフィールド番号を積む。最後の定義に現れる構築子の名前と引数の個数を層ごとに照合し、指定された部分木だけに宇宙と引数を代入する。構築子の照合ができない場合は従来の簡約へ戻る。先行比較の打ち切り中や遅延検査中は使わない。定理名・行番号・入力のハッシュは判定に使わない。

| 入力 | 深さ1,024のIr | 射影試作のIr | 差 | 射影試作 / 同一方式の6位 |
|---|---:|---:|---:|---:|
| 先頭461,789行 | 1,754,381,179 | 1,753,922,048 | −0.026% | 5.26倍 |
| 20代表1 | 4,078,684,729 | 4,078,709,669 | ＋0.001% | 17.32倍 |
| 24定理の依存閉包 | 43,631,859,838 | 43,253,898,806 | −0.866% | 7.62倍 |

**射影試作は標準設定に採用しない。** 依存閉包で55,108回適用したが、3入力の効果は1%未満。試作の全体Irは未測定。全Mathlibの通常実行では1,330,553回適用、820,355宣言を受理。user 217.44秒、sys 3.03秒、経過220.48秒、最大RSS 3,923,704 KiB。実行時間は他コアの負荷が異なる各1回で、命令数の代用にはできない。実行ファイルのSHA-256は `8b9880ab6787f7d52282f17acfd90ffee2e9251223a26bdc7b36f88850d915be`。小規模493件の判定差0。独自51件と証明引数の24件の内訳も維持。

[専用のLean定義](PathExamples.lean)を固定Leanで輸出し、[フィールド番号の全組合せ](verify_paths.py)を作った。2段と3段の入れ子、異なる宇宙、局所変数を含む。固定Leanが受理した16件を両版が受理、拒否した16件は両版とも8拒否・8保留。診断版で32件すべてが試作の経路に入った。通常版では終了時の集計は受理時だけ出力される。

```bash
bash "$study/fields.sh" "$work/deep" "$work/fields" "$PROBES" "$REPORT" "$LEAN_BIN" "$IN"
```

`LEAN_BIN` はLean 4.38.0-rc1のlean、leanexport、leancheckerを含むディレクトリ。上の計測方法で `./deep` を `"$work/fields/path/path"` に置き換え、同じ実行時引数を用いる。再現スクリプトは先頭461,789行で動作確認し、実行ファイルのハッシュと32件の結果が一致した。

同じ診断スクリプトで、全Mathlibの本体検査の総workは7,238,869,562から7,208,186,333へ0.42%減った。固定24定理のBは406,997から401,693 workへ1.30%減った。射影呼び出しの中で消費されるworkの多くは、この試作で省けない。診断版でも全体を受理し、時間以外の終了統計が射影試作の通常版と一致した。

```bash
bash "$study/shapes.sh" "$work/fields/path" "$work/field-trace" "$IN" "$sample" 16384
```

## 採点対象503件

2027/1/1。上記の深さ1,024の実行ファイルと同じSHA-256、同じ実行時オプションで[公式の採点対象](https://github.com/leanprover/lean-kernel-arena/tree/cb9adefe39a8b3a42d32e19212dfa4da45fa6ea8/tests)をローカルで全件実行した。独立した各実行の終了値を集計し、入力のサイズとSHA-256を固定した公式結果JSONに照合した。判定自由の12件は除外。公式実行環境での提出結果とは区別する。

| 入力 | 正例受理 | 反例拒否 | 正例保留 | 反例保留 |
|---|---:|---:|---:|---:|
| 小規模493件 | 246 | 166 | 12 | 69 |
| その他10件 | 7 | 0 | 3 | 0 |
| 合計503件 | 253 | 166 | 15 | 69 |

[判定表](matrix.tsv)は全503件の期待判定、実際の判定、公式行数、入力SHA-256を含む。期待判定と一致したのは419件。誤受理、誤拒否、時間切れ、実行エラー、未実行は各0件。保留84件は正判定に数えない。小規模セット外で受理した7件はInit、Std、Mathlib、Cedar、CSLib、perf/grind-ring-5、perf/unit-like-eta-fail。残り3件はすべてkernel work limitで終了値2。

| 入力 | 停止行 | 種類 | 最初に止まった宣言 |
|---|---:|---|---|
| ConLeche | 3,798,263 | 定理 | `ConLeche.Frontend.scanBinderInfo_agrees` |
| Reachability | 338,706 | 定理 | `Bench.Arena.path_reachable._proof_1` |
| Navier–Stokes/Euler | 20,448,841 | 帰納型 | `EulerMeanVariationalInverse.StrongMeanEvolution` |

Navier–Stokes/Eulerは `f9e8bc5b38b6e212696e8a30e3e91517af887bbd`、Lean 4.34.0-rc2、lean4export 3.1.0（`cd26dd8cde59abdaac66874e05bbfd4131d8452b`）。Linuxの専用ディレクトリで既存の中間生成物を利用して `lake build NavierStokes.Arena` を完了した。公式の4宣言から依存閉包を生成し、28,569,038行、1,559,685,706バイト、SHA-256 `632943fca6795d48bc13e703aabfaef39931f9445f1275d2150a44f4de7b55e6` の一致を確認して検査に渡した。検査はuser 28.78秒、sys 0.68秒、経過29.47秒、最大RSS 1,038,140 KiB。保留までの時間であり、完走時間には使えない。

```bash
lake env "$LEAN4EXPORT" NavierStokes.Arena -- \
  NavierStokes.Comparator.navier_stokes_breakdown_R3 \
  NavierStokes.Comparator.navier_stokes_breakdown_periodic \
  Euler.euler_breakdown_R3 Euler.exists_compact_smooth_euler_singularity > navier.ndjson
sha256sum navier.ndjson
```

[集計スクリプト](score.py)は検査器の外で実行する。Python 3.11以降。引数は固定した公式結果JSON、493件の入力ディレクトリ、上記のfilewise出力、残る10件の結果TSV。結果TSVはヘッダなし、各行が公式テスト名・入力ファイルのパス・終了値のタブ区切り。検査中は判定表も期待ハッシュも参照しない。

```bash
python3 "$study/score.py" "$RESULTS_JSON" "$CORPUS" corpus.json extra.tsv > matrix.tsv
```
