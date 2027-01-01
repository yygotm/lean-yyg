# 選択する分岐だけを具体化する実験

2027/1/1、[frames](README.md)からの追加試作。新しい標準ビルドにはしていない。

## どの処理が繰り返されるか

[limits.py](limits.py) と [repeated.py](repeated.py) で宣言の試行ごとに表を初期化し、最後に2,400万workを使い切った試行を比較した。[名前の解決](boundary.py)は実行後に行う。式のIDはその試行の間だけ有効。以下のstepは各処理で実際にstepを呼んだ回数で、命令列やキャッシュから引いた予算は含めない。

| 停止宣言 | 一括代入 | 単項代入 | WHNF | β | ι |
|---|---:|---:|---:|---:|---:|
| Bench.Arena.path_reachable._proof_1 | 15,561,266 | 690,126 | 1,730,262 | 2,649,853 | 2,726,277 |
| ConLeche.Frontend.scanBinderInfo_agrees | 11,512,021 | 3,944,074 | 2,768,859 | 2,709,030 | 1,890,580 |

全引数が揃ったリカーサで主引数を弱頭正規化した直後に、打ち切りと中断がなかった呼び出しを計数した。関数IDには主引数の前に適用したパラメータ、動機、分岐などが含まれる。表は診断専用で、検査結果には使わない。

| 入力とリカーサ | 呼び出し | 正規化後の主引数IDの種類 | 関数と元の主引数の組 | 関数と正規化後の主引数の組 |
|---|---:|---:|---:|---:|
| Reachability List.rec | 139,032 | 6,429 | 139,003 | 137,513 |
| Reachability Bool.rec | 70,339 | 2 | 70,339 | 65,395 |
| ConLeche List.rec | 31,612 | 166 | 31,612 | 31,612 |
| ConLeche Bool.rec | 106,526 | 2 | 106,452 | 106,311 |
| ConLeche Nat.rec | 22,062 | 203 | 22,041 | 7,851 |

同じリストでも分岐が違う場合が大半を占める。主引数だけでは結果を再利用できない。ConLecheのNat.recは正規化後の組が重なるが、この集計は透過モードや局所的な探索の状態を区別しないので、再利用できる件数の上限になる。

## [selector.py](selector.py) の条件

帰納型の検査で既存の再構成済み規則から分岐の位置と再帰フィールドを記録する。添字なし、同じ型への直接再帰、元の帰納型に対する規則に限定する。ラムダ列への適用の本体が全引数を与えたリカーサで、主引数が代入する変数の一つなら、その引数を簡約する。コンストラクタとフィールド数が検証済みの規則に合い、該当分岐が外側の変数を元の順のフィールドに適用するだけで、再帰結果を参照しない場合に短縮できる。再帰結果のない場合は分岐が変数そのものでもよい。条件が成立しなければ既存の一括代入に戻す。検査する宣言名や入力ファイルのハッシュによる分岐は使わない。

## 検証結果

- 採点対象503件で [framesの判定表](frames-matrix.tsv) と全バイトが一致した。正例258受理・10保留、反例166拒否・69保留。誤判定、未実行、時間切れ、エラーは各0件。ConLecheとReachabilityの停止行は変わらなかった。
- Mathlib全820,355宣言を受理。短縮経路を8,080,597回使用。通常実行はuser 234.23秒、sys 3.15秒、経過237.45秒、最大RSS 3,948,572 KiB。Navier全126,468宣言も受理し、user 61.91秒、sys 0.88秒、経過62.79秒、最大RSS 1,132,412 KiB。各1回、別コアに他の計測あり。
- [自作の帰納型](Branches.lean)の[分岐試験](branches.py)は、期待値を反転した反例を含め固定Lean 4.38.0-rc1・frames・selectorで8件受理、8件拒否。正例のうち6件で選択経路を計7回通った。フィールドを入れ替える例と再帰結果を使う例は短縮しなかった。拒否時の経路別の回数は未計測。
- 深い式10件はframesと同じく5受理・5保留。射影64件は32受理・32拒否。自作51件によるPGOは学習時と最終ビルドの判定が一致した。

