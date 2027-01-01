# 代入命令列を使わずに式を開く費用

2027/1/1。3案とも採用を見送った。小予算の再試行は[中規模定理の実験](../middle/README.md)で終了し、ここでは再帰上限を512のまま固定した。標準構成と全体を受理した実験基準版manifestに変更はない。

## 比較範囲

基準版の `planned_open` が命令列の実行を選ばず、通常の木の走査に入ったときだけ、入口から戻るまでを [Callgrindの切り替え](walk.patch) で計測した。初回や命令列の対象外の式などを含む。呼び出し元の処理、命令列の生成と実行、単項代入の入口、検査全体の費用は対象外。回数はルートからの走査開始回数で、再帰的な部分式の呼び出し数ではない。例外で抜ける場合もデストラクタで収集を終了する。

- 461 は固定Mathlibの先頭461,789行、5,688宣言。SHA-256 `863143e506fe8b1c1ddca997fb28daac008b808dff2ac90a867cd3628ec5c2c8`。
- 20 は20–30百万行の代表1の依存閉包、317,246行、3,202宣言。SHA-256 `39858c8e83bb61912b603bcacbc0b03124a72e97c76ae496ae7635c685123b51`。

| 入力 | 方式 | 走査回数 | 区間Ir | Ir/回 | 区間の基準比 |
|---|---|---:|---:|---:|---:|
| 461 | baseline | 377,555 | 333,504,561 | 883.33 | — |
| 461 | chain | 377,555 | 345,042,676 | 913.89 | +3.460% |
| 461 | capped | 377,555 | 334,464,191 | 885.87 | +0.288% |
| 461 | demand | 377,555 | 366,698,950 | 971.25 | +9.953% |
| 20 | baseline | 517,431 | 559,661,809 | 1,081.62 | — |
| 20 | chain | 517,431 | 591,452,479 | 1,143.06 | +5.680% |
| 20 | capped | 517,431 | 567,738,779 | 1,097.23 | +1.443% |
| 20 | demand | 517,431 | 594,937,936 | 1,149.79 | +6.303% |

Ubuntu、GCC 15.2.0、独自51件のPGO、Callgrind 3.26.0、単一論理CPU、15 GiB枠、スワップなし。各1回。全8実行で受理し、Collectedとtotalsが一致。PGOの配置やインライン化も変わるため、小差の符号の再現性は未確認。区間の短縮を確認できなかったので、3案の全Mathlibと493件の追加計測は実施していない。

## 変更点と判定

- [chain](stream.patch) は適用の左側の連続を最大8段まとめる。GCCでの右引数優先の順序を保ち、メモ化開始や深い式に対する反復処理の境界で通常走査に戻る。
- [capped](prefix.patch) は必要な引数がすべて閉じていることを入口で確認する。メモ化前の内部節を最大64個、子が最大3個の木として扱うと、葉を含めて訪問は最大193回。深さと燃料に余裕がある場合に限り、この範囲では各節の燃料を減らし、上限判定を入口に集約する。64個の枠が尽きた後は、戻り先の別の枝も通常走査を使う。
- [demand](demand.patch) は引数列の事前走査を省き、束縛変数を参照した時点で引数を取り出し、必要ならリフトする。各節で元の上限判定を行うので、cappedから入口の検査だけを除いた対照にはならない。

各ビルドで学習用51入力の判定が一致した。計測2入力では時間と枝刈り回数以外の記録した終了統計が一致した。cappedは閉じた引数でのリフト要否の再確認を省くので、枝刈りのカウンタが減る。cappedとdemandはさらに [境界試験](prefix_check.cpp) 6,912通りずつで、既存の直接走査と結果ID、停止の種類、残燃料、メモ化までの残数、生成式列を照合した。両者とも[差分実行試験](../plan_probe.cpp)も通過。

## 6位doppioとの距離

[同じ2入力の別ビルドで測った読み取りから検査終了までのIr](../README.md#代表6入力の命令参照数) は、461でmanifest 1,812,839,276、doppio 333,652,447（5.43倍）。20でmanifest 4,157,260,491、doppio 235,539,901（17.65倍）。20の基準版の走査だけでdoppio全体の約2.38倍になる。計測用の切り替えによる差を無視し、この走査費用だけを全額差し引いても約15.27倍残る計算である。仮定に基づく規模の比較で、改良版の実測速度でも公式スコアでもない。

## 再現

[既存のPGO手順](../README.md#再現方法)と同じGMP、PROBES、REPORTを使う。Valgrindのヘッダーが必要。入力パスを F461 と F20 に設定する。以下のオプションの並びは run-arena.sh に合わせており、計測では同じ設定を別の順で渡した。

```bash
set -euo pipefail
study=$PWD/experiments/universe-store/stream
work=$(mktemp -d)
for mode in baseline chain capped demand; do
    dir=$work/$mode
    bash "$study/prepare.sh" "$mode" "$dir"
    (cd "$dir" && python3 build_pgo.py --arena --probes "$PROBES" "$REPORT" --output "$dir/checker")
    flags=$(sed -n '/^exec "\$checker"/,$p' "$dir/run-arena.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
    for input in 461 20; do
        file=F$input
        stem=$work/$mode-$input
        valgrind --tool=callgrind --collect-atstart=no --callgrind-out-file="$stem.cg" \
            "$dir/checker" $flags --bounded-spine-search --stats "${!file}" >"$stem.log" 2>&1
    done
done
python3 "$study/report_walk.py" "$work"
for mode in capped demand; do
    WALK_ONLY=0 bash "$study/prepare.sh" "$mode" "$work/test-$mode"
    (
        cd "$work/test-$mode"
        g++ -std=c++20 -O2 prefix_check.cpp -o prefix_check
        ./prefix_check
        g++ -std=c++20 -O2 -DSCOPECHECK_TEST_PREFIX -DSCOPECHECK_TEST_INCREMENTAL plan_probe.cpp -o plan-check
        ./plan-check
    )
done
```

公開リポジトリのコピーにこの実験ディレクトリを加え、[prepare.sh](prepare.sh) で再生成した4構成の kernel.hpp、inductive.hpp、main.cpp と、単体試験2構成の kernel.hpp は測定用ソースとバイト単位で一致した。ログとプロファイルはLinuxの `profile/stream-twentysix/` に保存した。
