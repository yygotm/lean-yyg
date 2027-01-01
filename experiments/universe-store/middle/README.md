# 中規模の定理で測る型推論と再試行

2027/1/1。固定Mathlibの全体、抽出した定理24件の依存閉包、24件の宣言本体だけの3通りで測る。入力の一部を採る処理と計測用のID判定は診断専用。チェッカーの受理・拒否には使わない。実験は [manifest](../README.md) の上で行い、標準ビルドの設定は変えない。

## 標本の固定

査読者の別実装v13で記録した全体実行のログを使った。これはPGOなしの1回の計測で、宣言本体の検査に成功した試行と失敗した試行のCPU時間を宣言ごとに合算した。定理だけに絞ると次の分布になった。

| 宣言本体の時間帯 | 母集団の定理数 | 合計CPU秒 | 抽出件数 |
|---|---:|---:|---:|
| 0.1 ms以上1 ms未満 | 196,515 | 59.588 | 12 |
| 1 ms以上10 ms未満 | 26,982 | 59.435 | 12 |

各帯の合計時間に比例して24件を配分し、帯の中では元の名前番号を固定の文字列とともにSHA-256に通し、値の小さい順に重複なしで選んだ。候補構成の成績は選定に用いていない。別の測定では時間帯の境界が動くため、再測定には [固定した24件](sample.json) を使う。24件には非公開修飾の付いたMathlibの内部定理も含まれる。これは2帯からの小標本で、全体の実行時間の推定には使わない。

- 全体のSHA-256は `69b9d2463f562f5aef126a74b64629fe55922370edccbbf00540c9c25a46c290`。Lean 4.38.0-rc1、lean4export 3.2.0、Mathlib `59eeb892afd065d2c2235b764388c2ea2f47e00b`。
- 24件を一緒に再エクスポートした依存閉包は7,589,002行、54,893宣言、407,998,763バイト、SHA-256 `b97e1af435eaf87bbf262977c7da31f34a1a6399ac76997f196fb800430ce23d`。24件が重複なく含まれることと固定Leanの `leanchecker --from-export` の受理を確認した。

## 全体実行での訪問回数

[診断用の差分](visits.patch)を加えたmanifestで全118,667,316行・820,355宣言を受理した。時間を除く終了統計は元のmanifestと一致。24定理はすべて最初の1回で検査が完了した。[生の24行](sample.visits)を [集計スクリプト](summarize_visits.py) で読める。

宣言ごとに型と値を根として参照する異なる式IDを数えた。構文の子だけをたどり、定数が指す他の宣言の中身は追わない。異なる宣言間で共有されるIDは各宣言で1回ずつ数える。下表は呼び出し総数をこの項数で割った値。

| 対象 | 項数 | infer | infer_uncached | check_type | whnf | compare | 単項・一括代入のstep |
|---|---:|---:|---:|---:|---:|---:|---:|
| 0.1〜1 ms | 6,835 | 0.932 | 0.740 | 0.687 | 1.648 | 1.058 | 5.326 |
| 1〜10 ms | 26,961 | 1.144 | 0.717 | 0.968 | 1.816 | 1.556 | 9.624 |
| 全24件 | 33,796 | 1.101 | 0.722 | 0.911 | 1.782 | 1.455 | 8.755 |

`infer` は37,204回、`infer_uncached` は24,404回。各定理で `infer` が入力項数の2倍に達したものは0件。対象となったIDの種類数は宣言ごとの合計で11,607。全37,204回のうち、引数の項IDが入力領域にある呼び出しは7,980回。元の項以外の中間項も推論し、逆に適用列では途中の項を1つずつ推論しないため、「各入力項を一度だけ処理した」という意味ではない。同じ項を別の環境で再推論した割合もこの集計では特定できない。

`check_type` は30,791回、`whnf` は60,232回、`compare` は49,174回。代入は `Work::Open` と `Work::BatchSubstitute` を指定した `step` の呼び出し計295,881回。命令列の一括課金やキャッシュで省略された訪問は含めない。これらはIrやCPUの比率ではない。

## 小予算で再試行を一巡する対照実験

[short_pass.patch](short_pass.patch) は、最初の優先方式がwork上限に達した宣言で1回だけ発動する。優先経路と通常経路を通し、各試行の上限を5万または25万に絞る。元の判定理由やフラグにより到達しない方式もある。すべての設定の直積を列挙する処理はない。各試行は新しい宣言世代から始める。早期に受理できなければ、設定と予算を戻して従来の順番で再検査する。保留・拒否だけでは試行全体の結果を決めない。