| Callgrind Ir | frames | selector | frames比 | 固定6位doppio | selector / doppio |
|---|---:|---:|---:|---:|---:|
| 先頭461,789行 | 1,731,023,243 | 1,675,166,885 | −3.23% | 333,652,447 | 5.02倍 |
| 24定理の依存閉包 | 42,208,286,612 | 41,030,261,139 | −2.79% | 5,675,260,798 | 7.23倍 |
| Mathlib全体 | 946,445,873,495 | 919,000,747,820 | −2.90% | 99,095,738,329 | 9.27倍 |

同一LinuxホストのCallgrind 3.26.0。起動と読み込みを含む。公式順位を計算するハードウェア命令数と区別する。

## Linuxでの0節版

一括代入のメモ化で最初に飛ばす節を64から0に変える。[build-zero.sh](build-zero.sh) は64節用と0節用の起動ファイルを同じ実行ファイルに対して生成する。前提と学習用引数は[再現方法](#再現方法)の通り。実測と同じ学習ありで再ビルドし、実行ファイルの全バイト一致と、新しい起動ファイルでの先頭461,789行の受理を確認した。

```bash
unset AYU_BINARY SCOPECHECK_BINARY
bash experiments/rigid-heads/build-zero.sh "$OUT" "$PROBES" "$REPORT"
bash "$OUT/selector-zero.sh" "$INPUT"
```

[CPU 2に固定した1回ずつの全Mathlib計測](hardware.md)で、64節版918,082,394,797命令から0節版912,458,990,797命令に0.61%減少した。Linuxの `perf stat -e instructions:u` を使用。0節版で[503件の判定](frames-matrix.tsv)は64節版と全バイト一致した。小規模493件の上限は各180秒で時間切れなし。Navierを含む追加10件も全て実行した。独立の深い式10件、射影64件、分岐16件も64節版と判定差なし。

## 再現方法

[build.sh](build.sh) はLinux上でリポジトリ直下のソースと実験差分から指定した版だけを構築する。中間版のビルドは不要。Bash、git、Python 3.11以降、C++20対応GCC、GMP開発用ファイル、SSSE3が必要。空き領域に新しい出力先を指定する。PROBESとREPORTを省くと学習なしでビルドする。実測は独自51件で学習したGCC 15.2.0を使用した。

```bash
study=$PWD/experiments/rigid-heads
bash "$study/build.sh" selector "$OUT"
bash "$OUT/selector.sh" "$INPUT"
```

比較用のPGOビルドと分岐の検査には新しい出力先を使う。LEAN_BINはlean、leanexport、leancheckerを含むディレクトリ。事前にAYU_BINARYまたは旧変数SCOPECHECK_BINARYが設定されている場合は解除する。

```bash
bash "$study/build.sh" frames "$BASE" "$PROBES" "$REPORT"
bash "$study/build.sh" selector "$TRIAL" "$PROBES" "$REPORT"
flags=$(sed -n '/^exec "\$checker"/,$p' "$TRIAL/selector.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
python3 "$study/branches.py" "$CASES" "$LEAN_BIN" "$BASE/frames" "$TRIAL/selector" $flags
```

公開コミット5f566c3のソースと本実験の差分からselectorを再ビルドし、比較に使った実行ファイルとの全バイト一致を確認した。SHA-256は `f40c9be966cfdb349da7d75af3450721b15e98f29a496f8140c14f5449b9d136`。学習あり・なしとも先頭461,789行を受理した。検査時に学習用ファイルを読み込む処理はない。

試行末尾の計測は、framesの作業用コピーに限って行う。各入力を1回ずつ別プロセスで実行し、保留の終了値2を確認する。

```bash
mkdir "$DIAG"
cp "$BASE/frames-src/"*.{cpp,hpp} "$DIAG/"
cd "$DIAG"
python3 "$study/limits.py"
python3 "$study/repeated.py"
g++ -O3 -DNDEBUG -std=c++20 -mssse3 -DSCOPECHECK_ARENA -DSCOPECHECK_GMP $CPPFLAGS main.cpp $LDLIBS -o diag
for input in "$REACH" "$CON"; do
    log="$(basename "$input").log"
    rc=0
    ./diag $flags --stats "$input" > "$log" 2>&1 || rc=$?
    test "$rc" = 2
    python3 "$study/boundary.py" "$input" "$log"
    grep '^rec ' "$log" | tail -12
done
```