同一の固定PGOバイナリで予算だけを変えた。全構成でMathlibの820,355宣言を受理した。比較対象は `check_body` の実行で消費した予算の合計。宣言対象外の読み込みなどは含めない。

| 上限 | 発動宣言 | 一巡で受理 | 一巡の試行数 | 一巡で消費したwork | 失敗work | 総work | 基準比 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 無効 | 0 | 0 | 0 | 0 | 715,877,280 | 7,637,306,005 | 基準 |
| 50,000 | 15 | 9 | 360 | 17,582,639 | 726,673,940 | 7,648,158,085 | +0.142% |
| 250,000 | 15 | 9 | 360 | 87,782,639 | 806,955,813 | 7,726,474,160 | +1.168% |

再試行全般と、最初にwork上限に達した宣言は別の母集団。査読者のv13の再試行371件をこの発動件数の分母にはしない。40代表1で両上限とも3宣言に対し162試行を追加し、早期受理は0件。全体でも追加費用が大きく、試行順序の変更は採用しない。5万・25万の全MathlibのIrは未測定。

両上限とも小規模493件はmanifestのファイルごとの判定と一致。正例244受理・14保留、反例166拒否・69保留。誤判定、エラー、時間切れはそれぞれ0件。独自51件、オプションの矛盾20件、リテラルの反例10件と対照21件、証明引数96判定、宇宙引数10判定も確認した。493件以外の全公式テストの網羅はしていない。

## 依存閉包と、24定理の本体だけの比較

入力と検査方式を固定し、Linux上で1実行あたり1論理CPU・メモリ15 GiB・スワップなし、アイドル優先度で測定。並行実行や同一コアでの競合があり、診断用の2プロセスは途中で空きコアに移した。CPU秒・壁時計の差は採否に使わない。外部実装は[公式指定の実行ファイルを隔離した比較](../README.md#再現方法)で、内部には計測処理を加えていない。

| 実装 | 依存閉包のIr | manifest比 | 6位doppio比 |
|---|---:|---:|---:|
| doppio | 5,675,260,798 | — | 1.00 |
| manifest | 47,302,737,541 | 基準 | 8.33 |
| head（環境付き簡約） | 47,458,422,498 | +0.329% | 8.36 |
| joint（推論と変換の統合） | 48,442,558,796 | +2.410% | 8.54 |

この入力では小予算の一巡はどちらの設定でも0回だった。依存閉包のIrは試行計数を追加した同一バイナリで無効時47,314,534,311、5万設定47,314,534,346、25万設定47,314,534,391。再試行の効果はこの閉包だけでは評価できない。

### 選んだ24件だけの測定

計測対象を宣言本体に限定した別ビルド。依存先も通常どおり検査し、24件の検査中だけCallgrindを集計する。全版とも対象の名前番号が24個すべて一致し、依存閉包全体を受理した。一部にValgrindの `brk segment overflow` 警告が出たが、各版で `Collected` と `totals` が一致し、計測範囲の切り替えを入れていない同版の時間を除く終了統計と一致した。

| 実装 | 24件の本体のIr | 1件平均 | manifest比 |
|---|---:|---:|---:|
| manifest | 135,765,474 | 5,656,895 | 基準 |
| head | 135,645,123 | 5,651,880 | −0.089% |
| joint | 139,865,467 | 5,827,728 | +3.020% |

manifestの24件分は依存閉包全体の約0.29%に相当する。診断を追加した別ビルドなので比率は目安。doppioは実行ファイルの外側から測定したため、この区間単独の比較はできない。この平均を全820,355宣言の平均や公式ランキングの全体値とは直接比較しない。

| 関数の自己Ir | manifest | head | joint |
|---|---:|---:|---:|
| `open_batch_uncached` | 34,052,688 | 33,678,309 | 31,974,228 |
| `instantiate_uncached` | 16,149,237 | 16,140,147 | 16,118,823 |
| `planned_open` | 13,281,042 | 5,493,817 | 11,079,655 |
| `whnf_uncached` | 14,718,735 | 13,926,007 | 14,603,170 |
| `check_view` | — | — | 4,355,833 |
| `view_equal` | — | — | 6,807,822 |

`callgrind_annotate --auto=no --threshold=100` の同名項目を合算した。関数のインライン化も変わるため、部分値の減少だけでは採否を決めない。manifestの上3関数が計46.76%を占める。jointでは上3関数の費用が減ったものの、追加の照合2関数だけで11,163,655 Irを使った。headの減少は本体だけで0.089%にとどまり、依存閉包では増えた。どちらも見送り、manifestを基準に残す。

## Linuxでの再現

GMPの設定、独自51件の `PROBES` と `REPORT` は[上の実験](../README.md)と同じものを使う。以下の `MATH` は固定の全体NDJSON、`MATHLIB` は固定リビジョンのMathlibソース、`LEAN_BIN` は固定版の実行ファイルのディレクトリ。作業ディレクトリは空き容量のある場所に新しく作成する。

```bash
set -euo pipefail
study=$PWD/experiments/universe-store/middle
work=$(mktemp -d)
export PATH="$LEAN_BIN:$PATH" LEAN_NUM_THREADS=1
mapfile -t names < <(python3 -c 'import json,sys;print(*[x["name"] for x in json.load(open(sys.argv[1]))],sep="\n")' "$study/sample.json")
test "${#names[@]}" = 24
(cd "$MATHLIB" && lake env leanexport Mathlib -- "${names[@]}") > "$work/middle.ndjson"
sha256sum "$work/middle.ndjson"
leanchecker --from-export "$work/middle.ndjson"
python3 "$study/select_middle.py" ids "$study/sample.json" "$work/middle.ndjson" > "$work/middle.ids"
python3 "$study/select_middle.py" ids "$study/sample.json" "$MATH" > "$work/full.ids"
python3 "$study/summarize_visits.py" "$study/sample.json" "$study/sample.visits"
```

元の査読ログは同梱しない。ログを手元に持つ場合は `python3 select_middle.py select TRACE FULL_NDJSON` で選定をやり直せる。同じログと全体入力で `sample.json` のバイト一致を確認した。ログの対象行は `@ 名前番号 種類 成功フラグ CPUナノ秒 work`。種類2が定理。帯は宣言ごとの試行時間の和で決める。

```bash
bash "$study/build.sh" visits "$work/visits" "$PROBES" "$REPORT"
bash "$study/build.sh" short_pass "$work/pass" "$PROBES" "$REPORT"
SCOPECHECK_VISIT_IDS="$work/full.ids" SCOPECHECK_BINARY="$work/visits/checker" \
    sh "$work/visits/run-arena.sh" "$MATH" 2>"$work/visits.log"
python3 "$study/summarize_visits.py" "$study/sample.json" "$work/visits.log"
for budget in 0 50000 250000; do
    SCOPECHECK_SHORT_PASS=$budget SCOPECHECK_BINARY="$work/pass/checker" \
        sh "$work/pass/run-arena.sh" "$MATH" 2>"$work/pass-$budget.log"
    grep '^pass ' "$work/pass-$budget.log"
done
```

24件の本体だけを集計する版にはValgrindの開発ヘッダーが必要。必要に応じて `CPPFLAGS` でインクルード先を指定する。計測をオフにして起動し、選んだ宣言の `verify_declaration_body` でオンにし、戻るときにオフにする。手元で実測したのはスクリプトの最終コマンドに相当する引数を付けてバイナリを直接起動した値。代表入力全体のIrは、この計測用の切り替えを入れていない各版で測る。

```bash
for tag in manifest head joint; do
    dir=$work/region-$tag
    bash "$study/build.sh" "region-$tag" "$dir" "$PROBES" "$REPORT"
    opts=$(sed -n '/^exec "\$checker"/,$p' "$dir/run-arena.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
    SCOPECHECK_SAMPLE_IDS="$work/middle.ids" valgrind --tool=callgrind --collect-atstart=no \
        --callgrind-out-file="$dir/region.cg" "$dir/checker" $opts --bounded-spine-search --stats \
        "$work/middle.ndjson" 2>"$dir/region.log"
    test "$(grep -c '^sample ' "$dir/region.log")" = 24
    grep '^totals:' "$dir/region.cg"
done
```

採用設定や正否は宣言名、入力のハッシュ、標本のIDに依存しない。測定用のヘッダーは比較専用コピーだけに適用した。ログは `profile/middle-twentyfive/` に保存した。

公開リポジトリ `2b8bede` のコピーにこの実験用ディレクトリを加え、`visits`、`short_pass`、`region-head` についてこの手順で再ビルドした。3本とも測定バイナリとバイト単位で一致した。小予算実験の実行ファイルのSHA-256は `08c7aa2a23b8534e19d99c7afd8004cde0809f9843951d85760f48c781571ac4`。
