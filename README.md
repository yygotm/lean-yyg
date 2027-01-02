# ayu

Lean 4 の NDJSON エクスポートを検査する、独立した C++20 チェッカーの試作。公開の Lean 仕様と Arena の入出力契約を参照して実装した。
[Lean エクスポート形式](https://lean-lang.org/doc/reference/latest/External-Kernels/) · [Arena 提出仕様](https://github.com/leanprover/lean-kernel-arena#contributing-checkers)

**ayu** の通常ビルドは `make -j1`、実行は `./ayu export.ndjson`。Arena向けは `make -j1 ayu-arena` で作成し、`AYU_BINARY=./ayu-arena sh run-arena.sh export.ndjson` で起動する。旧ビルドターゲットと `SCOPECHECK_BINARY` も互換用に残し、両方の変数が設定された場合は `AYU_BINARY` を優先する。改名前の計測値、実行ファイルのハッシュとログの保存先は当時の記録。

## TOP10までの差

2027/1/2、[wide の一時項の生成元と寿命](experiments/lifetimes/README.md)を全Mathlibで調べた。新規一時項11.74億個の83.89%が関数適用。4種類の利用がどれも観測されなかった項は全体の0.515%で、その96.75%が局所変数だった。生成時に親が子の情報を読むため、この割合をそのまま削減可能量とはみなせない。診断版は比較用の wide と別に保管した。

2027/1/2、[局所変数の追跡を必要時に行い、関数適用の共有表を分けた wide](experiments/frontiers/README.md)を開発用の比較基準に採用した。全Mathlibの再測定で stream の7,944.25億から **7,478.99億命令（5.86%減）** に改善。固定10位Orleansも同じ環境で測り直し、差は4.84倍から **4.56倍** に縮まった。505件の正判定425・保留80・誤判定0を維持。通常版は変更せず公式未提出。[ビルドと追試](experiments/frontiers/REPRODUCE.md)・[測定値](experiments/frontiers/results.tsv)

2027/1/2、目標をTOP10入りに変更した。[定数の比較と簡約を組み合わせた4案](experiments/rendezvous/README.md)のうち、両辺の簡約を途中で照合する **stream** を開発用の比較基準に採用。全Mathlibで8,445.70億から **7,944.24億命令（5.94%減）**。同じLinux環境で[公式10位のOrleans](https://arena.lean-lang.org/run/orleans/mathlib/)を測った値は1,642.34億命令。差は5.14倍から **4.84倍** に縮まった。採点対象505件で正判定425・保留80・誤判定0を維持。通常版は変更せず、公式未提出。[測定値](experiments/rendezvous/results.tsv)・[ビルドと追試](experiments/rendezvous/REPRODUCE.md)

2027/1/2、[検査全体を対象とした独自コンパイラ](experiments/whole-compiler/README.md)で全Mathlibを受理した。8,445.70億命令でayu-fixed比4.46%減、同じLLVMで独自変換だけを比較すると0.67%減。経過時間は固定版の163.25秒から173.63秒に延びた。同条件の固定1位leanerの20.18倍、3位lean-meatの12.66倍、6位doppioの8.52倍、10位lean-jlの4.75倍の命令を使った。採点対象503件で正判定424・保留79・誤判定0を維持。命令数の目標を外したため通常版に採用していない。[測定値](experiments/whole-compiler/results.tsv)・[再現手順](experiments/whole-compiler/REPRODUCE.md)

2027/1/2、[異なる束縛環境での型推論の共有とAVX2による読み取り](experiments/derivation/README.md)を別々に実測した。24定理の依存閉包で、共有版は共有なしの試作より1.03%少ない命令で完走したが、ayu-fixedより29.91%増えた。読み取りの試作は同じAVX2・PGOの比較元に対して読み取りだけで5.36%減、型検査込みでは0.35%減。どちらも通常版には採用せず、全Mathlibの測定には進んでいない。

2027/1/2、[leanerとayuの設計差を分析](experiments/leaner-analysis/README.md)した。ayuの独立試作と比較を終えた後にleanerの公開ソースを調査した。外部コードの移植は行っていない。全Mathlibでleanerは1スレッドでも399.08億命令、8スレッドで418.61億命令。8スレッドのまま全式保持を外すと2,608.08億命令になった。

2027/1/2、[中間項を生成しない新しい検査中核](experiments/context-core/README.md)を独立に試作した。同じ宣言の検査に必要な命令数は従来版の1.17倍と1.62倍。目標の0.20倍以下を両方で外した。24定理の依存閉包で未対応分を従来版に戻す構成は、固定した公式1位leanerの20.29倍、10位lean-jlの4.88倍の命令を使った。実験を打ち切り、標準版には採用していない。これらは部分入力の実測。

[マルチスレッドと独自言語を試した全体比較](experiments/parallel-vm/README.md)（[測定値](experiments/parallel-vm/results.tsv)・[再現手順](experiments/parallel-vm/REPRODUCE.md)）。2027/1/1に同じLinuxホスト・物理4コア・15 GiBで固定Mathlib全体を検査した。ayu-fixedの命令数は、登録版をローカルで動かした **1位leanerの21.12倍、10位lean-jlの4.97倍**。全試作が全体を受理した。4スレッドでは同一バイナリの1スレッド比で経過時間が18.89%短縮し、総命令数は86.84%増加。代入を独自言語で実行した3構成でも固定版より命令数が増えた。今回の方式では首位を狙える根拠が得られなかったため、実験を終了し、通常ビルドと最適化版は維持する。

## 最適化版 ayu

2027/1/1、[実行中に変わらない設定を固定した ayu-fixed](experiments/rigid-heads/options.md)で全Mathlibを受理し、採点対象503件の判定を維持した。**884,031,008,417命令**。同一コアで学習設定をそろえた対照版比2.25%減、経過時間は226.13秒から228.80秒。同じホストの別コアで測ったlean-meatの13.25倍、doppioの8.92倍の命令を使った。公式未提出。標準ビルドとは別にLinuxで下記の手順で作れる。PGOを含む[再現手順](experiments/rigid-heads/options.md#linuxでの再現)も参照。

比較元の `59a4ee3` では、[ラムダとΠ型の読み取りを追加した実験版](experiments/rigid-heads/branch-and-reader.md)で全Mathlibを受理し、公式503件の判定を維持した。同一コアで0節版の912,459,428,514命令から **908,415,477,879命令（0.443%減）**。読み取り単体は7.21%減。ayu-fixedではこの版から命令数が2.68%減った。

```bash
unset AYU_BINARY SCOPECHECK_BINARY
mkdir -p build
bash experiments/rigid-heads/build.sh ayu-fixed "$PWD/build/ayu-test"
bash "$PWD/build/ayu-test/ayu.sh" "$INPUT"
```

## 採点対象の検査状況

2027/1/1、[分岐を選択し、一括代入のメモ化を最初から行う実験版selector（0節）](experiments/rigid-heads/selector.md)で、公式デプロイ `cb9adefe` の採点対象503件をLinuxで全件実行した。**期待判定と一致424件、保留79件、誤受理・誤拒否・未実行は各0件。** 全入力のバイト数とSHA-256を公式記録と照合した。[503件の判定表](experiments/rigid-heads/frames-matrix.tsv)と[ビルド手順](experiments/rigid-heads/selector.md#linuxでの0節版)を公開した。標準ビルドは変更していない。公式順位は未取得。

| 対象 | 受理 | 拒否 | 保留 |
|---|---:|---:|---:|
| 正例268件 | 258 | 0 | 10 |
| 反例235件 | 0 | 166 | 69 |

[深さ1,024の比較基準](experiments/depth-comparison/matrix.tsv)から[射影比較を追加したearly](experiments/conversion-paths/README.md)で2件、framesでさらに `perf/args-before-unfold-tree`、`perf/beta-ladder`、`perf/church-numerals` の3件が保留から受理に変わった。Mathlib全820,355宣言とNavier全126,468宣言を同一バイナリで受理。小規模493件に含まれない正例10件のうち8件を受理し、ConLecheとReachabilityは作業量上限で保留。判定自由の12件は集計に含めない。

全MathlibをLinuxで `perf stat -e instructions:u` により測定。framesの945,550,047,704命令からselectorの64節版で918,082,394,797命令、0節版で **912,458,990,797命令** に減った。frames比3.50%減、64節版比0.61%減。[同一ホスト・同一コアでの全体比較](experiments/rigid-heads/hardware.md)では3位lean-meatの13.67倍、6位doppioの9.21倍。公式公表値との比は1位leanerの27.28倍、10位lean-jlの5.11倍。公式とローカルは環境が異なる。

### リテラル検査を追加した版の記録

[`a78b199` の入力別の判定と停止理由](COVERAGE.md) に、小規模493件のうち `9b85914` が保留した93件と、セット外の正例10件を掲載した。

`Nat` や `String` の宣言にリテラルの必須条件と矛盾する点がある場合、そのリテラルの型検査で拒否する。自然数では通常の定義や公理、宇宙・パラメータ・添字、コンストラクタの数・順序・名前・フィールド数などを調べる。文字列では空の型やフィールドのない単一コンストラクタを検出する。必要な署名を確認できないだけの場合は保留を維持する。

小規模493件で、正例244件受理・14件保留、反例166件拒否・69件保留。正判定は400件から410件に増えた。変更のあった10件はすべて [非標準のPreludeを含む反例](https://github.com/leanprover/lean-kernel-arena/tree/cb9adefe39a8b3a42d32e19212dfa4da45fa6ea8/tests/bad-prelude)。[公式Leanチェッカーはこの群を実行しない](https://github.com/leanprover/lean-kernel-arena/blob/cb9adefe39a8b3a42d32e19212dfa4da45fa6ea8/README.md#bad-prelude-tests)。Lean 4.38.0-rc1 の `leanchecker --from-export` を直接実行すると、9件が受理され、`nat-univ-poly-lit` だけが拒否された。10件の期待判定にはArenaのテスト定義を用いた。

次の検査は、各反例からリテラルを使う宣言を除いた20例（リテラル自体を残す場合と除く場合）と、コンストラクタ名を正した1例を作る。21例ともayuと固定Leanが受理した。

```sh
python3 verify_literal_conflicts.py ./ayu-arena "$LEANCHECKER" "$CORPUS/bad/bad-prelude"
```

診断版と固定版の両方で10件の拒否・21件の受理を確認した。`verify_arena_build.py` でも固定オプションとの矛盾20件を検出し、PGO学習にも用いた独自プローブ51件の判定が一致した（受理26、拒否7、保留18）。ログは `profile/coverage-thirteen/`。

## 上位実装との比較

2027/1/1、[推論中の結果型を親の期待型と直接照合する実験](experiments/result-demand/README.md)を行った。両側の代入を省く版は全Mathlibを受理し、小規模493件で判定差0。固定24定理の依存閉包では照合と再計算が増え、Irが27.10%増加した。適用と束縛変数だけに限定した版では同じ依存閉包が0.40%減、固定6位の7.66倍。20代表1では0.97%増。採用は見送った。これらの試作の全体Irは未測定。

2027/1/1、[ラムダ本体から引数の型変換まで代入を保留する試作](experiments/scope-views/README.md)は、小規模493件で判定差0件。固定24定理の本体では一時項が2.55%増え、Irは132,591,959から160,958,893へ21.39%増えたため採用を見送った。全体の比較基準は深さ1,024の構成を維持する。

**2027/1/1、[深さ1,024・先行比較16,384・新しい読み取りの実験](experiments/depth-comparison/README.md)で全Mathlibの820,355宣言を受理。検査込みの全体は957,869,481,336 Irで、manifestから9.30%減った。** 同一方式で測った6位doppioとの差は10.66倍から9.67倍。小規模493件では正例2件の保留を解消し、正判定412件・保留81件・誤判定0件。通常実行は全体CPU 239.54秒で、深さ512・先行比較16,384の237.66秒から短縮は確認できなかった。実験用の比較基準をこの構成に更新し、標準ビルドは維持する。順位は未取得。

2027/1/1の[型照合の費用分析](experiments/conversion-cost/README.md)で、先行比較の上限を4,096から16,384に変えると全Mathlibの宣言本体の総workが2.94%減った。全820,355宣言を受理し、小規模493件の判定を維持。中規模24定理の依存閉包で検査込みのIrは2.57%減り、6位doppioとの差は8.20倍から7.99倍になった。全体の検査込みIrは未測定。標準の上限は維持し、16,384は実験用の比較候補に残す。

**2027/1/1、[適用行の読み取りと式登録を統合した実験版](experiments/record-reader/README.md)で、全Mathlibの読み取りだけのIrが23.10%減った。** 検査を有効にして820,355宣言を受理し、小規模493件の判定を維持した。中規模24定理の依存閉包では、検査込みのIrが1.67%減り、6位doppioとの差が8.33倍から8.20倍になった。新方式の検査込み全MathlibのIrは未測定。

**2027/1/1、型推論と型変換を統合した `joint` は採用見送り。** 固定Mathlib全820,355宣言を受理し、小規模493件の判定を維持したが、全体Irは `manifest` から3.05%増えた。6位doppioと同じCallgrindで測ると差は10.66倍から10.98倍に広がった。[全体の内訳と検査結果](experiments/universe-store/README.md#全体での採否)を参照。公式順位は未取得。

[2027/1/1 10:00:11 JSTのデプロイ](https://github.com/leanprover/lean-kernel-arena/commit/af4cbec9706232708f9f113970d0c1cf4160cef3) の[公式順位表](https://arena.lean-lang.org/)と[結果JSON](https://arena.lean-lang.org/results.json)を確認した。固定入力はLean 4.38.0-rc1、lean4export 3.2.0、Mathlib全118,667,316行、SHA-256 `69b9d2463f562f5aef126a74b64629fe55922370edccbbf00540c9c25a46c290`。手元の入力と一致する。`cb9adefe` から全515件の名前・期待判定・入力SHAの組に変更はなかった。

| 順位 | 実装 | Mathlib公式命令数 | 公式の壁時計（秒） | ayu-fixedのローカル命令数 ÷ 公式命令数 |
|---:|---|---:|---:|---:|
| 1 | leaner | 33,442,591,389 | 13.052 | 26.43 |
| 2 | lojok | 63,969,359,240 | 24.416 | 13.82 |
| 3 | lean-meat | 66,634,459,248 | 54.961 | 13.27 |
| 4 | bee-lean | 73,983,220,605 | 65.269 | 11.95 |
| 5 | diesis | 83,246,225,281 | 13.321 | 10.62 |
| 6 | doppio | 99,098,323,919 | 60.680 | 8.92 |
| 7 | pluplu | 155,721,086,509 | 3.333 | 5.68 |
| 8 | sieve | 156,647,996,409 | 11.110 | 5.64 |
| 9 | orleans | 167,121,885,119 | 6.003 | 5.29 |
| 10 | lean-jl | 178,722,678,921 | 107.535 | 4.95 |

公式の並びは誤受理数、誤拒否数、Mathlibの命令数による仮想時間、保留数の順。右端はayu-fixedで実測した884,031,008,417ユーザー空間命令を公式の命令数で割った目安。ホストや計測条件が異なり、時間比や予想順位には使えない。数値上で10位に並ぶには79.78%、首位には96.22%の削減が必要。ayuはArena未提出。

### 同一の計測方式で比べる

[ハードウェア命令数とCPU時間の比較](experiments/rigid-heads/hardware.md)を追加した。以下のCallgrindによる比較は個別の処理の分析用。

| 固定Mathlib全体 | Callgrind 3.26.0 Ir | doppio比 |
|---|---:|---:|
| 6位 doppio | 99,095,738,329 | 1.00 |
| ayu 深さ1,024・先行比較16,384・新しい読み取り | 957,869,481,336 | 9.67 |
| ayu manifest | 1,056,088,094,752 | 10.66 |
| ayu joint | 1,088,336,529,666 | 10.98 |

固定Mathlib全体を同じLinux機で、同じCallgrind 3.26.0を使って読み取りから終了まで検査した。深さ1,024の実験版からdoppioの値まで89.65%の削減が必要になる。doppioのIrと公式値の差は−0.00261%。両者が近かったのはこの実行での観測で、別実装の換算係数には使わない。doppioはCPU 4、manifestはCPU 10、深さ1,024の実験版はCPU 8。いずれも単一コア、15 GiB枠。

2027/1/1に同一Linux機、CPU 8固定、メモリ上限15 GiB、スワップなしで1本ずつ実行。入力は上記の固定Mathlib全体。全件を先頭から検査し、すべて受理した。ネットワークを分離し、入力は読み取り専用。GNU timeの測定は隔離内から行い、CPUはuser＋sys。各1回で他コアの負荷が異なるため、時間の小差から改善幅を判定しない。

| 実装 | CPU秒 | 壁時計秒 | RSS最大KiB | CPU秒 ÷ lean-meat |
|---|---:|---:|---:|---:|
| 3位 lean-meat | 62.62 | 62.63 | 14,193,180 | 1.00 |
| 6位 doppio | 54.69 | 54.74 | 11,203,100 | 0.87 |
| ayu manifest | 229.01 | 229.13 | 3,919,784 | 3.66 |
| ayu joint | 247.04 | 247.11 | 3,919,604 | 3.95 |
| ayu direct | 251.60 | 251.77 | 3,921,896 | 4.02 |
| ayu solo | 228.34 | 228.37 | 3,921,976 | 3.65 |
| ayu arith | 239.63 | 239.65 | 3,919,592 | 3.83 |

lean-meatは登録版 `d06de69` の既存の[ローカルビルド](../../README.md)（SHA-256 `2a5cd32ed22b454a11c6af498ca45624dafe9fa3d8d47cded578a1b115c3774f`）。公式実行方法で起動した。公開PGOデータの適合は857関数中508関数。Callgrind下では命令セット要件により起動を保留するため、Ir比較には使わない。doppioは登録版 `83734e6` の公式指定ハッシュに一致する実行ファイルを用いた。

### 判定と再現手順

[型推論と変換を一緒に行う試作と外部比較の再現方法](experiments/universe-store/README.md#型推論と型変換を統合する実験)に代表6入力のIr、判定と個別の検査結果を掲載した。

## 性能の比較

2027/1/1に[命令列を使わない一括代入の3案](experiments/universe-store/stream/README.md)を比較した。2入力で代入1回あたりのIrがいずれも増えたため見送った。20代表1では基準版のこの処理だけで6位doppioの検査全体の約2.38倍かかり、読み取りから検査終了まででは17.65倍の差がある。

2027/1/1に[中規模の定理24件と小予算での再試行](experiments/universe-store/middle/README.md)を検証した。24件の依存閉包は54,893宣言で、manifestは47,302,737,541 Ir、6位doppioは5,675,260,798 Ir（8.33倍）。24件の本体だけを計測した別ビルドでは、環境付き簡約は基準比0.089%減、推論と型変換の統合は3.020%増。全体実行で24件の入力項あたりの推論は1.10回で、一括代入・宇宙具体化・代入命令列の3関数は本体の自己Irの46.76%を占めた。

小予算の再試行は5万・25万workのどちらも全Mathlibを受理し、493件の判定を維持した。各設定で15宣言に発動し9件を早期に受理したが、宣言本体の総workはそれぞれ0.14%・1.17%増えた。全体Irの改善は未確認で、標準構成は変更しない。

2027/1/1、[環境を保持する頭部簡約](experiments/universe-store/README.md#環境を保持する頭部簡約の試作)を試した。固定Mathlib全820,355宣言を受理し、小規模493件の判定を維持した。代表6入力の新規一時項は2.24%減ったが、Callgrind Irは5入力で増え、合計でも0.305%増加した。実験用の差分として保存し、採用は見送った。Mathlib全体のIrはこの試作では未測定。

2027/1/1、[型の揃った証明引数の比較を省略する実験](experiments/universe-store/README.md#同じ型の証明引数を比較から除く実験)で、実験版 `manifest` が固定Mathlibの全820,355宣言を受理した。Callgrindの全体Irは `delta` の1,205,878,228,607から **1,056,088,094,752へ12.42%減少**。読み込みから検査終了まで同一入力・同一起動引数で比較した。小規模493件の判定は全件一致。通常実行のCPUは294.02秒から328.82秒へ増えた（並行負荷が異なる各1回）。公式ハードウェア命令数は未計測。標準ビルドは変更していない。

全体Irを[固定デプロイの公式命令数](#全体の命令参照数と競争力)で割ると、首位の約31.6倍、10位の約5.91倍。測定方法が違うため、順位や速度比を示す値としては使えない。

2027/1/1、[固定Mathlib全体での比較と処理別の内訳](experiments/universe-store/README.md#mathlib全体での命令列と差分実行の比較)。一括代入を実行中に命令列へ変換し、引数が変化した部分だけを再計算する実験版 `delta` が全118,667,316行・820,355宣言を受理した。Callgrind 3.26.0で **1,205,878,228,607 Ir**。同一引数の `plan`（1,223,172,796,888 Ir）から **1.41%減**。査読者が測定した `app` の64節設定から **10.85%減**、0節設定から **8.44%減**（統計出力に違いあり）。小規模493件では正例244受理・14保留、反例166拒否・69保留、誤判定0件で従来の判定を維持。セット外の大型正例で両版を検証したのはMathlibのみ。

下記の[固定デプロイの公式命令数](#全体の命令参照数と競争力)でdeltaのIrを割ると首位の約36.1倍、10位の約6.75倍になる。CallgrindのIrと公式のハードウェア命令数では測定方法が異なるため、差の規模を示す目安に限る。公式順位は未取得。命令列の生成・実行と従来の一括代入の3関数を除いても全体の自己Irが約8,243億残る。

2027/1/1 の[命令列の差分実行](experiments/universe-store/README.md#変更された引数に依存する命令だけを実行する版)では、`--prefix delta` が固定Mathlib全820,355宣言を受理し、小規模493件の判定を維持した。固定6入力のCallgrind Ir合計は92,230,385,503で、`plan` より **1.90%減**、`app` より **12.41%減**。全体のCPUは294.02秒、最大RSSは3,943,412 KiB（1回）。標準設定は変更していない。

2027/1/1 の[一括代入をレジスタ命令列に変換する実験](experiments/universe-store/README.md#一括代入をレジスタ命令列に変換する版)では、`--prefix plan` が固定Mathlib全820,355宣言を受理し、493件の判定を維持した。`--prefix app` から固定6入力すべてでCallgrind Irが減少し、読み込みと命令列の生成を含む合計は105,294,999,530から94,018,687,760へ **10.71%減少**。全体のCPUは285.24秒、最大RSSは3,924,000 KiB（各1回）。標準設定は変更していない。

2027/1/1 の[引数の変化に依存しない部分木を再利用する実験](experiments/universe-store/README.md#部分木の大きさと記録開始位置)では、先頭461,789行・40代表1・70代表3の合計で、同じ記録開始設定の `app` よりCallgrind Irが64節で2.58%、0節で3.97%増えた。どちらも全3入力で増加したため採用しなかった。

2027/1/1 の[一括代入の走査と再利用の測定](experiments/universe-store/README.md#一括代入で同じ本体を何度たどるか)では、呼び出し元と本体の上位100組が占める走査量は入力により15.22%から80.56%だった。`app` で部分木の記録を最初から始めると、6入力合計で一括代入の走査は10.76%減ったが、照会数が194.30%増え、Callgrind Irは0.203%減にとどまった。固定Mathlib全体は受理した。6入力中4入力でIrが増えたため、記録開始の設定は64節を維持した。

2027/1/1 の[宇宙代入と関数適用の実験](experiments/universe-store/README.md)では、`--prefix app` が固定Mathlib全820,355宣言を受理し、`--prefix trial` に対して**宇宙代入中の一時項を10.25%、全処理の一時項を1.23%削減**した。小規模493件の判定は全件維持。Callgrind Irは固定6入力すべてで減り、合計1.89%減。宇宙代入の変更だけでは合計0.18%増だった。全体CPUは282.60秒から313.35秒に増えた（異なるコア・並行負荷で各1回）。査読者の全体測定ではIrが2.20%減少した。

2027/1/1の[簡約中に現れたラムダをまとめて処理する実験](experiments/universe-store/README.md)では、固定6入力のCallgrind Ir合計がID共有版から **2.98%減少**、標準版から **13.90%減少** した。80–90百万行の代表1では19.66%減った一方、この入力を除く5入力合計はID共有版から0.063%減にとどまる。試作版は固定Mathlib全体を受理し、CPU 282.60秒、壁時計282.65秒、最大RSS 3,891,260 KiB。小規模493件の判定は全件維持。査読者による全体測定は1,383,093,694,997 Ir。標準ビルドへの採用は保留している。

2027/1/1 の [ID共有版の検証](experiments/universe-store/README.md) では、固定6入力のCallgrind命令参照数（Ir）合計が標準版より **11.26%減少** した。固定Mathlib全118,667,316行・820,355宣言を受理し、小規模493件の判定も標準版と一致した。全体のCPU時間は293.43秒、最大RSSは3,895,248 KiB（1回）。全体の命令数削減率と公式順位は未確認。

宣言間で宇宙代入を再利用する際、入力と保存済みの項を構造で照合し、一致するIDを使う。メモリの増加と入力ごとの性能差があるため、実験用の別ビルドとして提供する。

```sh
python3 experiments/universe-store/build_layout.py --shared-ids --probes "$PROBES" "$REPORT"
AYU_BINARY="$PWD/ayu-shared" sh run-arena.sh "$IN"
```

比較用に、通常の5入力へ一般宣言の依存閉包を加えた6入力で格納領域の変更と宇宙代入の再利用を分けて測った。領域変更だけで合計Irが2.92%減少した。IDを共有せずに宣言間キャッシュを加えた試作では標準版より3.65%増加した。

領域変更版は固定Mathlib全体を受理し、公式小規模493件の判定も標準版と全件一致した。CPU 306.65秒、最大RSS 2,438,632 KiB（各1回）。全体の命令数は未計測。次のコマンドで個別にビルドできる。仮想アドレス空間の確保量と項数・宇宙数の上限が標準版と異なる。

```sh
python3 experiments/universe-store/build_layout.py --probes "$PROBES" "$REPORT" --output ./ayu-layout
AYU_BINARY="$PWD/ayu-layout" sh run-arena.sh "$IN"
```

### 全体の命令参照数と競争力

2027/1/1 に査読者が測定した固定Mathlib全体のCallgrind 3.26.0の記録を確認した。両者の起動引数と入力パスは同一。いずれも終了値0で、各ログの `Collected` と集計ファイルの `totals` が一致した。

| 査読者による版の識別 | 全体のIr | バイナリのSHA-256 |
|---|---:|---|
| `a72684b`（b13） | 1,664,901,983,439 | `3e0fb4a2e95e480e59380b2c81fa81a976c678da72d9a929c1ae8bcacce43b38` |
| 同版に査読者がID統一と宇宙代入の共有を加えた試作（s13） | 1,390,323,587,248 | `b6871819ca9bafe816298b9eed7d8b2b57bc0f72976cc2723df260c013d57efa` |

査読者の試作は全体で16.49%減少し、査読者報告の6入力合計の9.8%減よりも差が大きかった。宣言間で結果を共有する手法の効果は、短い依存閉包の集計からは判断しにくい。公開リポジトリのID共有版、`trial`、`cold`、`app` はそれぞれ実装が異なるため、この値をそれらの全体実績には使わない。

固定Mathlib全体（SHA-256先頭 `69b9d2463f562f5a`）で、査読者が2027/1/1 04:36–06:46 JSTに計測した旧版 `9a3b249` の固定PGO版は **2,180,878,852,811 Ir**。Callgrind 3.26.0 の `full-combined.cg` と終了ログで、全820,355宣言の受理、終了値0、集計値を確認した。バイナリのSHA-256は `d713adce7608f704df67526ac5dceb9e5908590291f6b284fd3334c21bda5424`。60億で割った参考値は363.48秒。CallgrindのIrとArenaのハードウェア命令数は異なる指標であり、公式タイム・順位は未取得。

| 固定デプロイ `cb9adefe` の比較先 | 公式Mathlib命令数 | 旧版のIrを左の数値で割った目安 |
|---|---:|---:|
| [1位 leaner](https://arena.lean-lang.org/run/leaner/mathlib/) | 33,442,591,389 | 65.2倍 |
| [3位 lean-meat](https://arena.lean-lang.org/run/lean-meat/mathlib/) | 66,634,459,248 | 32.7倍 |
| [10位 lean-jl](https://arena.lean-lang.org/run/lean-jl/mathlib/) | 178,722,678,921 | 12.2倍 |

呼び出し木から通常宣言の処理だけを引いた残りは約599億Irで、帰納型の検査も含む。通常宣言・帰納型・商型の3つの処理をすべて引いた残りは54,525,077,615 Ir。入力の読み取り、式の登録、起動・終了などを含み、この部分だけでも首位の総命令数を数値上は上回る。検査カーネルと並行して入力処理も削減する必要がある。後続版の部分測定から全体のIrへの外挿は行っていない。

### CPU時間とメモリ

`a78b199` の固定PGO版（SHA-256 `3e0fb4a2e95e480e59380b2c81fa81a976c678da72d9a929c1ae8bcacce43b38`）は固定Mathlib全118,667,316行・820,355宣言を受理。Linux CPU 14、15 GiB枠でCPU 308.00秒、壁時計308.04秒、最大RSS 2,512,400 KiB。最終統計のうち時間を除く43項目は `9b85914` と一致した。各1回、コアと同時負荷が異なるため、速度への影響は未確定。実行中は別コアで旧版のCallgrind計測と他の入力の検査が並行した。

2027/1/1 06:01 JSTに一括代入の結果を再利用し作業量チェックを統合した固定版 `9b85914` で、固定Mathlibの全118,667,316行・820,355宣言を受理した。`7568076` と比べ、固定5入力のCallgrind命令参照数（Ir）の合計は7.07%減った。全体のCPU時間は271.57秒（1回）。全体の命令数削減率と公式Arena順位は未確認。

同じ入力・ホスト・単一コア・15 GiB枠で別に計測したlean-meatは69.98 CPU秒だった。`9b85914` がlean-meatの約3.88倍を要したのはローカルCPU時間での比較。全体のCPU時間は同じ設定でも大きく変動するため、同版の採否は5入力のIrと判定の維持を基準にした。

### 通常の宣言を含む比較入力

査読者が `a72684b` のPGOなし・`-O3` で採取した通常宣言812,809件の計測記録を再集計した。合計331.99 CPU秒のうち上位10件が9.08%、100件が16.23%、1,000件が24.20%、1万件が43.48%、10万件が79.08%。高負荷な宣言への偏りを緩和するため、比較用の5入力に次の1入力を追加した。

CPU時間上位1万件を除き、残りを時間・名前ID・検査順の降順に並べ、Pythonの `random.Random(20270101).sample` で80件を抽出した。ドットで区切った各要素が識別子で、先頭がアンダースコアでない名前から抽出順に8件を選んだ。依存先はこの制限を受けない。時間計測によって抽出結果が変わるため、比較には以下の8件を固定する。全宣言の平均を推定する標本としては使わない。

固定Mathlib `59eeb892`、Lean 4.38.0-rc1、lean4export 3.2.0 の環境で実行する。

```sh
LEAN_NUM_THREADS=1 lake env leanexport Mathlib -- \
  Dynamics.coverEntropy_restrict_subset Int.ceil_int Set.mem_antidiagonal \
  Lean.Elab.WF.GuessLex.RecCallWithContext.caller \
  IsDedekindDomain.isLocalizationSInteger CategoryTheory.Subfunctor.lift_ι_assoc \
  MeasureTheory.setIntegral_measure_zero CategoryTheory.RepresentablyFlat.recOn > sample.ndjson
sha256sum sample.ndjson
```

SHA-256 `a0f30629f1f3495cc2da00ee36fa80ff283d07e14bc4eddb77e03b2406f3da4f`、4,199,896行、37,716宣言。固定Leanとayuの両方が受理した。

## 実装

- 入力式を16バイトのノードとして保持する。開いた de Bruijn 添字の上限と宇宙変数の有無を記録し、置換で変化しない部分木を読み飛ばす。一時式には、その式が参照するローカル変数の最大番号も保持する。
- 宣言の検査中は、束縛を開く置換、型推論、宇宙変数の具体化、型変換を完全一致するキーで再利用する。宣言が終わると一時式とキャッシュの有効範囲を切り替える。
- 公式エクスポーターが頻出のアプリケーションなどを出力する際の字句配列を直接読み取る。他のフィールド順や空白は汎用の JSON 読取器で処理する。
- 相互帰納型と、検査済みの添字なしコンテナを用いる入れ子帰納型を扱う。元の型とコンテナのコンストラクタから recursor の型と計算規則を組み立て直し、入力と照合する。商型も入力された型を組み立て直した型と照合する。
- 自然数リテラルは `Nat` の宣言を確認してから処理する。ネイティブ評価は、対応する宣言の定義的等式を確かめてから使う。文字列とByteArrayのデータ射影は、検査済みのコンストラクタ署名を通して計算する。
- 型変換では、共通の関数を展開する前に引数の一致を試す。一時式を呼び出し間で共有し、連続した β 簡約や recursor 規則の束縛をまとめて置換する。宣言が一括 β 方式の制限に達した場合は、同一の上限で逐次方式を試す。

## Linux での実行

C++20 コンパイラと GNU Make が必要。検証スクリプトには Python 3 が必要。

```sh
make -j1
./ayu --stats path/to/export.ndjson
python3 check_corpus.py ./ayu path/to/extracted/arena-corpus
python3 check_stages.py ./ayu path/to/fixed-exports
python3 bench_fragment.py ./ayu
python3 bench_fragment.py ./ayu --shared
python3 verify_reader.py ./ayu
```

終了値は受理が `0`、拒否が `1`、未対応・作業上限による保留が `2`、実行エラーが `3`。`--load-only` は読み取り診断用で、最後まで読み取った場合も `2` を返す。
[Arena 小規模テスト集](https://arena.lean-lang.org/lean-arena-tests.tar.gz)

`--progress-every=1000000` を指定すると、100万行ごとに検査を終えた位置と宣言数を標準エラーへ出す。`--load-only` で報告するのは読み取った行数。
`check_corpus.py --filewise` は、小規模パックの集計に各ファイルの終了値と保留・拒否理由を追加する。

大きな自然数を検査したLinux構成では、GMPのC/C++ヘッダとライブラリを使う。

```sh
make -B -j1 CPPFLAGS=-DSCOPECHECK_GMP LDLIBS='-lgmpxx -lgmp'
```

### Arena用の固定版

LinuxでGMP開発用ヘッダとライブラリを用意する。通常の `make` は診断機能を持つ `ayu` を作る。別ターゲットの固定版は `run-arena.sh` と組み合わせて使う。

```sh
make -j1 ayu-arena
AYU_BINARY=./ayu-arena sh run-arena.sh "$IN"
```

固定版では宣言の再試行で変更しない72個の設定をコンパイル時に決定する。固定値と矛盾するオプションや `--diagnose-*` は、入力を開く前にオプション名を表示して終了値3を返す。再試行で変わる設定や作業量上限は実行時のまま。詳細な計測やリプレイには診断版を使う。

GCCのPGOを使う場合は `verify_kernel_probes.py` で作った独立入力のディレクトリとJSON報告を指定する。診断版と固定版の両方を学習させて終了値を比較できる。

```sh
python3 build_pgo.py --probes "$PROBES" "$REPORT"
python3 build_pgo.py --arena --probes "$PROBES" "$REPORT"
python3 verify_arena_build.py ./ayu ./ayu-arena "$PROBES" "$REPORT"
```

### 起動と入力

Arena向けの起動方法は `sh run-arena.sh "$IN"`。通常の宣言では一括代入を先に試し、不成功ならその宣言を従来の代入順で検査する。さらに `--retry-iterative-declaration` により、通常の検査が保留になった場合は、その宣言だけを適用と代入の反復処理で再検査する。検査済み環境は保持し、一時項とキャッシュの世代は各試行で切り替える。帰納型のブロックには既存の専用処理を使う。入力全体を読み直すシェルの再起動処理は廃止した。`AYU_BINARY` には別の場所に置いたGMP対応バイナリを指定できる。

宣言単位の再試行を導入した時点の公式小規模493件では、正例244件受理・14件保留、反例156件拒否・79件保留、誤判定・エラー・時間切れ0件だった。全体再起動版とファイル単位の判定が一致した。正例 `folded-constant-first`、`folded-constant-last`、`unroll-versus-evaluate` は各1回の宣言再試行で受理し、反例 `bvar-index-overflow` は拒否した。最後の反例は固定Leanも拒否した。ログは `profile/arena-entrypoint/corpus.json` と `profile/k-major-profile/corpus.json`。

固定ConLecheでは同じGMPバイナリ、Linux CPU 10、15 GiB枠、各1回の比較で両方式とも3,798,263行目の `ConLeche.Frontend.scanBinderInfo_agrees` で作業量上限に達した。全体再起動版から宣言再試行版へ変更すると、保留までのCPU時間は173.13秒から121.72秒（29.7%減）、壁時計は173.15秒から121.73秒、最大RSSは406,880 KiBから406,808 KiBになった。ConLecheの全体受理は未達。ログは `profile/k-major-profile/conleche-{old,local}.*`。

固定Mathlibの入力はMathlib `59eeb892afd065d2c2235b764388c2ea2f47e00b` をLean `v4.38.0-rc1` とlean4export `3.2.0` で輸出したファイルで、SHA-256は `69b9d2463f562f5aef126a74b64629fe55922370edccbbf00540c9c25a46c290`。[公式Mathlibの入力定義](https://github.com/leanprover/lean-kernel-arena/blob/cb9adefe39a8b3a42d32e19212dfa4da45fa6ea8/tests/mathlib.yaml)

以下は初回完走時の旧設定。現行のオプションは `run-arena.sh` にまとめた。

```sh
./ayu --stats --progress-every=1000000 \
  --wide-caches --wide-cache-bits=20 --cache-failed-equalities --work-budget=8000000 \
  --gmp-nat --native-nat-division --retry-binary-inputs --retry-held-arithmetic \
  --retry-iterative-typing --proof-retry-work=16000000 --checked-conversion-inference \
  --project-before-beta --cache-eta-context-failures --early-proof-comparison \
  --bounded-spine-search --share-comparison-binders --bidirectional-binders \
  --proof-aware-k --retry-extended-lazy-delta --guard-level-cases \
  --prefer-proof-conversion --prioritize-retries --close-cache --scoped-retry-work=24000000 \
  --track-eta-dependencies --stable-eta-contexts --retry-scoped-input-typing \
  --reject-disjoint-constructors --retry-eta-expansion --retry-suspended-spines \
  path/to/mathlib.ndjson
```

## 2026-12-31 11:20 までの検証

Arena の集計は無効入力の誤受理、有効入力の誤拒否、Mathlib の検査命令数の順に比較する。表の時間は、命令数を60億命令/秒で換算した値。
[公式順位表](https://arena.lean-lang.org/) · [Mathlib の検査結果](https://arena.lean-lang.org/test/mathlib/) · [集計ワークフロー](https://github.com/leanprover/lean-kernel-arena/actions/runs/52790375487)

| 順位 | チェッカー | 実装言語 | Mathlib |
|---:|---|---|---:|
| 1 | lojok | Mojo | 10.7 s |
| 2 | lean-meat | Rust | 11.1 s |
| 3 | bee-lean | Rust | 12.3 s |
| 4 | diesis | C# | 13.9 s |
| 5 | doppio | x86-64 assembly | 16.5 s |
| 6 | pluplu | C++ | 26.0 s |
| 7 | orleans | Rattle | 27.5 s |
| 8 | sieve | Rust | 29.5 s |
| 9 | lean-jl | Julia | 29.8 s |
| 10 | blean | Blood | 35.0 s |

取得済みの公式小規模テスト493件では、有効258件中189件を受理し、無効235件中135件を拒否した。誤判定0件、保留169件。

| 生成入力（2026-12-31 08:42時点の実装） | 最適化あり | 比較対象 | CPU 時間 |
|---|---:|---|---:|
| 直線的な適用列、約3.5 MB | 10.65 ms | 頻出行の直接読取を無効化 | 19.23 ms |
| 束縛変数を含む共有部分式、約136 KB | 1.96 ms | 開く置換のキャッシュを無効化 | 30.90 ms |

各値は Ubuntu 上の単一チェッカープロセスの CPU 時間を5回測った中央値で、プロセス起動を含む。生成入力は各最適化を個別に測るためのもので、Arena 全体の性能値は未計測。Linux ホストではユーザー権限で `perf stat -e instructions` を利用できなかった。

## 固定した Mathlib エクスポート

Arena が指定する Mathlib `59eeb892afd065d2c2235b764388c2ea2f47e00b` を Lean `4.38.0-rc1` の `leanexport` でエクスポートした。全体入力は6,744,548,877バイト。Linux 側の保存先は `/mnt/d96data/scopecheck-arena-20261231`。
[Arena の Mathlib テスト定義](https://github.com/leanprover/lean-kernel-arena/blob/3d1b4936/tests/mathlib.yaml)

全体入力のSHA-256は `69b9d2463f562f5aef126a74b64629fe55922370edccbbf00540c9c25a46c290`。

| 入力 | 最初に保留した行 | 宣言 |
|---|---:|---|
| Init.Prelude | 6,367 | `USize.size_eq` |
| Init | 166,042 | `_private.Init.Data.Nat.Bitwise.Lemmas.0.Nat.two_pow_succ_sub_succ_div_two._proof_1_1` |
| Std | 144,567 | `_private.Init.Data.Nat.Bitwise.Lemmas.0.Nat.two_pow_succ_sub_succ_div_two._proof_1_1` |
| Lean | 98,592 | `_private.Std.Data.DTreeMap.Internal.Balancing.0.Std.DTreeMap.Internal.Impl.balanceL._proof_12` |
| Mathlib | 461,790 | `Finset.sum_sigma` |

固定した Mathlib の先頭461,789行、5,688宣言は公式 Lean と ayu の両方で受理した。Linux 上の同一コアで同じ接頭辞を5回ずつ検査した CPU 時間の中央値は、標準設定が367.8 ms、一括βを無効化すると405.4 ms、一時式の共有を無効化すると426.7 msだった。一括置換内の追加キャッシュは369.2 msだったため、オプション扱いとした。

計測と保留箇所の診断は外付けSSDの `profile/` に保存した。Mathlib 全体の完走と Arena の命令数計測は未達成。ローカルの `perf` ではユーザー権限で命令数を取得できなかった。

## 2026-12-31 の再プレイと進展

`--diagnose-line=N` は、指定行の直前までを通常の方法で検査する。その環境で対象宣言の本体を一括βと逐次βで再プレイし、対象を環境に登録せず終了する。診断モードの終了値は `2`。通常の速度計測ではこのオプションを外す。

```sh
root=/mnt/d96data/scopecheck-arena-20261231
./ayu --diagnose-line=6367 "$root/Init.Prelude.ndjson"
./ayu --wide-caches --cache-failed-equalities --diagnose-line=166042 "$root/Init.ndjson"
./ayu --wide-caches --cache-failed-equalities --diagnose-line=461790 "$root/mathlib-59eeb892.ndjson"
```

診断は消費した作業量を処理種別ごとに集計し、キャッシュのヒット、当該スコープ内でのキー衝突、新規または古いスコープのスロットを記録する。δ展開の件数は定義名ごとに集計する。異なる展開スロットの数には、同値でも別の位置にある宇宙引数列が含まれる。

| 固定した対象 | 診断結果 | 通過した変更 |
|---|---|---|
| `USize.size_eq` | 変更前の一括βでは作業量100万のうち719,453が束縛操作。変更後は合計1,418で受理 | 自然数演算が飽和するまでδ展開を遅らせる |
| `Nat.two_pow_succ_sub_succ_div_two._proof_1_1` | 拡張キャッシュの逐次βで受理 | キャッシュ競合を減らし、逐次βで再試行 |
| `Finset.sum_sigma` | 拡張キャッシュで変換の失敗結果も再利用すると受理 | 同じ向き・変換モードの失敗結果を同じ宣言内で再利用 |

標準設定の停止位置は次のとおり。検査上限に達した通常宣言では拡張キャッシュと失敗結果の再利用を有効にして再試行する。

| 入力 | 検査結果 |
|---|---|
| Init.Prelude | 全68,416行、2,011宣言を受理 |
| Init | 235,251行目の `Array.toList_filter'` で再帰深度上限 |
| Std | 215,511行目の `Array.toList_filter'` で再帰深度上限 |
| Lean | 253,218行目の `_private.Std.Data.DTreeMap.Internal.Balancing.0.Std.DTreeMap.Internal.Impl.balanced_doubleL._proof_1_1` で作業量上限 |
| Mathlib | 609,598行目の `Subalgebra.algebra'._proof_3` で型変換を保留 |

Mathlib の先頭609,597行、7,146宣言を公式 Lean と ayu の両方で受理した。この固定接頭辞を3回ずつ検査したプロセス CPU 時間の中央値は、必要時にキャッシュを拡張する標準設定で2.094秒、最初から `--wide-caches --cache-failed-equalities` を指定した設定で0.936秒だった。

公式小規模テスト493件では正例192件を受理し、反例135件を拒否した。誤判定0件、保留166件。未定義動作検出付きビルドでも同じ内訳だった。明示スタックの適用・束縛処理と、一段ずつ展開するδ変換を試した。Mathlib の最初の停止宣言は標準設定から進まなかったため、比較用オプションとして残した。

## 2026-12-31 の構造体と型変換の検証

| 固定 Mathlib の行 | 宣言 | 確認した変更 |
|---:|---|---|
| 609,598 | `Subalgebra.algebra'._proof_3` | 構造体の型と先行フィールドの変換を確認し、同じ命題を持つ依存フィールドを証明無関係性で照合 |
| 610,326 | `IntermediateField.algebra'` | 同じ宇宙式と同じ宇宙引数列を宣言内で共有 |
| 610,674 | `FiniteGaloisIntermediateField` | 仮登録した帰納型と一時式を巻き戻し、別の型変換戦略で正性と規則を再検査 |
| 621,212 | `IsUnit.unit_of_val_units` | 構造体の η 比較が射影を経由して同じ比較に戻る循環を打ち切り |
| 778,865 | `LinearMap.llcomp._proof_4` | 証明の型の比較でも証明無関係性を使う再試行を追加 |
| 791,405 | `LinearMap.lflip` | 拡張キャッシュの容量を増やし、置換の衝突を減らして100万の作業量上限内で受理 |
| 1,991,822 | `Polynomial.coeff_mul_X_pow._proof_1_1` | 認証済みの自然数演算を多倍長で縮約し、再プレイで一括β・逐次βともに受理 |
| 2,573,334 | `IntermediateField.Lifts.union._proof_2` | 型変換で検査済みの部分式の型を取り出し、入力検査と分けたキャッシュで再利用 |
| 3,120,652 | `Field.finSepDegree_eq_finrank_of_isSeparable` | 証明項を展開する前に証明の型を照合し、逐次βの再プレイで受理 |
| 3,790,265 | `MvPolynomial.degrees_def` | 同一ヘッドの引数比較の探索を制限し、未決のときに縮約へ切り替えて一括β・逐次βともに受理 |
| 3,961,764 | `MvPolynomial.finSuccEquiv_eq` | K 縮約の前提となる型の比較に証明無関係性を適用 |
| 4,968,302 | `Complex.cos_bound._proof_1_4` | 認証済み自然数演算を二進の多倍長整数で計算し、一括β・逐次βともに受理 |

標準設定の全体実行は791,405行目の `LinearMap.lflip` で作業量上限に達した。拡張キャッシュだけの実行は855,899行目の `IntermediateField.val` で同じ上限に達した。以下の診断構成では固定 Mathlib の先頭3,961,763行、34,315宣言を公式 Lean `leanchecker --from-export` と ayu の両方で受理した。全体を渡した実行の停止宣言は3,961,764行目の `MvPolynomial.finSuccEquiv_eq`。

```sh
root=/mnt/d96data/scopecheck-arena-20261231
./ayu --wide-caches --wide-cache-bits=20 --cache-failed-equalities \
  --work-budget=8000000 --native-big-nat --checked-conversion-inference \
  --project-before-beta --cache-eta-context-failures --early-proof-comparison --bounded-spine-search \
  --stats "$root/mathlib-59eeb892.ndjson"
```

後半の設定は診断用。既定の作業量上限は100万。再プレイでは、置換・抽象化・持ち上げ・一括置換の作業量を個別に出力する。詳しい再プレイと通過記録は外付けSSDの `profile/` に保存した。

K 縮約と二進の多倍長演算を追加した診断構成では、固定 Mathlib の先頭4,977,168行、41,412宣言を両チェッカーが受理した。全体実行は4,977,169行目の `Real.sin_pos_of_pos_of_le_one._proof_1_3` で再帰深度上限に達した。

接頭辞の SHA-256 は `06796d8385aa69a421257e00c4f7bf3acda0be74e9172b354df8fd40abc20c33`。停止宣言では、自然数除算の繰り返し減算と、実数の加算・累乗の展開が集中した。独立入力 `profile/division-probe/` では `Nat.div 35 7 = 5` を両者が受理した。`Nat.div 30000 7 = 4285` は固定 Lean が受理し、ayu は再帰深度上限で保留した。

```sh
root=/mnt/d96data/scopecheck-arena-20261231
gmp="$root/profile/gmp-dev/extracted/usr"
g++ -std=c++20 -O3 -DNDEBUG -DSCOPECHECK_GMP \
  -I"$gmp/include" -I"$gmp/include/x86_64-linux-gnu" main.cpp \
  "$gmp/lib/x86_64-linux-gnu/libgmpxx.a" "$gmp/lib/x86_64-linux-gnu/libgmp.a" \
  -o "$root/profile/scopecheck-gmp"
"$root/profile/scopecheck-gmp" --stats \
  --wide-caches --wide-cache-bits=20 --cache-failed-equalities --work-budget=8000000 \
  --gmp-nat --checked-conversion-inference --project-before-beta --cache-eta-context-failures \
  --early-proof-comparison --bounded-spine-search --share-comparison-binders \
  --bidirectional-binders --proof-aware-k "$root/mathlib-59eeb892.ndjson"
```

GMP の Ubuntu パッケージ `2:6.3.0+dfsg-5ubuntu2` は外付けSSDに展開した。`verify_conversion.py` を `--gmp` 付きで実行し、K 縮約の正例と反例、指数65,000の累乗を含む二進演算を固定 Lean と照合した。シフト・累乗、桁境界の比較、切り捨て減算、乗算、0除算の正例6件を両者が受理し、結果を変更した反例6件を両者が拒否した。

独立した自然数のテストでは、桁上がりを含む加算、乗算、桁借りとゼロ切り詰めを含む減算、累乗、左シフトの6件を両チェッカーが受理した。各等式の右辺を1増やした6件は両チェッカーが拒否した。`verify_big_naturals.py` は固定 Lean の bin ディレクトリからエクスポートして両方を実行する。

置換を引数ごとに遅らせる試作は、束縛変数、宇宙引数、依存フィールドの正例各1件を受理し、変異反例3件を保留した。公式 Lean は正例3件を受理し、反例3件を拒否した。固定接頭辞の比較では、試作を有効にすると3,120,652行目で作業量上限に達した。基準設定は接頭辞を受理し、単一コアでのプロセス CPU 時間は18.41秒だった。試作は比較用のオプションに留めた。

小規模テスト493件では標準設定で正例258件中195件を受理し、63件を保留。反例235件中149件を拒否し、86件を保留。誤判定は0件だった。

GMP を含む診断構成の同じ493件では、正例201件を受理し、反例152件を拒否した。正例57件、反例83件を保留し、誤判定は0件だった。未定義動作検出付きビルドも同じ内訳だった。11:43の結果との個別照合では、受理済み192件と拒否済み135件を維持した。

段階入力の診断構成では `Init.Prelude` の2,011宣言を完走した。`Init` と `Std` は `UInt8.size_dvd_usizeSize` の再帰深度上限、`Lean` は `UInt32.toUInt64._proof_1` の作業量上限で停止した。

公式ランキングの評価には正例268件、反例235件と、別枠のコーナーケース12件が含まれる。Mathlib の全宣言の完走と Arena の命令数計測は未確認。
[公式順位表・テスト一覧](https://arena.lean-lang.org/) · [公式 Mathlib テスト定義](https://github.com/leanprover/lean-kernel-arena/blob/ea09d69e/tests/mathlib.yaml)

## 2026-12-31 13:30以降の自然数除算

`--native-nat-division` は、入力内の `Nat.div` と `Nat.modCore` を通常どおり型検査してから、それぞれの除数0の分岐、ループの初期値、比較条件、終了分岐、再帰ステップを開いた項で照合する。比較条件と減算は既に認証済みの自然数演算を使う。ループの燃料は被除数の後続元から始まり、正の除数を引くごとに燃料が1つ減る。閉じた引数では、認証後に小整数演算またはGMPの商・余りを使う。

`verify_conversion.py --gmp --division` で、小値の全組、2のべき乗の境界、巨大な商と余り、0除算を含む302等式を固定Leanとayuが受理した。結果を変更した5件は両者が拒否した。型を保ったまま定義またはループを差し替えた3件は、ayuで対象の高速経路が有効にならなかった。ayuの内訳は拒否1件と保留2件。固定Leanは3件を拒否した。

独立入力 `Nat.div 30000 7 = 4285` は標準ビルドに `--native-nat-division` を加えて受理した。GMP 構成の `--retry-binary-inputs` は、通常の数値読み取りで宣言が保留になった場合に、構築子の混じる数値を広く読み取る方式で再試行する。この構成では、`Init` と `Std` が `UInt8.size_dvd_usizeSize` を通過した。新しい停止位置は `Init` の579,038行目と `Std` の556,096行目で、どちらも `Int32.toInt_ofNat_of_lt._proof_1_1` の再帰深度上限。`Lean` は558,444行目の `Lean.PrefixTreeNode` の間接再帰フィールドで停止した。

固定 Mathlib で `--native-nat-division` と `--retry-binary-inputs` を追加した全体実行では、4,977,169行目の `Real.sin_pos_of_pos_of_le_one._proof_1_3` が引き続き最初の保留宣言だった。除算の展開を処理した後に実数の加算・累乗の縮約が残った。先頭4,977,168行、41,412宣言について、除算を有効にした構成と公式Leanの両方で受理を再確認した。ログは外付けSSDの `profile/stage-*-division-retry.log` と `profile/replay-4977169-native-division-*.txt` に保存した。

小規模パック493件の個別照合では、除算の有効化前に受理した正例201件と拒否した反例152件を維持した。正例57件と反例83件を保留し、誤判定は0件。未定義動作検出付きの除算ビルドも同じ判定だった。照合結果は `profile/corpus-native-division-final.json` に保存した。

## 2026-12-31 14:27 の入れ子帰納型と変換

入れ子コンテナのコンストラクタに型引数を代入した後、再帰フィールドの先頭を簡約してから正性を検査する。これにより `Lean.PrefixTreeNode` の依存型引数 `(fun _ => Lean.PrefixTreeNode …) key` を認識できる。単一の非添字付き帰納型は、入れ子の補助リカーサを持つ場合も、全リカーサの型と計算規則を照合した後にコンテナとして登録する。`Lean.Elab.InfoTree` はこの経路で通過した。

`--retry-held-arithmetic` は、通常の検査が深さまたは work の上限に達した宣言を、別の宣言エポックで再検査する。認証済みの自然数演算は可能な範囲で評価し、未決の適用は保存してヘッドと引数を比較する。次の再試行では、検査済みの `Nat → α → α` 型の反復で、実装が `Nat.brecOn` を使い、回数が128以上と確認できたときに、その適用の展開を遅らせる。宇宙引数と型クラス引数も通常の型変換で照合する。再試行で判定できなかった宣言は保留する。

固定Mathlibの全体入力では、4,977,169行目の実数の証明を越え、5,766,055行目の `summable_mul_of_summable_norm'` で型推論の深さ上限に達した。小規模パック493件では正例201件受理・57件保留、反例152件拒否・83件保留。前版とのファイル単位の差分と誤判定は0件だった。ログは外付けSSDの `profile/corpus-checked-iterations-filewise.json`、`profile/stage-mathlib-large-iteration.log`、`profile/replay-mathlib-5766055.txt` に保存した。Mathlib全体の完走とArenaの命令数は未計測。

## 2026-12-31 14:34 の型推論とリテラル

`--retry-iterative-typing` は、深さ上限に達した宣言のアプリケーションと束縛子の検査を明示スタックで再試行する。700段の自然数構築を公式Leanとayuが受理した。最内の自然数を型そのものに差し替えた入力は、公式Leanが拒否し、ayuは保留した。固定Mathlibは `summable_mul_of_summable_norm'` を通過し、6,296,142行目の `continuousMultilinearCurryFin1` で停止した。

`String` リテラルのUTF-8と `ByteArray` リテラルの16進表記は、読み込み後にバイト列で保持する。投影はコンストラクタの署名を検査し、文字列からバイト列、バイト列から配列を作る。空文字列とNULを含むUTF-8の正例2件を公式Leanとayuが受理した。長さまたはバイト値を変えた2件は公式Leanが拒否し、ayuは保留した。リテラル規則の参照先は [固定バージョンのLeanカーネル](https://raw.githubusercontent.com/leanprover/lean4/v4.38.0-rc1/src/kernel/type_checker.cpp)。

### 14:42 の固定入力の結果

| 入力 | 受理済み宣言 | 最初の保留行 | 最初の保留宣言 |
| --- | ---: | ---: | --- |
| Init.Prelude | 2,011 | 完走 | |
| Init | 20,655 | 2,348,369 | `_private.Init.Data.Char.Ordinal.0.Char.succ?_eq._proof_1_11` |
| Std | 52,393 | 5,527,537 | `Std.Tactic.BVDecide.BVExpr.bitblast.goCache._mutual.eq_def` |
| Lean | 56,461 | 5,720,956 | `Std.Tactic.BVDecide.BVExpr.bitblast.goCache._mutual.eq_def` |
| Mathlib | 50,690 | 6,296,142 | `continuousMultilinearCurryFin1` |

Mathlibの先頭6,296,141行は両カーネルが受理した。入力SHA-256は `36084fe80870b7174c043622240b79f24d12d841b1f344a914063d134df038f2`。この範囲には `Subalgebra.algebra'._proof_3` が含まれる。次の停止宣言の依存閉包も公式Leanで受理を確認した。依存閉包のSHA-256は `84faa5114820e5f598f17f9a0d77d70117154ef83174b62595548b42edc9f8ad`。

小規模パック493件は、正例215件受理・43件保留、反例154件拒否・81件保留。前版から正例14件と反例2件が改善し、既存判定の後退と誤判定は0件。`verify_kernel_probes.py` は独立した正例9件の受理と、公式Leanが拒否した変異9件の保留を確認した。ログは外付けSSDの `profile/corpus-literal-typing-filewise.json`、`profile/literal-typing-probes.json`、`profile/stage-*-literal-projection.log` に保存した。

上の段階入力は、GMPビルドをLinuxで次のオプションに固定して検査した。

```sh
ayu --stats --wide-caches --wide-cache-bits=20 --cache-failed-equalities \
  --work-budget=8000000 --gmp-nat --native-nat-division --retry-binary-inputs \
  --retry-held-arithmetic --retry-iterative-typing --checked-conversion-inference \
  --project-before-beta --cache-eta-context-failures --early-proof-comparison \
  --bounded-spine-search --share-comparison-binders --bidirectional-binders --proof-aware-k \
  /mnt/d96data/scopecheck-arena-20261231/mathlib-59eeb892.ndjson
```

### 14:54 の証明型再試行

`--proof-retry-work=16000000` を追加した比較では、通常の検査を8Mのまま行い、上限または未対応の型変換で保留した宣言を逐次β、反復型推論、証明フィールドと証明型の照合で再検査した。`continuousMultilinearCurryFin1` を含む固定の依存閉包15,721宣言を両カーネルが受理した。Mathlibの全体入力では8,441,207行目の `hasDerivAt_integral_of_dominated_loc_of_lip` で保留した。先頭8,441,206行と62,171宣言は両カーネルが受理した。接頭辞のSHA-256は `a06c2dc0b653216a07236946a1b3516b2b1df7c30d930fcdd081706008b1f5df`。

同オプションの小規模パック493件は正例217件受理・41件保留、反例154件拒否・81件保留。8M構成から正例2件が改善し、ファイル単位の後退、誤判定、時間切れは0件だった。独立プローブ18件も入力ハッシュを照合して再検査した。ログは外付けSSDの `profile/corpus-proof-retry-filewise.json`、`profile/probe-proof-retry-diff.json`、`profile/stage-mathlib-proof-retry.log` に保存した。

次に止まる積分の宣言は、依存閉包3,535,348行を公式Leanが受理した。依存閉包のSHA-256は `a2d55bded64cc8c90438b2393afb6c917e7b6bdc57259497d21ec5a097682771`。ayuでは通常の展開とPropを返すフィールド投影を遅らせる方式を比較した。診断用32Mでも保留し、束縛子への代入と式の開き直しが work の過半を占めた。`profile/replay-dominated-integral-32m-*.txt` に記録した。診断用32Mは全体検査の設定に含めていない。

### 2026-12-31 のキャッシュ比較と処理別計測

積分の依存閉包を同じバイナリ、1,048,576スロット、診断用16Mで再プレイした。表のCPU秒は逐次βでの対象宣言、RSSは依存閉包全体を含むプロセス最大値。全構成で判定は保留だった。一括βの内訳とプロセス全体の時間は `profile/replay-integral-cache-*-ways.txt` に保存した。

| 項キャッシュ | 照合衝突 | open work | δ展開 | 対象のCPU秒 | RSS KiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| 直接マップ | 5,122,641 | 7,936,730 | 45,850 | 1.428 | 417,000 |
| 2ウェイ | 5,108,531 | 7,960,823 | 48,373 | 1.703 | 417,024 |
| 4ウェイ | 5,088,861 | 7,939,768 | 48,899 | 1.892 | 416,964 |
| 8ウェイ | 5,139,109 | 7,999,918 | 44,825 | 2.085 | 417,108 |

4ウェイでは衝突が33,780回減ったが、逐次βのCPU時間は0.464秒増えた。キャッシュの命中には宣言エポックと項の演算・引数IDの完全一致を要求する。2・4ウェイの指定は診断対象の再プレイに適用する。

代入キャッシュも同じ容量で比較した。他の検査を終了してから直接マップ、4ウェイ、4ウェイ、直接マップの順で再測定した。逐次βの衝突は4,792,792回から4,744,394回に減った。直接マップのCPU時間は1.451秒と1.453秒、4ウェイは1.521秒と1.500秒だった。すべて保留で、代入の4ウェイ設定は診断専用。ログは `profile/repeat-integral-open-*-ways.txt` に保存した。

`--phase-times` 付きで同じMathlib接頭辞8,441,206行を受理した実行を計測した。CPU時間は読み取り・パース・項構築1.179秒、型変換59.217秒、その他のカーネル処理15.793秒で、合計76.189秒だった。型変換時間には、外側の変換呼び出しから実行した簡約や型推論が含まれる。比較用の `--load-only` は読み込みに1.106 CPU秒を使用し、終了コード2を返した。全体検査の最大RSSは397,008 KiB。ログは `profile/phase-times-mathlib-8441206-*.txt` に保存した。これらはLinux上のCPU時間で、Arenaの命令数は未計測。

固定パック493件と独立プローブ18件で照合したGMPビルドは `profile/scopecheck-20261231`。バイナリのSHA-256は `24ed7e83bd49a9fbecfe77fca183b55ee09728c310c16b6aa495ef8a97d781f9`。再検査は `profile/corpus-scopecheck-20261231.json` と `profile/probe-scopecheck-20261231.json` に記録した。処理別計測は `profile/scopecheck-cache-phases` で実行した。

### 15:36 の型変換の診断

`--diagnose-eq-trace` は、再プレイで最初の `Eq` 同士の比較と最も work を使った比較を記録する。型引数・左辺・右辺に対する比較の work、δ展開、代入、証明型の照合を集計し、到達可能な式DAG、局所変数の型、宇宙式を保存する。出力の `unresolved` と `interrupted` は等価性を確定していない。

積分の停止宣言では、一括βの比較が `Eq` の左辺だけで15,585,670 workを使った。型引数の `ContinuousLinearMap` は同じ項IDで、右辺の比較には到達しなかった。`Eq` の宇宙引数は両側で `succ (max u₂ u₃)` と `max (succ u₂) (succ u₃)` だった。構文比較で定数ヘッドが一致しない場合にも既存の宇宙レベル等価性を調べ、その後に依存引数を先頭から比較する。宇宙レベルが未決なら従来の変換へ戻る。

固定の積分の依存閉包で、一括β・逐次βともに宣言を受理した。再プレイのCPU時間は一括βで約1.00秒から0.025秒、逐次βで約1.56秒から0.022秒に減った。定義の展開順をランク付けした追加試行も受理したものの、δ展開が増えた。比較ログは `profile/replay-integral-eq-*.txt`。時間は局所診断値で、Arenaの計測値ではない。

従来の8変数までの宇宙レベル比較に加え、変数が多い場合は `max` の結合・交換・冪等性とゼロの除去に基づく照合を行う。`imax` の左右と `succ` は保持し、正規化の形が一致した場合に限って等価と判定する。この経路で小規模パックの100変数を含む `level-max-imax.ndjson` を受理した。

宇宙引数の等価性を先に確認する版では、固定Mathlibの積分の宣言を越え、17,353,126行目までの前120,021宣言を検査した。停止したのは衛生的な別名 `Option.recOn._@.Mathlib.Util.CompileInductive.3128836237._hygCtx._hyg.5` だった。その `all` には元の `Option.recOn` が記録されていた。通常定義・定理・不透明定数の `all` は名前インデックスとして検証し、型検査の環境に名前を追加する根拠には使わない。帰納型の相互ブロックは引き続き照合する。[LeanのNDJSON形式](https://lean-lang.org/doc/reference/latest/External-Kernels/)

17,353,126行までの接頭辞を固定Leanが受理した。SHA-256は `6ace6a873c6c22f3d9ac3615b83a98d4c37e507936cecb916b8d6eb909ac3794`。独立プローブでは元グループを保持した定義を両カーネルが受理し、同じメタデータで本体を不正にした入力をayuは保留した。未定義の名前インデックスは両カーネルが拒否した。

### 15:56 の帰納型と自然数の試験

`all` の修正後、固定Mathlibは19,404,493行と133,077宣言を受理し、19,404,494行目の `IsContMDiffRiemannianBundle` で型変換を保留した。公式Leanは停止宣言を含む依存閉包を受理した。ayuの再プレイでは、証明の型を再帰的に照合した場合に受理した。帰納型でこの再試行を行う前に一時項と仮登録を巻き戻し、コンストラクタやリカーサの検査を最初から実行する。

公式Leanも先頭19,404,493行の同じ接頭辞を受理した。SHA-256は `dbc5386adb8ffc064cad96225e1c29f534a99986ec255da05e9f0ee34671720c`。リーマン束の独立した依存閉包は1,797,904行・18,588宣言で、再試行を加えたayuの通常実行と公式Leanがともに受理した。この入力のSHA-256は `a3622d068d40be33c41300b3e84faf125c10be6c542637fccb29955e86757b4d`。

開いた自然数の加算を通常の縮約で処理できない場合、認証済みの `Nat.add` と `Nat.succ` が作る後続元の数をまとめる。後続元の数が一致した場合に、残った基底項を通常の型変換で照合する。`nat-lit-offset.ndjson` が受理に変わり、この変更だけを含めた小規模パックは正例219件受理・39件保留、反例154件拒否・81件保留だった。誤判定と既存判定の後退は0件。

通常の展開と定義の展開順をランク付けした方式を、固定ハッシュの近傍正例4件と変異反例4件で照合した。両方が同じ正例4件を受理し、同じ反例3件を保留し、未定義の名前インデックスを含む反例1件を拒否した。ログは `profile/semantic-universe-delta-order-ab.json`。

### 16:06 の帰納型の引数列と自然数の試験

帰納型で証明型の再試行を行う版は、固定Mathlibの先頭19,722,547行と134,845宣言を検査した。固定Leanも同じ接頭辞を受理した。SHA-256は `280359e8e6563bd0a3ead94c15f51c6b366145350b42daaece442ba06c173ed5`。

19,722,548行目の `CategoryTheory.Presieve.ofArrows` では、帰納型の型が `Presieve X` を通して2個の添字を導入する。既存の型検査が通った型を、引数または最終のSortが構文から得られない場合に限って弱頭正規化する。得られた引数と結果Sortからリカーサの型を再構成し、コンストラクタの型と正性の照合も行う。独立の依存閉包11,695行・311宣言を両カーネルが受理した。SHA-256は `23d42687eb2dd4924e01a94b9e3b9143b6182c29bb4e24cabad92d23322cc8d2`。別の型別名を使った正例も両カーネルが受理し、コンストラクタが異なる型パラメータを返す変異を固定Leanは拒否し、ayuは保留した。

`Nat.shiftRight` は入力内の初期値と1段の再帰式を、認証済みの自然数除算で照合した後に閉じた引数を計算する。固定Leanも巨大シフトの独立正例を受理し、結果を変えた反例を両カーネルが拒否した。GMPの累乗に限り保存する結果の上限を16 Miビットとし、小規模パックの `nat-pow-size.ndjson` と `nat-shift-huge.ndjson` が個別検査で受理に変わった。

ログは外付けSSDの `profile/stage-mathlib-inductive-proof-retry.log`、`profile/reference-prefix-19722547.log`、`profile/stage-presieve-of-arrows.log`、`profile/inductive-telescope-probes.json` に保存した。

### 16:15 の固定Mathlibと入れ子リカーサの再プレイ

帰納型の引数列を弱頭正規化する版では、固定Mathlibの先頭20,844,579行、146,801宣言を受理した。固定Leanも同じ接頭辞を受理した。SHA-256は `203878a4fff45a7d69b2166a10a31101ef74a3d20161adb07b06235c78527034`。次の行は `_private.Lean.Meta.DiscrTree.Basic.0.Lean.Meta.DiscrTree.Trie.weight_lt_of_mem_unfold`。

変換の再プレイでは、主引数が局所変数になっている入れ子リカーサの簡約が残った。コンストラクタから再構成した補助リカーサについて、元の構造体がηを持ち、規則のコンストラクタとフィールド数が一致する場合に限って元の構造体の射影を使う。変換時にも主引数の型をリカーサの型と照合する。停止宣言の依存閉包89,170行・1,397宣言は固定Leanと改修版ayuが受理した。SHA-256は `13a06891ca99dc1304af09ba3cc9c808a6a09913d5d6db3e798ad98955676b77`。[固定Leanカーネルの帰納型検査](https://github.com/leanprover/lean4/blob/v4.38.0-rc1/src/kernel/inductive.cpp)

独立した `PairRose` のη正例は、改修前には射影の型不一致として拒否されていた。改修後は固定Leanとayuが受理した。結果の自然数を変更した反例は固定Leanが拒否し、ayuは保留した。正性を壊した変異とリカーサの計算規則を壊した変異も保留した。改修後の独立プローブ38件のうち、正例19件を受理し、反例19件は拒否2件・保留17件だった。ログは `profile/nested-recursor-eta-probes.json`。

認証済みの開いた乗算・減算では、入力内の定義から確認した再帰式と照合する。乗算の加算順、減算の後続元、同じ基底項のすべてが合う場合に一段の縮約を認める。小規模パックの `nat-lit-open-op.ndjson` を受理した。独立プローブ36件では固定Leanが受理した18件をayuも受理し、固定Leanが拒否した18件をayuは2件拒否・16件保留と判定した。

ログは外付けSSDの `profile/stage-mathlib-inductive-telescope.log`、`profile/reference-prefix-20844579.log`、`profile/replay-discrtree-weight-*.txt`、`profile/stage-discrtree-weight-nested-eta.log`、`profile/open-nat-literals-probes.json` に保存した。

16:24 に集計した入れ子リカーサηの変更前の小規模パック493件では、正例224件受理・34件保留、反例154件拒否・81件保留。誤判定、既存の正判定からの後退、再試行後の時間切れは0件だった。自然数の新しい受理は3件。集計上の残り2件は、同じオプションで旧ビルドも受理することを再確認した。ログは `profile/corpus-open-nat-literals-filewise-final.json` と `profile/ab-*.log`。

Arenaのハーネスは `perf stat` の `instructions` とGNU timeの最大RSSを収集する。作業ホストは `perf_event_paranoid=4` で、利用者権限の `instructions:u` も使用できなかった。診断ログのCPU時間はローカルの値で、現段階でArenaの命令数は取得できていない。[固定版のArena計測コード](https://github.com/leanprover/lean-kernel-arena/blob/ea09d69e/lka.py#L418)

入れ子リカーサηの変更後も、小規模パック493件は同じファイル単位の判定だった。ログは `profile/corpus-nested-eta-filewise.json`。

`--partial-recursor-eta` では、部分適用された構造体またはK型のリカーサについて、残りの束縛を検査済みの型から取り出す。主引数まで適用して簡約できたときにη展開を比較する。固定Leanが受理する `rec-k-partial-eta.ndjson`、`137_etaRecStruct.ndjson`、`138_etaRuleK.ndjson` を受理した。`136_etaCtor.ndjson` は保留だった。入れ子リカーサの計算規則と正性を変えた独立した変異も保留した。このオプションは局所試作用。

### 16:34 の宇宙レベル比較

入れ子リカーサを修正した版と固定Leanは、先頭24,457,603行と161,807宣言を受理した。接頭辞のSHA-256は `830e3b84fded4143da121804312f29bcec6a09d51a481129a1d7ca4487f4e2f6`。次の `RootPairing.Equiv.comp_assoc` では、8変数までの宇宙レベル比較で判定を保留した。

宇宙変数が多い場合は、`imax` の右辺を0と正の値に分けるのに必要な変数だけを場合分けする。各場合では、式を定数と「宇宙変数＋後続元の数」の最大値に変換する。固定した正の変数の最小値は1、固定していない変数の最小値は0として、他の項に常に覆われる定数を除く。分類に必要な変数が8個を超え、既存の式形の照合でも確定しない場合は保留する。

停止宣言の依存閉包132,120行・1,543宣言を、改修版ayuと固定Leanが受理した。SHA-256は `6f41a747f4de34a045ac8dd3774fce0267e9cd12a76753443409974f88ac17b0`。固定Leanを使った生成入力96組では、比較する宇宙式の最大値に6個の独立変数を追加した場合も結果が一致した。ayuは固定Leanが受理した72件を受理し、拒否した24件を保留した。広い宇宙式で `imax` の左右を入れ替えた独立の反例は両カーネルが拒否した。

コンストラクタの部分適用を同時にη展開した試作は、2,325,731行目の `Localization.ind` で深さ上限に達した。これを外したビルドは、同宣言までの20,894宣言を通常構成と `--partial-recursor-eta` 構成の両方で受理した。全体入力の再検査には通常構成を使った。

宇宙比較版の通常構成でも小規模パック493件は正例224件受理・34件保留、反例154件拒否・81件保留で、ファイル単位の判定は維持された。独立プローブ40件では、固定Leanが受理した20件をすべて受理し、固定Leanが拒否した20件は拒否4件・保留16件だった。ログは `profile/corpus-wide-levels-filewise.json` と `profile/wide-levels-probes.json`。

ログは外付けSSDの `profile/stage-mathlib-nested-recursor-eta.log`、`profile/reference-prefix-24457603.log`、`profile/replay-rootpairing-wide-guard-cases.txt`、`profile/wide-guard-cases-probes.json`、`profile/wide-universe-differential/results.json` に保存した。

`--eta-function-results` は、比較対象の関数の型が等しく、最終的な結果の型がηを持つ構造体である場合に、同じ型付き局所変数を両側に適用して結果を比較する。結果の構造体の全フィールドは通常の型変換で照合する。この試作では `128_unitLikePi.ndjson`、`131_unitLikeNested.ndjson`、`136_etaCtor.ndjson` を固定Leanとayuが受理した。近傍の反例7件を固定Leanが拒否し、ayuが保留した。ログは `profile/function-results-*.log`。

宇宙比較版の段階検査では、`Init.Prelude` の68,416行・2,011宣言を完走した。`Init` は32,878宣言を受理し、3,552,799行目の `_private.Init.Data.Nat.Bitwise.Lemmas.0.Nat.trailingZeros_lowWord_eq_mod` で保留した。固定Leanが受理する同宣言の依存閉包は132,540行で、SHA-256は `809561483d6a5d287396f42b92f5af585378cff9abfaa62daa5a6f64953b7cc1`。再プレイでは、ビット積の本体を展開する前に、定義の包みを片側ずつ展開して共通ヘッドを照合すると受理できた。ログは `profile/replay-trailingzeros-*.txt`。

`--retry-extended-lazy-delta` を加えると、通常検査が深さ、work、型変換で保留した宣言をこの展開方式で再検査する。独立した `trailingZeros_lowWord_eq_mod` の依存閉包1,849宣言を通常の入力経路から受理した。ログは `profile/stage-trailingzeros-plain.log` と `profile/stage-trailingzeros-retry.log`。

関数結果ηと遅延展開の再試行を有効にした比較では、`proj-app-lazy-delta.ndjson` を受理した。`unit-like-eta-nested.ndjson` と反例 `proj-applied-struct-bad.ndjson` は作業量上限で保留した。ログは `profile/run-targeted-exp-*.log`。

### 16:54 の固定Mathlibの到達位置

宇宙比較版の通常構成と固定Leanは、固定Mathlibの先頭47,183,830行と320,004宣言を受理した。接頭辞のSHA-256は `56c9aabfe0c459c400920b16ffd9d9b78ceee9fb3916cb2cba9704133f069ab2`。停止宣言は47,183,831行目の `Std.Tactic.BVDecide.EPR.BitVec.toBvPredBool₆₁_eq_of_toSortAux_eq`。ログは `profile/stage-mathlib-wide-levels.log` と `profile/reference-prefix-47183830.log`。この実行はローカル検証で、Arenaの命令数測定には使用していない。

固定Leanは停止宣言の依存閉包21,230行を受理した。SHA-256は `6a44307cea1236d998d29cd3588c1f4cc9279ef712abd35a53b5f05915a2fd5d`。再プレイでは束縛の開き処理が深さ512に達した。適用と関数型の推論を明示スタックにした構成や、弱頭正規化の遅延処理だけでも同じ位置に達した。ログは `profile/replay-epr-bitvec-61-*.txt`。

束縛の開き処理では、深い呼び出しを明示スタックに切り替える。置換先が一定である一回の処理内で、項IDと束縛の深さが同じ部分を再利用する。700段の束縛の外側を参照する正例を両カーネルが受理し、最内の別型の変数へ参照を変えた反例は固定Leanが拒否しayuが保留した。

BitVecの再プレイでは、さらに弱頭正規化の適用列を明示スタックで処理すると、一括β・逐次βの両方で受理した。深さ上限は512のまま、再プレイで観測した最大深さは両方式とも381だった。通常検査でも、深さ上限後の型推論の再試行で両方の明示スタックを使い、停止宣言を含む依存閉包338宣言を受理した。ログは `profile/stage-epr-bitvec-61-open-spines.log`。

同じビルドは、固定Leanが生成する最大64引数のBool・Prop両定理の依存閉包28,147行・407宣言も受理した。固定Leanも受理した。SHA-256は `cacb3577bb9110ad568b9b41804989b01e30ec2dd721eebed4c84ef022f5252a`。全体再検査のビルドは `profile/scopecheck-iterative-open-spines`、バイナリのSHA-256は `efd0febc522da7f75845bec3efd87360957eabdf6c2cdfa94654093c3e3052a0`。

明示スタック版の小規模パック493件では、正例225件受理・33件保留、反例154件拒否・81件保留。`shift-cascade.ndjson` が受理に変わった。誤判定、時間切れ、既存の正判定からの後退は0件。独立プローブ40件は、正例20件受理、反例4件拒否・16件保留を維持した。ログは `profile/corpus-open-spines-filewise.json` と `profile/open-spines-probes.json`。

### 17:13 の固定Mathlibの到達位置

明示スタック版はBitVecの停止宣言を越え、固定Mathlibの先頭49,119,947行と337,160宣言を受理した。49,119,948行目の `_private.Init.Data.Nat.Bitwise.Lemmas.0.Nat.trailingZeros_lowWord_eq_mod` で作業量上限に達した。固定Initから切り出した同宣言の依存閉包には `--retry-extended-lazy-delta` で受理を確認済み。次の全体入力の検査は、この遅延展開の再試行を加えた構成で実行する。ログは `profile/stage-mathlib-open-spines.log` と `profile/stage-mathlib-open-spines-delta.log`。

17:22に、同じ遅延展開の再試行を加えた構成で小規模493件を検査した。正例229件受理・29件保留、反例154件拒否・81件保留。誤判定、時間切れ、既存の正判定からの後退は0件だった。追加受理は `let-fold.ndjson`、`loop-unfolded-once.ndjson`、`proj-app-lazy-delta.ndjson`、`092_andMajorNoWhnf.ndjson` の4件。ログは `profile/corpus-open-spines-delta-filewise.json`。

### 17:39 の全体入力の検査

遅延展開版ayuは `trailingZeros_lowWord_eq_mod` を越え、49,724,329行・339,644宣言を受理した。49,724,330行目の `CategoryTheory.Functor.currying₃_unitIso_hom_app_app_app_app` で作業量上限に達した。切り出した依存閉包75,394行を固定Leanが受理した。SHA-256は `787af2d611732ec2dc104624668f47d2116222a9091524b8d397672139f3f21b`。

固定Lean `4.38.0-rc1` の `leanchecker --from-export` は、固定Mathlibファイル全118,667,316行を受理して終了値0を返した。同一入力の独立照合のログは `profile/reference-mathlib-whole.log`。

### 17:42 の圏論の停止宣言

再プレイの作業量を宇宙式の代入と比較に分けた。一括βでは上限16M workのうち、宇宙比較が14,565,333 work、宇宙の代入と検証が32,255 workだった。`--guard-level-cases` で4〜8変数の比較にも `imax` の右辺だけを場合分けする算法を使い、証明型の照合と組み合わせると宇宙比較は567,745 workに減った。一括β・逐次βの両方で受理した。通常検査の同オプション構成でも依存閉包75,394行・643宣言を受理した。ログは `profile/replay-currying-three-levels-*.txt` と `profile/stage-currying-three-guarded.log`。

宇宙式の差分入力192件で、固定Leanが受理した144件を全件受理し、固定Leanが拒否した48件を保留した。独立プローブ40件も、正例20件受理、反例4件拒否・16件保留を維持した。全体再検査のバイナリは `profile/scopecheck-guarded-levels`、SHA-256は `0f992db1fbf5a7e123ff93419930b95d71458e0cc3cd35921a3d630b85338e99`。

同構成で小規模493件を再検査した。正例229件受理・29件保留、反例154件拒否・81件保留で、すべてのファイルの判定を維持した。ログは `profile/corpus-guarded-levels-filewise.json` と `profile/guarded-levels-probes.json`。

### 17:57 のコンストラクタの型パラメータ

宇宙比較版は圏論の停止宣言を越え、固定Mathlibの先頭52,115,610行・349,617宣言を受理した。52,115,611行目の `CategoryTheory.Cat.FreeReflRel` では、コンストラクタの型パラメータを構文の照合だけで判定できなかった。構文が一致しないときは、入力のパラメータ型が整形式であることを確認し、帰納型側の同じ位置の型と定義上等しいかを通常の型変換で調べる。

修正を加えたayuと固定Leanは、停止宣言を含む依存閉包14,789行・344宣言を受理した。SHA-256は `f5900e881789fd21e0bad4723861a07405466fa306d39f78381a21790446e751`。コンストラクタの型を変更した `ctor-type-lambda.ndjson` はayuが保留した。ログは `profile/stage-mathlib-guarded-levels.log` と `profile/free-refl-rel-*.log`。

### 18:02 の再帰の出現と正性の検査

展開前のコンストラクタ型を走査し、同じブロックの帰納型へのすべての参照で、宇宙引数と束縛された型パラメータの位置を確認する。これにより、定義を展開すると消える参照も検査対象になる。再帰フラグは展開前のフィールドから決め、帰納法の仮定とリカーサの簡約規則には正性を検査した展開後の型を使う。[固定Leanカーネルの帰納型検査](https://github.com/leanprover/lean4/blob/v4.38.0-rc1/src/kernel/inductive.cpp)

独立したエイリアスの正例を両カーネルが受理し、展開で消える参照の型パラメータを変えた反例を固定Leanが拒否、ayuが保留した。独立プローブ42件は正例21件受理、反例4件拒否・17件保留。小規模パックの `055_reduceCtorParam.mk.ndjson`、`118_reduceCtorParamRefl.mk.ndjson`、`119_reduceCtorParamRefl2.mk.ndjson` も受理した。ログは `profile/uniform-inductive-v2-probes.json`。

修正版の `profile/scopecheck-uniform-inductive-v2` で固定Mathlib全体の検査を再開した。バイナリのSHA-256は `72638c741d9d2609406c4d02ab8abd6bead56e5d17cb7235d2234ad1618d1570`。全体検査のログは `profile/stage-mathlib-uniform-inductive-v2.log`。

修正版の小規模493件は、正例232件受理・26件保留、反例154件拒否・81件保留だった。誤判定、時間切れ、既存の正判定からの後退は0件。追加の正例3件は `055_reduceCtorParam.mk.ndjson`、`118_reduceCtorParamRefl.mk.ndjson`、`119_reduceCtorParamRefl2.mk.ndjson`。ログは `profile/corpus-uniform-inductive-v2-filewise.json`。

## 18:10 性能報告

表の倍率は旧CPU時間を新CPU時間で割った値。短縮率は旧CPU時間からの減少率。同じ入力を両構成が最後まで受理した比較を先に示す。測定はLinuxの同一コアで、CPU時間は中央値。18:10の生成入力の再計測は同じバイナリで対象機能の有効・無効を5回ずつ交互に実行した。壁時計には同時に進む全体検査とのコアの待ち時間も含まれる。RSSは各実行の最大RSSの中央値。

| 削った処理 | 入力 | 旧 → 新のCPU時間 | 倍率・短縮率 | 旧 → 新の壁時計 | 旧 → 新のRSS |
|---|---|---:|---:|---:|---:|
| 頻出項レコードの汎用JSON解析 | 直線状の適用列、3,502,204バイト | 20.292 → 11.464 ms | 1.77倍、43.5%短縮 | 80.376 → 48.334 ms | 20,660 → 20,660 KiB |
| 同じ束縛を開く代入の再計算 | 共有された部分式、136,315バイト | 16.564 → 2.152 ms | 7.70倍、87.0%短縮 | 67.462 → 8.301 ms | 23,988 → 23,988 KiB |
| 連続したβ簡約ごとの個別代入 | 固定Mathlib先頭461,789行、5回 | 405.4 → 367.8 ms | 1.10倍、9.3%短縮 | 記録なし | 記録なし |
| 同じ一時式の再生成 | 固定Mathlib先頭461,789行、5回 | 426.7 → 367.8 ms | 1.16倍、13.8%短縮 | 記録なし | 記録なし |
| キャッシュ競合と型変換の失敗結果の再計算 | 固定Mathlib先頭609,597行、3回 | 2.094 → 0.936 s | 2.24倍、55.3%短縮 | 記録なし | 記録なし |
| `imax` の分岐に関係しない宇宙変数の場合分け | 固定Mathlib先頭2,325,731行、3回 | 9.18 → 9.22 s | 0.996倍、0.44%増 | 27.56 → 27.69 s | 162,944 → 162,992 KiB |

上から2行の比較では、それぞれ `--generic-json` と `--no-open-cache` だけを変更した。3行目は逐次βから一括β、4行目は一時式の共有の無効から有効への比較。5行目は必要時にキャッシュを広げる設定から、開始時の拡張キャッシュと同一宣言内の型変換失敗の再利用を併用した設定への比較で、二つの寄与は個別に計測していない。6行目は現行バイナリで `--guard-level-cases` だけを切り替えた。この接頭辞では改善を確認できなかった。ログは `profile/bench-guard-prefix-2325731.tsv`。

| 入力 | SHA-256 |
|---|---|
| 直線状の適用列 | `c6368b939f020fd9f0dda202867e0ad64456bb7a66ffe6f1f20f62a3ad19a073` |
| 共有された部分式 | `76450325e155c6c96f151f9a1fd945f7b463e476b50445a69da51123334b57fa` |
| Mathlib先頭461,789行 | `863143e506fe8b1c1ddca997fb28daac008b808dff2ac90a867cd3628ec5c2c8` |
| Mathlib先頭609,597行 | `65f5bc004dfb6b85c39d122e49cfc242a17a931309a5926b1f1188082a53999c` |
| Mathlib先頭2,325,731行 | `3de79491c7a0ca1e151a990bd90d8a63898a13b74c937f0b469cd5d678919a57` |

生成入力の履歴値は08:42の表に記録した。18:10のサンプルは `profile/bench-current-synthetic.json` に保存した。Mathlib先頭8,441,206行の局所プロファイルでは、受理までのCPU時間76.189秒の内訳は、読込・パース・項構築1.179秒、型変換59.217秒、その他のカーネル処理15.793秒だった。最大RSSは397,008 KiB、入力のSHA-256は `a06c2dc0b653216a07236946a1b3516b2b1df7c30d930fcdd081706008b1f5df`。これは処理別の測定で、変更前後の比較ではない。

| 局所再プレイで削った処理 | 同一入力 | 旧の結果 → 新の結果 | 旧 → 新の対象CPU時間 | 観測したwork |
|---|---|---|---:|---:|
| 宇宙引数を照合してから `Eq` の引数を先に比べ、左辺の定義展開と代入を抑える | 積分の依存閉包3,535,348行 | 上限で保留 → 受理 | 一括β 1.0029 → 0.024590 s、逐次β 1.55924 → 0.022031 s | 一括βの左辺 15,585,670 → 36,129、逐次βの左辺 15,633,053 → 12,945 |
| `imax` の分岐に必要な変数だけを場合分けし、証明型も照合する | 3引数のカリー化の依存閉包75,394行 | 上限で保留 → 受理 | 一括β 0.268234 → 0.125905 s、逐次β 0.255865 → 0.072705 s | 宇宙比較は一括β 14,565,333 → 567,745、逐次β 14,923,230 → 558,763 |

積分の入力のSHA-256は `a2d55bded64cc8c90438b2393afb6c917e7b6bdc57259497d21ec5a097682771`、カリー化は `787af2d611732ec2dc104624668f47d2116222a9091524b8d397672139f3f21b`。再プレイのCPU時間には、依存閉包の読込みと検査が含まれない。旧構成は対象宣言を保留しているため、両構成の受理完了時間の倍率は算出できない。この二つの局所比較では壁時計と変更前後のRSSを記録していない。詳細は `profile/replay-integral-eq-*.txt` と `profile/replay-currying-three-levels-*.txt`。

項キャッシュを直接マップから4ウェイにすると、積分の逐次βで衝突が減った一方、CPUは1.428秒から1.892秒、最大RSSは417,000 KiBから417,008 KiBになった。両構成とも保留し、この設定は採用しなかった。

自然数演算のGMP評価は単項で繰り返していた縮約を、確認済みの定義の商・余り、シフト、後続元の計算に置き換えた。明示スタックは束縛の代入と適用列の処理を深い呼び出しから切り離した。遅延展開は共通の演算ヘッドが現れる前の展開を減らした。これらと、帰納型の型・正性の対応拡張は、旧版が保留した入力を受理するところまで検証した。両版が受理する入力での個別の短縮率、壁時計、RSSは未測定。

ayuの固定Mathlib完走とArenaの順位評価は未達。固定Leanは同じ118,667,316行の入力全体を受理済み。Linuxでは利用者権限の命令数計測を利用できなかったため、命令数による倍率は算出していない。[固定版のArena計測コード](https://github.com/leanprover/lean-kernel-arena/blob/ea09d69e/lka.py#L418)

## 18:17 外部ベースライン

固定Mathlib先頭2,325,731行を、同じLinuxホストのCPU 2で低優先度に固定し、NDJSON読み込みから受理まで3回ずつ交互に測った。入力SHA-256は `3de79491c7a0ca1e151a990bd90d8a63898a13b74c937f0b469cd5d678919a57`。CPU時間はユーザー時間とシステム時間の合計。下表は受理した3回の中央値。計測中も別プロセスのayu全体検査を継続した。

| チェッカー | CPU秒 | 壁時計秒 | 最大RSS（KiB） | 結果 |
|---|---:|---:|---:|---|
| 固定Lean `4.38.0-rc1` の `leanchecker --from-export` | 7.43 | 14.91 | 297,168 | 3回とも受理 |
| ayu `scopecheck-uniform-inductive-v2` | 8.24 | 16.54 | 163,056 | 3回とも受理 |

ayuはこの接頭辞で固定Leanの1.109倍のCPU時間を使い、最大RSSは54.9%。全サンプルは `profile/bench-lean-prefix-2325731.tsv` に保存した。現行版の、同一ファイルを両者が受理した旧版比較では、共通フラグを付けた旧バイナリ `scopecheck-20261231` から現行版へのCPU時間は12.47秒から8.35秒に減少した。1.49倍、33.0%短縮。壁時計は24.97秒から16.74秒、最大RSSは251,836 KiBから163,024 KiB。各3回の中央値で、二つの新しい再試行オプションは両者で無効にした。この行は複数変更をまとめた差分で、各処理の内訳は上の個別測定に示した。ログは `profile/bench-snapshots-prefix-2325731.tsv`。

52,115,610行・349,617宣言まで受理した `scopecheck-guarded-levels` は、次の宣言で保留するまでユーザーCPU 589.54秒、壁時計773.59秒、最大RSS 1,304,192 KiBを使った。固定Mathlib全体は118,667,316行。ログは `profile/stage-mathlib-guarded-levels.log`。

### 18:27 の上位実装とのローカル比較

公開ビルド手順で `lean-meat` の固定コミット `d06de69aa3ba8db4e4be0b826d1610c677e81aea` をビルドした。既設のrustc 1.100.1を使用し、公開プロファイルが857関数中508関数に適合した。比較用バイナリのSHA-256は `2a5cd32ed22b454a11c6af498ca45624dafe9fa3d8d47cded578a1b115c3774f`。3実装とも、入力を読み取り専用にしたネットワークなしの隔離環境で、CPU 2固定・アイドル優先度・物理メモリ上限4 GiB・スワップなしで測定した。GNU timeは隔離内からチェッカー本体を計測した。[公開ビルドと実行の宣言](https://github.com/leanprover/lean-kernel-arena/blob/cb9adefe/checkers/lean-meat.yaml)

| チェッカー | CPU秒 | 壁時計秒 | 最大RSS（KiB） | 結果 |
|---|---:|---:|---:|---|
| lean-meat | 1.68 | 3.37 | 1,303,664 | 3回とも受理 |
| 固定Lean | 7.72 | 15.45 | 283,392 | 3回とも受理 |
| ayu | 8.35 | 24.96 | 163,036 | 3回とも受理 |

入力は上記と同じ先頭2,325,731行。ayuのCPU時間はlean-meatの4.97倍、固定Leanの1.08倍。CPU値は3回の中央値で、壁時計には共有コアで待った時間も含まれる。ログは `profile/bench-external-isolated-prefix-2325731.tsv`。このローカル比較で命令数は未計測。

固定Mathlib先頭8,441,206行（SHA-256 `a06c2dc0b653216a07236946a1b3516b2b1df7c30d930fcdd081706008b1f5df`）は、同じ隔離条件で3実装とも受理した。初回実行はlean-meatがCPU 4.37秒、壁時計8.76秒、最大RSS 2,008,664 KiB、固定Leanが48.69秒、114.09秒、1,077,452 KiB、ayuが48.09秒、73.02秒、395,624 KiB。CPU時間はayuがlean-meatの11.00倍。初回の壁時計は同居していた全体検査の終了をまたぐため、競争力の倍率にはCPU時間のみを使った。ログは `profile/bench-external-isolated-prefix-8441206.tsv`。

2026/12/31 18:51に各3回の測定が揃った。lean-meatの中央値はCPU 4.41秒、壁時計8.79秒、最大RSS 2,008,664 KiB、固定Leanは48.69秒、114.09秒、1,077,452 KiB、ayuは50.13秒、99.87秒、395,544 KiB。ayuのCPU時間はlean-meatの11.37倍。CPUの観測範囲はそれぞれ4.37〜4.51秒、47.13〜49.89秒、48.09〜57.41秒。3実装とも全試行で受理した。

外部比較に使った同じバイナリと8,441,206行を `--phase-times` 付きで再測定した。CPU72.024秒の内訳は読み込み・パース・項構築1.291秒、型変換49.358秒（68.5%）、その他のカーネル処理21.375秒。処理別計測のCPU時間は計測なしの中央値50.13秒と別の実測。50.13秒からlean-meatの2倍の8.82秒へ達するには、総CPUを82.4%減らす必要がある。観測した内訳で型変換の時間を全て省いても31.5%が残るため、型推論や再試行で行う同じ検査の繰り返しも対象にする。ログは `profile/phase-external-scopecheck-prefix-8441206.log`。

Callgrind 3.26.0の利用者領域での実行を確認した。固定Mathlib先頭461,789行ではayuが4,218,565,647、固定Leanが8,742,823,650命令参照を記録し、両者とも受理した。入力SHA-256は上記の461,789行と同じ。lean-meatはCallgrindが見せるCPU命令セットで起動を保留した。ログは `profile/bench-callgrind-prefix-461789.tsv`。Callgrindの命令参照数と、Arenaのハードウェア命令数は別の測定値。

### 18:29 の全体実行の停止

現行版は圏論の `CategoryTheory.Cat.FreeReflRel` を越え、固定Mathlib先頭73,315,466行を受理した。73,315,467行目の `_private.Mathlib.AlgebraicGeometry.IdealSheaf.Subscheme.0.AlgebraicGeometry.Scheme.IdealSheafData.glueDataObjMap_ι` で作業量上限に達し、終了値2を返した。ユーザーCPU 869.38秒、壁時計1481.44秒、最大RSS 2,505,716 KiB。固定Leanは同じ全体入力を受理している。ログは `profile/stage-mathlib-uniform-inductive-v2.log`。

対象宣言を固定Mathlibから再輸出した依存閉包は3,137,035行で、SHA-256は `35e5652b27cdcfce286a8aedf5596dc1fc7849615e54dc22ce6a838ded3c0044`。固定Leanは受理した。ログは `profile/reference-glue-data-obj-map-iota.log`。

### 18:41 の停止宣言の再プレイ

証明型の再帰比較・構造体の証明フィールド照合を有効にし、16M workの範囲で試した。引数比較ごとの探索制限を外した一括βでは、宇宙キャッシュ無効時に宇宙比較12,966,186 workで上限に達し、有効時は1,115 workで宣言を受理した。逐次βでも受理した。対象部分のCPU時間は一括βで0.224546秒（保留）から0.202075秒（受理）、逐次βで0.227361秒（保留）から0.188200秒（受理）。依存閉包の読み込み時間は含まれない。旧方式が保留したため、受理完了時間の倍率は算出していない。ログは `profile/replay-glue-data-obj-map-iota-proof-unbounded.txt` と `profile/replay-glue-data-obj-map-iota-universe-cache-unbounded.txt`。

通常検査の証明型フォールバックに、従来の方式が保留した場合だけ、同じ宣言全体の予算で引数比較ごとの制限を外し、宇宙比較を再利用する試行を追加した。検証で使った既存の宣言全体の予算は16M work。試行ごとに宣言のキャッシュ世代が変わり、失敗は受理に用いない。

実験の `--typed-spine-proofs` は、型の検査を終えた二つの適用で、ヘッドと先行引数の一致を確かめてから、現在の引数の共通の型が命題である場合だけ個々の証明の照合を省く。上記の再プレイとの併用で両β方式が受理し、一括βの対象CPUは0.202075秒から0.126019秒、逐次βは0.188200秒から0.131586秒になった。独立42件では従来と同じ判定。追加の独立入力では、同じ命題の証明を替えた正例2件を両カーネルが受理し、先行する自然数または命題を替えた2件は固定Leanが拒否し、ayuは保留した。公式小規模パックへの常時適用の初回試行では正例に時間切れが出たため、通常の全体検査設定には加えていない。ログは `profile/replay-glue-data-obj-map-iota-universe-cache-typed.txt`、`profile/typed-spine-independent/results.tsv` と `profile/corpus-experiment-typed-spine-proofs-filewise.json`。

ηの文脈内で保留した比較を読み直すとき、呼び元にもη探索で保留したことが伝わるよう修正した。宣言・比較対象・比較モード・ηの先祖列が同じ場合に限って再利用する `--stable-eta-contexts` も試した。停止宣言の受理には至らず、通常の全体検査設定には加えていない。

### 18:51 の査読後の検証

固定Mathlib全体の帰納型7,542ブロック、7,575族、10,822コンストラクタを読み取り専用で走査した。ブロックの相互型数の最大は12、パラメータ数は28、添字数は7、族あたりコンストラクタ数は64、入れ子数は9、コンストラクタあたりフィールド数は53で、この六つの個数上限を超えた入力は0件だった。型・正性・リカーサ規則は通常検査で照合する。ログは `profile/mathlib-inductive-bounds-20261231.txt`。

ηの循環を止めたフレームを追跡し、呼び元ですでに活動中だったηフレームに依存する比較の失敗を宣言全体のキャッシュから除外した。再プレイで宇宙キャッシュと制限なしの引数比較を併用すると、`glueDataObjMap_ι` は一括β・逐次βの双方で受理した。対象CPUは0.006798秒・0.008343秒、型変換は8,597・8,014 work。変更前の同じ設定はそれぞれ16M workで保留していたため、受理完了時間の倍率は算出できない。ログは `profile/replay-glue-data-obj-map-iota-matrix.txt` と `profile/replay-glue-data-obj-map-iota-dependencies-matrix.txt`。

再プレイ用ソースを `profile/source-snapshots/conversion-matrix-20261231T1847.tar` に保存した。SHA-256は `d47ba470342d9709a8354ccf50d1fb29f47f8a43924ee45814b8d7ac69f94f7f`。

### 通常検査と採点対象の進捗

η循環の依存追跡を証明型フォールバックに組み込んだバイナリは、`glueDataObjMap_ι` の依存閉包3,137,035行・21,554宣言を通常検査で受理した。CPU 26.75秒、壁時計26.76秒、最大RSS 247,088 KiB。標準構成の小規模493件は正例232件受理・26件保留、反例154件拒否・81件保留、誤判定・時間切れ・既存の正判定の退行は0件だった。固定Mathlib全体の再検査を開始した。ログは `profile/stage-glue-data-obj-map-iota-proof-eta-tracked.log`、`profile/corpus-proof-eta-tracked-filewise.json` と `profile/stage-mathlib-proof-eta-tracked.log`。

使用したバイナリのSHA-256は `8b68a4e74a06bd92fafacc8cf1c5fe64bf03ec2f96e30bc8c784745a7a43e7a7`、対応ソース `profile/source-snapshots/proof-eta-tracked-20261231.tar` は `d9874e45daeb652e207a7d8fe26c9dabfe83bf74d6ff1d8d761831503b744f83`。

公式スナップショット `cb9adefe` の採点対象は正例268件、反例235件。小規模パックの全493件はSHAが対応し、差分の採点対象は追加正例10件。追加の `perf/grind-ring-5` は公開SHAの入力を固定Leanとayuが受理した。`perf/unit-like-eta-fail` は公開SHAが一致し固定Leanは受理、ayuは261,175行目で深さ上限による保留だった。採点外12件も公開SHAへの一致を確認し、ayuは受理3・拒否3・保留6だった。ログは `profile/arena-perf-cb9adefe/verdicts.tsv` と `profile/arena-corner-cb9adefe/verdicts-proof-eta-tracked.tsv`。

明示スタックの再試行では、展開前の比較が深さ上限に達した場合にも、残りの同じ作業予算で簡約を続ける。この修正で `perf/unit-like-eta-fail` の261,175行・35宣言を通常検査で受理した。最大深さは512、CPUは0.21秒、壁時計0.71秒、最大RSS 109,816 KiB。結論の自然数を1に差し替えた変異は、固定Leanが拒否しayuが保留した。変異入力のSHA-256は `bc90321ebde16f3e7cede00b8e314602e35b2c2f36feb85efa17f96605a4c68a`。ログは `profile/arena-perf-cb9adefe/stage-unit-like-eta-fail-depth-congruence.log` と同ディレクトリの変異ログ。

### 代入・型変換の試作と再試行の実測

`--beta-closures` は一括βの本体を式IDと束縛環境で保持し、弱頭簡約で必要になった変数の値を引いて、残った式と引数だけを実体化する試作。独立46件の判定は一致した。固定Mathlib先頭2,325,731行の各3回のCPU中央値は8.12秒から8.51秒に増え、一時項キャッシュの再利用回数は32,022,916回から37,108,654回に増えた。段階的δ展開、閉じた単相の入力式の型を宣言間で保持する方式、βの遅延代入を同一の先頭461,789行で比較すると、基準0.68秒に対して各0.69秒、0.72秒、0.70秒だった。段階的δ展開では独立正例 `natSubStep-valid` が保留に変わった。3つとも全体検査の設定から外して比較用に残した。ログは `profile/bench-beta-closures-prefix-2325731.tsv`、`profile/bench-conversion-prototypes-prefix-461789.tsv` と `profile/conversion-prototypes-probes.tsv`。

`--check-attempts` で固定Mathlib先頭8,441,206行を受理した際、通常の宣言本体の成功は61,082回、途中で保留または拒否した試行は5,783回だった。成功した本体検査はCPU38.750秒、失敗した本体検査は31.913秒。失敗試行の作業量は500,289,260 work。標準の手順は59,823件を受理し、証明フィールド照合を使う手順では一括βが1,085件、逐次βが1件を受理した。計測全体のCPUは72.159秒。ログは `profile/phase-attempts-scopecheck-prefix-8441206.log`。

同じバイナリ・同じ入力の処理別計測で、証明フィールド照合を初手に置くとCPU57.388秒、再帰的な証明型比較も初手に置くと39.113秒で、両構成とも受理した。基準の72.159秒から合わせて45.8%減り、途中で失敗した試行は5,783回から59回、失敗試行のCPUは31.913秒から5.697秒に減った。最大RSSは基準395,904 KiB、両方式を初手で使う構成261,084 KiB。この比較は計測を有効にした各1回。ログは `profile/phase-attempts-scopecheck-prefix-8441206-fields.log` と `profile/phase-attempts-scopecheck-prefix-8441206-fields-recursive.log`。

`--prefer-proof-conversion` は通常の宣言本体で両方の証明比較を最初に試し、保留または拒否したときに従来の試行順で検査し直す。8,441,206行の入力を処理別タイマーなしで受理し、試作の初回CPUは31.40秒だった。同じバイナリの対照試行は共有コアで壁時間上限に達したため、この比較の受理完了時間の倍率は算出していない。ログは `profile/bench-preferred-proofs-prefix-8441206.tsv`。

固定461,789行で同じ試作バイナリをCallgrindで計測した命令参照数は、基準4,276,841,763、閉じた入力の型再利用4,263,229,036、段階的δ展開4,391,391,522、βの遅延代入4,408,947,335。全試行で受理した。ログは `profile/bench-callgrind-prototypes-prefix-461789.tsv`。

深さ上限に達した比較から簡約へ戻る方式を、従来の試行を終えても深さで保留する宣言の追加試行に限った。個別再検査は `unit-like-eta-fail` と `proj-app-lazy-delta` が受理、結果を変えた変異と既存の `magma-list-pair-n7`、`magma-string-pair-n9` が保留で完了した。採点外の `--diagnose-on-decline` を付けると、最初に保留した通常の宣言を、同じチェック済み依存環境と同じ入力上で再プレイする。環境には検査済みの宣言だけが含まれ、終了値2は保留を表す。ログは `profile/controlled-depth-targets.tsv` と `profile/diagnose-on-decline-gate-bad.log`。

### 19:36 の同一実行内の区間計測

`--phase-checkpoint=N` を複数指定すると、各行までの累積CPU、処理別work、試行回数を出力する。固定Mathlib先頭8,441,206行の実行中に、同じファイルの先頭2,325,731行のSHAを確認し、両境界の値を採った。全体検査を実行するCPU 2と別の物理コアを使い、CPU 8とSMT兄弟のCPU 24が計測開始前に空いていることを確認した。両構成とも受理した。

| 測定区間・項目 | 従来 | 証明比較を先に試す版 |
|---|---:|---:|
| 1〜2,325,731行のCPU秒 | 8.788 | 6.575 |
| 2,325,732〜8,441,206行のCPU秒 | 52.771 | 22.823 |
| 後半区間の読込・項構築CPU秒 | 0.873 | 0.866 |
| 後半区間の型変換CPU秒 | 39.994 | 12.647 |
| 後半区間のその他のカーネルCPU秒 | 11.904 | 9.310 |
| 後半区間の束縛を開く処理と一括置換のwork | 576,420,087 | 225,658,111 |
| 後半区間の型推論work | 23,708,818 | 18,417,771 |
| 後半区間の途中で失敗した本体検査 | 4,881回 | 80回 |
| 後半区間の途中で失敗した本体検査のCPU秒 | 26.130 | 1.666 |

後半区間では型変換と失敗した宣言の再試行の減少が大きかった。失敗した本体検査のCPUは処理別CPUと重なっている。ログは `profile/phase-checkpoints-cpu8-base.log` と `profile/phase-checkpoints-cpu8-preferred.log`。

証明比較を先にする版と深さの再試行を限定した構成で、公式小規模493件は正例232件受理・26件保留、反例154件拒否・81件保留。誤判定、退行、時間切れは0件だった。ログは `profile/corpus-bounded-preferred-filewise.json`。

2026/12/31 19:38に、固定Mathlib全体を検査している `scopecheck-proof-eta-tracked` が `glueDataObjMap_ι` を越え、74,000,000行・458,095宣言を受理した。この全体実行は証明比較の優先試行を追加する前の構成。ログは `profile/stage-mathlib-proof-eta-tracked.log`。

### 19:44 の空き物理コアでの外部比較

固定Mathlib先頭8,441,206行をCPU 8で1実装ずつ交互に各3回測定し、全試行で受理した。二つのayu構成は同じバイナリ。表は読み込みから受理までのタイマーのみで測った中央値。メモリ列は待機プロセスも含む実行枠の `memory.peak` で、プロセス単体の最大RSSも併記した。全試行でメモリ制限イベントは0件。ログは `profile/bench-cpu8-prefix-8441206.tsv`。

| チェッカー | CPU秒 | 壁時計秒 | 最大RSS（KiB） | 実行枠メモリピーク（バイト） |
|---|---:|---:|---:|---:|
| ayu 従来 | 51.11 | 51.12 | 396,516 | 405,811,200 |
| ayu 証明比較優先 | 22.57 | 22.57 | 261,428 | 267,038,720 |
| 固定Lean | 47.25 | 47.26 | 1,077,760 | 969,334,784 |
| lean-meat | 4.24 | 4.24 | 2,008,660 | 2,059,812,864 |

ayuのCPU時間は同じバイナリの従来設定から55.84%減った。改善後のCPU時間は同じ接頭辞でlean-meatの5.32倍。

### 19:47 の束縛を閉じる処理

証明型を再試行する構成は全体の75,800,411行まで受理し、75,800,412行目の `Algebra.Smooth.exists_subalgebra_fg` で作業量上限に達した。ユーザーCPU 1,081.05秒、壁時計2,591.94秒、最大RSS 2,505,860 KiB。依存閉包1,906,669行（SHA-256 `d42d7dc8de6ebd8ce21a85805d052ebff4a097032a2db96c92419495a2983e29`）を固定Leanは受理した。ログは `profile/stage-mathlib-proof-eta-tracked.log` と `profile/reference-smooth-exists-subalgebra-fg.log`。

同じ宣言内で、対象の式・捕捉する局所変数・束縛の深さ・宣言世代が一致する場合に、束縛を閉じた結果を再利用する `--close-cache` を追加した。同一依存閉包の再プレイで、一括βの閉じる作業は14,899,657 workから4,521、逐次βは15,271,124から4,523になり、両方とも保留から受理に変わった。通常検査でも受理し、公式小規模493件は既存判定を全件維持した。正例232件受理・26件保留、反例154件拒否・81件保留。誤判定・時間切れは0件。ログは `profile/replay-smooth-preserved-close-{base,close}.log`、`profile/smooth-exists-subalgebra-fg-close-run.log` と `profile/corpus-close-cache-filewise.json`。全体検査を証明比較優先と `--close-cache` を有効にして再開した。

全体再検査のバイナリSHA-256は `b09fc6532607ecbbf984a20f17610e61a4428e7d9548892b9b2a8efa6e7651f0`。ログは `profile/stage-mathlib-close-cache.log`。

`--fused-beta-substitution` は、定義本体の宇宙引数の具体化と、β簡約で束縛を開く置換を同じ走査で処理する試作。型や局所変数の文脈を変えた反例を含む独立50件の判定は基準と一致した。固定Mathlib先頭2,325,731行の各3回のCPU中央値は4.61秒から4.56秒。一時項の再利用数は21,788,611から21,416,021。ログは `profile/bench-fused-substitution-prefix-2325731.tsv` と `profile/fused-substitution-probes.tsv`。

### 20:04 の遅延簡約の再試行

証明比較優先と束縛を閉じるキャッシュを使った全体検査は86,294,428行を受理した。86,294,429行目の `_private.Mathlib.NumberTheory.ModularForms.LevelOne.DimensionFormula.0.ModularForm.E₆_qExpansion_coeff_one._proof_1_1` で深さ上限512に達した。ユーザーCPU 658.93秒、システムCPU 2.19秒、壁時計661.20秒、最大RSS 2,505,860 KiB。ログは `profile/stage-mathlib-close-cache.log`。

このBernoulli数の証明を固定環境から輸出した依存閉包は179,468行・2,485宣言、SHA-256は `bc90e427a7065d10f7be25abd7b18bfebdc0e733b74ae8ffc70a53c6fa13b1b4`。固定Leanは受理。逐次βと局所文脈を保った遅延WHNFの再プレイも、1,934,527 work、最大深さ401で受理した。`--retry-scoped-whnf` は深さで保留した宣言に限り、この方式を既存の作業予算で試す。通常検査も受理し、延期して再開した簡約は311件だった。結論の有理数を変えた入力は固定Leanが拒否し、ayuは保留した。SHA-256は `3d2adfbedbf543891761c4019504a7ec223ebd88c473e6b5024912f9a11065c1`。

遅延WHNFの結果の局所変数範囲を確認する保護を加えて独立54件を実行し、正例の受理と、深い変異を含む反例の拒否または保留を照合した。全体再検査に使った保護追加前のバイナリでも公式小規模493件の判定を全件維持した。ログは `profile/scoped-guarded-probes.tsv`、`profile/corpus-scoped-mathlib-filewise.json`、`profile/stage-mathlib-scoped.log`。

公式SHAに一致するInitとStdは、それぞれ4,571,371行目と9,834,674行目の同じ有限判定で保留した。停止宣言は `String.fromUTF8Lossy_surrogate_append` の内部証明。依存閉包136,303行は固定Leanが受理した。診断用の64M workでは両β方式が受理し、弱頭簡約の途中結果を再利用すると一括βの代入workが25,109,029から17,358,121に減った。通常検査の予算は既存設定のまま。ログは `profile/arena-core-cb9adefe/`。

試作の `--beta-iota-branch` は、検査済みのnullaryコンストラクタのリカーサ規則が引数一つをそのまま返す場合に、選んだ引数だけを代入する。独立54件で基準との判定差は0件。固定Mathlib先頭2,325,731行の各3回のCPU中央値は従来4.64秒、試作4.63秒。Initの有限判定では `--whnf-path-cache` と併用した診断で、一括βの総workが50,417,294から29,974,432に減った。通常検査の構成から分けた試作。ログは `profile/beta-iota-branch-probes.tsv`、`profile/bench-beta-iota-branch-prefix-2325731.tsv`、`profile/replay-init-surrogate-iota-branch-path.log`。

遅延簡約の再試行を使った全体検査はE₆の係数証明を越え、89,242,809行を検査した。89,242,810行の `_private.Init.Data.String.Lemmas.Lossy.0.String.fromUTF8Lossy_surrogate_append._proof_1_10` で深さ上限に到達した。CPU 752.62秒、壁時計752.71秒、最大RSS 2,505,936 KiB。固定InitとStdでも同じ宣言が最初の停止点だった。ログは `profile/stage-mathlib-scoped.log`。

このUTF-8の有限判定を含む136,303行の依存閉包のSHA-256は `64b8b3c28aea342e62829b470da146bcba96fca59348eba03849bdccebfe9103`。逐次β・スコープ付きWHNF・簡約経路のキャッシュを併用した再プレイは22,869,407 workで完了した。`--scoped-retry-work=24000000` は、深さまたは作業量で既存の検査経路が保留したときに限り、この組み合わせを試す。通常の8,000,000 work、証明再試行の16,000,000 work、深さ512は維持した。依存閉包を固定Leanとayuが受理し、ayuはCPU 15.90秒、壁時計15.91秒、最大RSS 413,624 KiBだった。証明本体を保って結論だけを否定した反例を固定Leanは拒否し、ayuは保留した。反例のSHA-256は `0d9e7c46e4bd9cc5a1eeb3ced25bdefec028740b33ae3b7164aaac3bbb2418bf`。

同じバイナリで固定Initの全入力を受理した。InitのSHA-256は `08ba5bcf28eed731b5861392c6e13b1a35f1ffef94d1f1872230b3f895636883`。CPU 133.89秒、壁時計133.91秒、最大RSS 437,432 KiB。小規模493件は正例234件受理・24件保留、反例154件拒否・81件保留。20秒で打ち切った正例2件は同一構成で個別に再実行し、全件を照合した。`magma-list-pair-n7` と `magma-string-pair-n9` が保留から受理に変わり、誤判定と既存判定の退行は0件だった。固定Mathlib全体も同構成で再検査を開始した。バイナリSHA-256は `57a1ff7b2a7e0aa2769d845c8c94c81f2fb17ce5d969ed12d1cf58fc4e9c6233`。ログは `profile/arena-core-cb9adefe/init.finite-retry.log`、`profile/corpus-finite-retry-verified.json`、`profile/stage-mathlib-finite-retry-corrected.log`。

固定Stdの全入力も同じバイナリが受理した。SHA-256は `8eb5251da0805458e36a54e08f2f44404dbe969809aa1dee4bdb1029c7bd1b59`。CPU 187.08秒、壁時計187.11秒、最大RSS 716,912 KiB。ログは `profile/arena-core-cb9adefe/std.finite-retry.log`。

独自の代入命令列も試した。構文上閉じた値を同じ入力式へ何度も代入する場合に、束縛の深さを解決した最大64命令の列を作り、残る項だけを後順で組み立てる。同じバイナリの有効・無効を各3回比較し、固定Mathlib先頭2,325,731行はCPU中央値が4.74秒から4.73秒、8,441,206行は21.71秒から21.19秒だった。後者の最大RSS中央値は263,156 KiBから263,528 KiB。全試行で受理したが、競争力の目標に対して短縮が小さく、試作の構成で計測を終えた。ログは `profile/substitution-programs/prefix-{2325731,8441206}.tsv`、ソースは `profile/source-snapshots/substitution-programs-1b7bf70.tar`（SHA-256 `5132c151e43977e863e7bca0f5d00fa65dbff4146b59142edd3d2f50e3a33514`）。

### 固定Mathlibの96,218,747行目と宣言別の計測

同じ構成の全体検査はUTF-8の停止点を越え、96,218,746行まで受理した。次の停止宣言は `_private.Mathlib.AlgebraicGeometry.EllipticCurve.Affine.AddSubMap.0.WeierstrassCurve.Affine.Point.sym2x_add_sub_eq_addSubMap_sym2x._proof_1_12`。CPU 787.76秒、壁時計787.83秒、最大RSS 2,505,840 KiB。固定Leanとayuは独立依存閉包224,781行を受理した。SHA-256は `20bc76a48467535d56fff6d62f6b03004081e9eff41baa566828484d7c664bd9`。

自然数の両シフトを全体環境と同様に検査済みにした依存閉包（SHA-256 `b1ac033991ae69981b85596ee09b2b901d7c1165db3186ecaae0e6fd4428968f`）では、局所文脈付き遅延WHNFとその簡約経路キャッシュを使うと、逐次βと一括βの両方が受理した。最大深さは両方404で、対象宣言のCPUは逐次0.505秒、一括0.372秒。作業量を指定したスコープ付き再試行では、逐次βが保留した場合に一括βも独立した同じ上限で試す。小規模493件の判定は全件維持した。ログは `profile/add-sub-map-sym2x-natives-replay.log`、`profile/corpus-scoped-both-filewise.json` と `profile/stage-mathlib-scoped-both.log`。

`--declaration-times` は受理した宣言をCPU時間で並べ、上位件数の累積時間を出力する。固定Mathlib先頭19,404,493行・133,077宣言（SHA-256 `dbc5386adb8ffc064cad96225e1c29f534a99986ec255da05e9f0ee34671720c`）の処理別計測では、プロセスCPU92.01秒のうち上位1件は3.5%、10件は16.9%、100件は27.2%、1,000件は39.8%だった。最上位は `exists_continuousLinearEquiv_fderivWithin_symm_eq` の3.177秒。処理別CPUは読込と項構築2.75秒、型変換58.22秒、その他のカーネル処理31.04秒。workは `open` 539.1M、`batch_substitute` 620.6M、宇宙の代入と検証209.1M、`infer` 57.7Mだった。8,441,206行に宣言別タイマーだけを付けたCPUは21.59秒と22.89秒、外した場合は21.54秒と21.45秒。ログは `profile/declaration-times/`。

先頭8,441,206行で `--open-sites` を使うと、単項代入の178.03M workのうち、適用の型推論が93.77M、束縛子の検査・推論が65.25M、変換からの直接呼び出しが7.14M、簡約からの直接呼び出しが10.52M、その他が1.36Mだった。適用の集計には検査済み部分項の型取得も含む。ログは `profile/open-sites-8441206.log`。

`--batch-open-after=64` は、一回の多項代入で複合節を64件訪ねた後、その演算内で残りの共有部分をメモ化する。`--fused-open-cache` を併用すると宇宙引数との融合代入も計測でき、通常の代入とはキャッシュ照合を分ける。固定先頭2,325,731行の各2回のCPU中央値は、無効4.64秒、常時4.62秒、64節後4.58秒。融合のみは4.86秒、融合と適応キャッシュは4.95秒。独立42件は各構成で正例21件受理、反例4件拒否・17件保留で一致した。通常の全体検査は既存の設定で行った。ログは `profile/adaptive-batch-open/`。

`--batch-infer-application` は、3引数以上の適用で関数型の残りを毎回実体化せず、各引数の領域型を必要な時点で具体化する。残りの型が構文上のPiでなくなった時点と最終結果で、それまでの引数をまとめて代入する。固定先頭8,441,206行で交互に各3回計測し、全試行で受理した。CPU中央値は21.38秒から19.12秒（10.6%短縮）、壁時計は21.38秒から19.13秒、最大RSSは262,832 KiBから262,000 KiB。別の処理別計測で通常の適用推論の単項代入workは65.67Mから7.14M、単項代入全体は178.03Mから120.56Mへ減った。一括代入workは122.92Mから192.98Mに増えた。依存する引数の正例は両カーネルが受理し、先行引数を差し替えた反例は固定Leanが拒否、ayuが保留した。ログは `profile/batch-infer-application/`。

適用列の変更前後を固定先頭461,789行（SHA-256 `863143e506fe8b1c1ddca997fb28daac008b808dff2ac90a867cd3628ec5c2c8`）でCallgrind計測し、両構成で受理した。命令参照数は4,298,912,852から4,226,831,258（1.7%減）。この値は短い入力の計測で、Arenaの命令数とは測定方式も異なる。ログは `profile/batch-infer-application/callgrind-*`。

先頭8,441,206行の閉じた入力型キャッシュでは、12,859件の入力式の型を保存し、183,675回再利用した。結果型自体は閉じていたが、一時領域にあるため保存しなかった推論は754,363回。これは成功した宣言内の推論回数で、相異なる入力式の件数ではない。ログは `profile/persistent-type-counts-prefix-8441206.log`。

`--profile-closed-input-types` は、成功した宣言で閉じた単相の入力式から求めた閉じた一時型を、入力式IDで集計する。先頭8,441,206行では117,832個の入力式を観測し、612,031回が別の宣言で再登場した。直前の観測からの環境登録数は32以下が365,163回、33〜1,024が166,570回、1,025以上が80,298回。初出時の一時項・宇宙項・宇宙引数の生データは計44,433,968バイトで、異なる入力式間での共有と索引の費用は含まない。再訪推論の包括CPUは4.395秒で、入れ子呼び出しの時間が重複する。ログは `profile/compat-profile/closed-input-profile-8441206.log`。

入力に残る項・宇宙だけを参照する一時型を、最大8命令の組み立て列として宣言成功後に保存する試作も比較した。2,325,731行で5,523件を保存し17,508回再利用した。各2回のCPU中央値は基準4.64秒、組み立て列4.66秒で、試作のままとした。ログは `profile/type-templates-and-legacy/prefix-2325731.tsv`、ソースのSHA-256は `8bb8f3df19e239ec002da1082afbf0d309434d43141d433cb49245c9ef2adf26`。

ラムダ検査の束縛子列にも遅延代入を試した。固定先頭2,325,731行の各2回では、CPU中央値が基準4.94秒、ラムダ側の試作10.96秒、適用列との併用10.44秒だった。全試行で受理した。ラムダ側は速度が悪化したため採用を見送った。ログは `profile/batch-check-binders/`、ソースのSHA-256は `14f0c06690c61938cacd290b5988171cbc2a27e3a8c0d22cf7d72aaa2b67992f`。

### 固定Mathlibの完走

一括βをスコープ付き再試行に足した構成で、96,218,747行目の停止点を越え、全118,667,316行・820,355宣言を受理した。終了値0。ユーザーCPU 938.49秒、システムCPU 2.80秒、壁時計941.38秒、最大RSS 2,505,932 KiB。バイナリのSHA-256は `c923e4e597f179c0b1cc745642cdbdf03fa5497916cfb5e2f488f653433832c0`。公式固定Leanも同じSHA-256の全入力を受理した。ログは `profile/stage-mathlib-scoped-both.log` と `profile/reference-mathlib-whole.log`。

同じLinuxホストのCPU 2で同じSHA-256の全入力を、順位表3位のlean-meat `d06de69aa3ba8db4e4be0b826d1610c677e81aea` の公開実行方法で測定した。lean-meatはCPU 60.79秒、壁時計60.80秒、最大RSS 14,192,920 KiBで受理し、15 GiBの実行枠でメモリ制限イベントは0件。ayuの完走版は同じコアの実行でCPU 941.29秒だった（約15.5倍）。それぞれ1回の実測で、ayuは12 GiBの仮想メモリ上限を使った。ログは `profile/whole-external-cpu2/`。[lean-meatの公式Mathlib結果](https://arena.lean-lang.org/run/lean-meat/mathlib/)

適用列を最適化したayu `f6afc72` も、lean-meatと同じ15 GiBの実行枠と同じコアで全入力を受理した。CPU 986.40秒、壁時計986.50秒、最大RSS 2,509,580 KiB。lean-meatと同条件の全体比較では約16.2倍、ayuの完走基準版に対しては約4.8%の増加だった。固定844万行では速かったが、全体では一時項キャッシュの再利用が6,497,934,367回から13,710,885,152回に増えた。標準の検査構成への採用は見送った。小規模493件の判定は維持され、追加正例 `grind-ring-5` と `unit-like-eta-fail` も受理した。ログは `profile/whole-external-cpu2/scopecheck-telescope.*`。

`--track-eta-dependencies --stable-eta-contexts` を加えた構成では、比較の失敗が呼び出し元のηの照合に依存するかを追跡し、同じ照合の経路で結果を再利用する。同じ15 GiBの実行枠・CPU 2・固定入力で全118,667,316行を受理した。CPU 870.63秒、壁時計870.74秒、最大RSS 2,505,648 KiB。基準から7.5%短縮し、lean-meatと同条件では約14.3倍。ηの循環による比較の打ち切り回数は126,308,825回から133,814回に減った。小規模493件は既存判定を全件維持し、追加正例 `grind-ring-5` と `unit-like-eta-fail` を受理した。ログは `profile/whole-external-cpu2/scopecheck-eta.*`。

追加の公式正例Reachabilityは、lean4export 3.1.0の環境で生成し公開SHA-256 `31d06d90f2cd6037bb03f98c771304b0530132be514ea1c63b31f3c975fda065` に一致した。ayuは160行目の旧形式の帰納型宣言で保留した。固定Mathlibの完走と、採点対象503件の全件判定は別の進捗。ログは `profile/arena-reachability-cb9adefe/check.log`。[公式Reachabilityテスト](https://arena.lean-lang.org/test/reachability/)

`--legacy-inductives` は3.1.0形式の帰納型・商型について、旧形式の署名、消去条件、リカーサの規則を組み立て直して照合する。公式Reachabilityは338,705行まで通過し、338,706行の `Bench.Arena.path_reachable._proof_1` で作業量上限に達した。最初の旧リカーサから規則を1つ削除した変異は拒否した。ログは `profile/shared-telescope-and-reachability/`。[Lean 4.34.1の帰納型規則](https://github.com/leanprover/lean4/blob/v4.34.1/src/kernel/inductive.cpp) · [同版の商型署名](https://github.com/leanprover/lean4/blob/v4.34.1/src/kernel/quot.cpp)

Arena起動経路で再検査した公式Reachabilityも、同じ338,706行で保留した。初回は深さ上限、反復代入を使った再検査は作業量上限だった。2回を含むCPU時間は35.36秒、最大RSSは414,476 KiB。ログは `profile/arena-entrypoint/reachability.*`。

`--direct-iota` は、規則の型と右辺を検査した添字なしのリカーサで、対応する分岐にコンストラクタのフィールドと同じリカーサへの再帰呼び出しを直接渡す。高階の再帰や相互再帰で呼び出す型が変わる場合は、検査済みの右辺を代入する既存経路を使う。Rustの `--rust-level-forms` は、非負整数の宇宙レベルを最大値と後続からなる式として比較する。条件付きの `imax` は既存の判定に委ねる。独立48件の照合を通過し、宇宙の係数を変えた反例と再帰フィールドの結果を差し替えた反例を固定Leanとayuが拒否した。固定先頭2,325,731行の各2回では、基準4.64秒、両方式の併用4.62秒。採点用の構成には加えていない。ログは `profile/direct-iota-and-rust/`。

```sh
mkdir -p build
rustc --edition 2021 --crate-type staticlib -C opt-level=3 -C panic=abort \
  universe_fast.rs -o build/libuniverse_fast.a
make -B -j1 CPPFLAGS=-DSCOPECHECK_RUST_UNIVERSES \
  LDLIBS='build/libuniverse_fast.a -ldl -lpthread -lm'
./ayu --rust-level-forms path/to/export.ndjson
```

`--progress-every=10000000 --progress-work` は検査の進行に沿って累積CPU、最大RSS、生成・再利用した一時項、型変換と代入のworkを出力する。共有される適用途中の型を逐次推論に戻す試作は、固定844万行で基準21.89秒、適用列のみ19.11秒に対して26.49秒だった。宇宙の代入キャッシュも別の固定844万行比較で適用列のみ19.05秒から26.86秒に増えた。両試作の計測を終えた。ログは `profile/shared-telescope-and-reachability/prefix-8441206.tsv` と `profile/legacy-acc-and-conversion/prefix-8441206.tsv`。

### 全入力の区間別計測

同一バイナリのCPU 8・15 GiB・計測ありの対照では、両構成がMathlib全体を受理した。元のCPU 949.05秒に対し、適用列の一括代入は1,074.89秒。最大RSSは2,506,044 KiBと2,510,024 KiB。一括代入のworkは、代入関数内で訪れた式ノードを含むカウンタ。

| 行範囲（百万） | 元のCPU秒 | 適用列のCPU秒 | 元の一括代入work | 適用列の一括代入work |
|---|---:|---:|---:|---:|
| 0–10 | 32.22 | 32.96 | 228,575,634 | 325,985,462 |
| 20–30 | 99.15 | 111.44 | 708,002,455 | 2,514,144,037 |
| 50–60 | 37.56 | 65.29 | 445,497,668 | 3,248,447,636 |
| 60–70 | 63.00 | 83.47 | 897,207,202 | 2,084,970,887 |
| 70–80 | 209.56 | 211.89 | 2,790,765,858 | 4,738,930,067 |
| 80–90 | 126.54 | 156.12 | 1,287,575,293 | 2,439,471,730 |

CPUとworkは各実行の累積ログから区間の両端を差し引いた。50–60百万行では、一時式の再利用も2.97億回から23.27億回に増えた。再利用が増えた区間でも、一括代入が同じ部分を訪れる費用が残る。ログは `profile/whole-work-profile-cpu8/`。

固定Mathlibの先頭8,441,206行（SHA-256 `a06c2dc0b653216a07236946a1b3516b2b1df5f30d930fcdd081706008b1f5df`）では、入力式を構造で照合する試作が重複を1件も検出せず、CPU中央値は25.86秒から28.33秒だった。閉じた入力式の変換成功を宣言間で保存する別の試作は、Algebra.Smoothの依存閉包で1,441回再利用したが、独立した2回ずつのCPU中央値は7.44秒から7.26秒だった。どちらもソースを実験用に保存した。ログは `profile/alias-input-expressions/` と `profile/closed-equality-results/`。

宇宙式の構造を宣言間で共有して比較結果を再利用する試作は、CPU 2・15 GiB・ETA追跡あり・進捗計測ありの同一バイナリで比較した。両方がMathlib全体を受理し、基準CPU 892.80秒・最大RSS 2,506,080 KiB、キャッシュありCPU 899.27秒・最大RSS 2,512,648 KiBだった。70–80百万行の比較workは69,475,520から6,368,177に減ったが、全体CPUは0.7%増えた。ソースを実験用に保存した。ログは `profile/shared-universe-comparisons/mathlib{,-baseline}.*`。

### 局所環境付きの型検査とCSLib

`--retry-scoped-input-typing` は宣言の検査が深さ上限に達したとき、適用とラムダを明示的なスタックでたどる。束縛した局所変数を環境に保存し、適用先の型が引数に依存する場合にだけ引数を代入する。検査済みの結果は式・環境・期待型の完全一致で同じ試行中に共有する。再試行の予算は既存設定と25万workの小さい方。公式正例 `app-lam` は深さ上限による保留から受理に変わり、CPU 0.06秒・壁時計0.06秒・最大RSS 87,148 KiBだった。固定Leanも受理した。19,998個の式をたどった位置の変数をスコープ外に変えた反例は、両方が拒否した。

`--reject-disjoint-constructors` は、等式の対応する値が検査済みのデータ型の異なるコンストラクタまで縮約できた場合に拒否する。両コンストラクタの引数の数と、結果の宇宙が常に正であることを確認する。公式反例 `forged-bool-swapped-beq-false` は保留から拒否に変わった。固定Leanとの独立プローブ51件では正例26件受理、反例7件拒否・18件保留、誤判定0件。異なる証明コンストラクタを証明無関係性で等しいとする独立正例も受理した。ログは `profile/lexical-input-final/`。

CSLib `8279282593a9c0903f6632ff173309b06808747f` は公式と同じSHA-256 `03c6643aae0ba149177f915b34af6e0b2acfbd8c2e0df77b2259b10a56f889ce` に一致した。ayuは全48,102,808行・476,170宣言を受理した。Linux CPU 8のCPU時間288.30秒、壁時計288.34秒、最大RSS 1,382,188 KiB。ログは `profile/arena-extra-cb9adefe39a8b3a42d32e19212dfa4da45fa6ea8/cslib-check.*`。[公式CSLib入力](https://github.com/leanprover/lean-kernel-arena/blob/cb9adefe39a8b3a42d32e19212dfa4da45fa6ea8/tests/cslib.yaml)

小規模493件では正例235件受理・23件保留、反例155件拒否・80件保留。誤判定・時間切れは0件で、従来判定の後退も0件だった。追加の採点対象 `grind-ring-5` と `unit-like-eta-fail` は両方受理。公式の未採点12件は3件受理・3件拒否・6件保留。各入力は固定デプロイのSHA-256と照合した。ログは `profile/lexical-input-final/`。

上記の再試行と拒否規則を両方有効にして、同じ固定Mathlib全118,667,316行・820,355宣言を再検査し受理した。CPU 894.79秒、壁時計894.90秒、最大RSS 2,505,728 KiB。CPU 2、15 GiB、バイナリSHA-256 `5ea9c4909d346681c53aab3bb59af1e00a62be7942e6640ef864675d3409c9e4`。同じコアとメモリ上限の最速実測870.63秒に対して2.8%の増加。ログは `profile/lexical-input-final/mathlib.*`。

実体化しなくてよい帰納仮定をリカーサ規則の束縛参照から確認する試作では、Reachabilityの停止宣言をグループ化βで再プレイしたときの一括代入workが9,809,529から7,051,573に減った。全入力の両試行は同じ宣言で保留した。CPUは19.09秒から18.66秒。別の試作でリカーサの短い引数列をスタックに置くと、固定先頭8,441,206行のCPU中央値は26.19秒から26.11秒だった。ログは `profile/lazy-iota-arguments/` と `profile/stack-iota-arguments/`。

一括代入の対象式と使用される引数列が同じ場合に結果を宣言内で共有する試作は、先頭8,441,206行で437,955回再利用した。CPU中央値は28.34秒から28.88秒。Smoothの依存閉包での中央値は、両構成とも小数第2位までで8.26秒だった。ログは `profile/batch-root-reuse/`。

β代入を保留し、先に適用の頭部と引数の対応を調べる試作は、先頭8,441,206行で27,551回の型変換を決着した。両構成とも受理し、CPU中央値は25.37秒から26.05秒だった。Smoothの依存閉包では6,004回決着し、7.16秒から7.46秒だった。ログは `profile/suspended-beta-spines/`。

### Cedarの旧版射影

固定Cedarの入力はLean 4.36.0とlean4export 3.1.0で生成し、公式SHA-256 `787b0e0790186f14f79f450896650fe120cd64efcdb4ca9220667612519f0a79` に一致した。最初の検査は1,040,129行目の `ByteArray.utf8DecodeChar?_utf8EncodeChar_append` で、`Exists` の証明フィールドを射影できず誤拒否した。

旧形式では検査済みの単一コンストラクタから射影の型を求め、帰納型の引数の数をパラメータと添字の合計で照合する。射影元がPropなら、取り出すフィールドと、その型を求めるのに必要な先行フィールドがPropであることを確認する。固定Leanとの独立正反例は、証明・添字付きデータの射影2件を両方が受理し、証明からデータを直接または依存フィールドを通じて取り出す2件を両方が拒否した。再実行は `python3 verify_legacy_projections.py ./ayu path/to/lean-4.36.0/bin path/to/output`。[Lean 4.36.0の射影規則](https://github.com/leanprover/lean4/blob/v4.36.0/src/kernel/type_checker.cpp#L231-L275)

修正後は全15,913,292行・146,058宣言を受理した。Linux CPU 8でCPU 216.44秒、壁時計216.46秒、最大RSS 729,840 KiB。ログは `profile/legacy-proof-projections/cedar.*`。[公式Cedar入力](https://github.com/leanprover/lean-kernel-arena/blob/cb9adefe39a8b3a42d32e19212dfa4da45fa6ea8/tests/cedar.yaml)

### ηと定義展開の再試行

`--retry-eta-expansion` は型変換で保留した宣言に限り、部分適用されたリカーサと構造体を返す関数のη展開を有効にする。`--retry-suspended-spines` は型変換・深さ・作業量で保留したとき、定義展開後の頭部を確認し、対応する適用引数だけに代入する経路を試す。各試行の予算は既存予算と25万workの小さい方。

両経路を有効にした小規模493件では、正例241件受理・17件保留、反例155件拒否・80件保留。誤判定、時間切れ、従来判定の後退は0件。追加受理は `rec-k-partial-eta`、`128_unitLikePi`、`131_unitLikeNested`、`136_etaCtor`、`137_etaRecStruct`、`138_etaRuleK`。すべて固定Leanも受理した。独立51件の判定も維持した。ログは `profile/bounded-conversion-retries/`。

con-lecheの公式SHA-256は `18657ec210a349c4d817057beba0a827c10dcb23c500e79787fa3f1cf4e5c468`。最初の全入力検査は3,587,880行目の `ConLeche.Json.unescape_sound` で深さ上限に達した。443,320行の依存閉包を固定Leanは受理し、ayuも遅延展開の再試行を加えて受理した。全入力で遅延展開を有効にした検査はその宣言を越え、3,798,263行目の `ConLeche.Frontend.scanBinderInfo_agrees` で作業量上限に達した。次の停止宣言の519,623行の依存閉包は固定Leanが受理し、ayuは有限判定で約413万の一括代入workを記録した。ログは `profile/con-leche-depth/` と `profile/con-leche-work/`。[公式con-leche入力](https://github.com/leanprover/lean-kernel-arena/blob/cb9adefe39a8b3a42d32e19212dfa4da45fa6ea8/tests/con-leche.yaml)

同じcon-leche依存閉包（SHA-256 `0f055ebd9fd7dc9c1a02c619a4ad38b33f8a87eb24c86b7e11c3241e55ecb4c7`）の診断用再プレイを64M workで行うと、停止宣言の検査は一括βと逐次βの両方で受理した。一括βでは一括代入23,673,947 work、WHNF 5,297,357 work、ι簡約3,249,587 workだった。検証済みリカーサの選ばれた枝だけを開く試作や、束縛環境を保持する有限Bool評価器も比較した。いずれも通常構成でのcon-leche全体受理は未確認。ログは `profile/window-diagnostics-clean/`、`profile/checked-minor-beta/`、`profile/closed-boolean-vm-port/`。

2027/1/1、[公式Navier–Stokes/Eulerテスト](https://arena.lean-lang.org/test/navier-stokes-euler/)の入力を生成し、公式ハッシュが一致した。深さ1,024の比較基準は20,448,841行目の `EulerMeanVariationalInverse.StrongMeanEvolution` で作業量上限に達した。[名前検索と射影を変更した実験版](experiments/conversion-paths/README.md)では全件受理した。[入力と検査の記録](experiments/depth-comparison/README.md#採点対象503件)を参照。

### 全体の失敗試行と代表入力

固定Mathlibの全820,355宣言を受理した計測で、宣言単位のCPU時間と試行結果を同時に記録した。全体CPU 983.62秒、壁時計983.70秒、最大RSS 2,512,744 KiB。型検査試行の内訳は受理545.60秒、失敗416.82秒（43.3%）。失敗のうち作業量上限330.45秒、深さ上限40.27秒、型変換の未決46.10秒。CPU 8・15 GiBでの診断用計測。ログは `profile/heavy-declaration-windows/mathlib.*`。

| 区間（百万行） | 受理した試行のCPU秒 | 失敗した試行のCPU秒 | 最大CPUの宣言 |
|---|---:|---:|---|
| 20–30 | 36.65 | 62.22 | `CategoryTheory.Limits.colimitLimitToLimitColimit_surjective` |
| 40–50 | 37.55 | 54.69 | `Std.Tactic.BVDecide.BVExpr.bitblast.goCache_Inv_of_Inv._mutual` |
| 70–80 | 71.92 | 117.78 | `AlgebraicGeometry.isIso_pushoutSection_of_iSup_eq` |
| 80–90 | 42.50 | 79.55 | `String.fromUTF8Lossy_surrogate_append._proof_1_10` |

四区間の上位3宣言ずつを固定Leanで別々に輸出し、12件の依存閉包のSHA-256を `profile/heavy-declaration-windows/inputs/inputs.json` に記録した。入力を切り出して測った秒数は、全入力のチェックポイントの差分とは別の値。比較には同一の閉包・Linuxコア・メモリ上限を用いる。

70–80百万行に含まれるSmoothの依存閉包では、一括代入キャッシュに64節のしきい値を付け、基準と4,096枠・65,536枠を各2回交互に計測した。CPU中央値は7.46秒、6.86秒、6.95秒。診断では一括代入1回の最大workが1,400,203から2,286、2,278になった。キャッシュ衝突は4,096枠で42,931回、65,536枠で2,611回。ログは `profile/batch-cache-heavy/`。

四区間の最重宣言の依存閉包は、ayu、固定Lean、公開実行ファイルのlean-meatがすべて受理した。下表はLinux CPU 8で入力SHAと15 GiBの実行枠を揃えたCPU秒。ayuとlean-meatは各2回の中央値、固定Leanは各1回。

| 元の区間（百万行） | ayu | 固定Lean | lean-meat |
|---|---:|---:|---:|
| 20–30 | 22.78 | 0.67 | 0.565 |
| 40–50 | 35.76 | 5.54 | 1.17 |
| 70–80 | 35.68 | 13.58 | 2.005 |
| 80–90 | 19.11 | 0.48 | 0.54 |

20–30と40–50の代表では、100万workでの先行試行と直前の成功履歴で得られた値は、基準の2回の実測幅とほぼ重なった。70–80の代表では、一括代入キャッシュの4,096枠で40.11秒、65,536枠で40.82秒、適用列を先に照合する試作で37.34秒だった。別の同一CPU比較で代入結果を呼び出し単位で再利用すると、44.68秒から43.86秒になった。80–90の代表では段階展開が保留、順位付き展開が20.50秒で受理した。ログは `profile/heavy-declaration-windows/`。

試行途中で成功した推論と、閉じた式の計算結果だけを次の予算へ持ち越す試作も比較した。20–30の代表では同じLinuxコアで基準26.30秒、100万workの先行試行のみ28.42秒、推論の持ち越し30.19秒、閉じた計算結果も持ち越す場合30.27秒だった。全構成で受理し、持ち越しは見送った。

区間計測には `--declaration-times --check-attempts --progress-work --progress-every=10000000` を使う。宣言時間は各区間と全体の上位を出力し、試行時間はチェックポイントごとの累積値を予算・モード・停止理由別に出力する。`--batch-visit-stats` で一括代入の最大訪問量とキャッシュの命中・衝突を、`--application-prefix-stats` で適用の関数側が型の照合に入った回数と、その照合で一致した回数を記録する。`--batch-cache-bits=N` は一括代入キャッシュ有効時の枠数を (2^N) に設定する。

代入対象に実際に現れる自由変数だけを再利用キーに含める試作も、同一バイナリ・Linux CPU 8・15 GiBの枠で各構成2回ずつ比較した。70–80百万行の代表はCPU中央値44.75秒から45.67秒、80–90百万行の代表は21.87秒から21.34秒。全試行で受理した。前者では105,921回の再利用があっても遅くなったため、採用を見送った。ログは `profile/sparse-batch-substitution/`。

一時項キャッシュの命中時に適用の頭部を再計算しない試作は、80–90百万行の代表を2回とも依存閉包の136,439行目で保留した。基準版は2回とも受理したため、通常構成への採用は見送った。ログは `profile/lazy-application-head/`。

`--early-typed-proofs --typed-spine-proofs` を併用した構成も四区間の代表を受理した。20–30百万行の代表では、各2回のCPU中央値が27.50秒から22.62秒。正負493件すべてで基準版と同じ判定を返し、固定Leanで確認した独立51件は26件受理・7件拒否・18件保留で基準版と一致した。全体では、同一バイナリ・Linux CPU 10・15 GiB枠で、両フラグを外したCPU 1,092.81秒から1,133.91秒へ3.8%増えた。両構成で固定Mathlib全体を受理した。最大RSSは基準2,506,088 KiB、併用2,506,760 KiB。通常の検査構成への採用は見送った。ログは `profile/heavy-declaration-windows/typed-proof-bench/` と `profile/window-diagnostics-clean/`。

参考として、既存の `--iterative-application` を小規模パックの検査開始から有効にした構成は、正例244件受理・14件保留、反例155件拒否・80件保留、誤判定・時間切れ0件だった。追加受理は `folded-constant-first`、`folded-constant-last`、`unroll-versus-evaluate`。この構成の全Mathlib計測は未実施。ログは `profile/iterative-application-suite/corpus.json`。

### 最初の停止理由による再試行の選択

`--prefer-proof-conversion --prioritize-retries` は証明型と証明フィールドを使う初回検査が深さ上限または作業量上限に達したとき、既存の照合方式の一部を先に試す。深さ上限では局所環境を保持する型検査、適用列の遅延照合、数値の読み取り、反復処理を試す。作業量上限では遅延照合、算術式の展開を抑えた照合、逐次β、証明とWHNFの再検査を試す。各経路は対応するオプションが有効な場合に限る。試行ごとに宣言の一時領域とキャッシュの世代を切り替える。宣言名や入力位置は選択に使わない。先行試行で受理できなければ元の順序で検査するため、同じ構成の再試行も計測に含む。

診断では `--stats --check-attempts` を加えて標準エラーを保存し、Linuxで `python3 summarize_retries.py run.log` を実行する。途中のチェックポイントを除外し、最後の累積値から試行時間と最初の停止理由別の受理件数を集計する。終了コードは別途確認する。試行数の対象は通常の宣言本体の検査で、帰納型などを含む全宣言数とは異なる。

元の全体診断では812,809件中812,197件が初回に成功した。残る612件の初回停止理由は深さ上限439件、作業量上限173件。初回で失敗した時間は合計43.98秒だった。全68構成のうち44構成はこの順序での受理が0件で、CPU 234.34秒を使った。別の順序や入力で受理に必要な可能性があるため、構成の削除は行っていない。

試作 `2cd89a8` の同一バイナリで、固定した12件の依存閉包に対して試行順を比較した。Linux CPU 6、15 GiB枠、各1回、全件受理。CPU合計は216.85秒から133.57秒（38.4%減）、壁時計合計は216.92秒から133.65秒、最大RSSは413,720 KiBから413,560 KiB。失敗試行は586回から321回、失敗試行のCPU合計は178.71秒から95.11秒に減った。受理試行のCPU合計は36.18秒から36.47秒。各依存閉包は重複する宣言を含むので、合計はMathlib全体の時間を表さない。ログは `profile/retry-order-v1/`。

12件中5件は遅くなった。うち4件は整数の範囲に関する宣言で、大きい予算を先に試した後で、算術式の展開を抑える照合が短時間で成功した。改良版ではこの照合を既存の予算と25万workの小さい方で先に試す。

試作 `2cd89a8` は固定Mathlib全体も受理した。Linux CPU 8、15 GiB、診断ありの元の計測と試作で、CPU 983.62秒から783.12秒（20.4%減）、壁時計983.70秒から783.23秒、最大RSS 2,512,744 KiBから2,533,000 KiB。失敗試行は15,844回から4,537回、失敗CPUは416.82秒から231.25秒（44.5%減）、成功CPUは545.60秒から530.91秒。両計測は異なる時点のビルドで各1回。小規模493件は元の起動経路とファイル単位で全件同じ判定だった。

試作で最初に停止した612件の内訳を以下に示す。行ごとに最終的に受理した構成を集計した。初回の型変換未決は0件。深さ上限での「その他」には、逐次βで証明型も照合した1件を含む。

| 初回の停止理由 | 件数 | 主な受理経路 |
|---|---:|---|
| 深さ上限 | 439 | 数値の読み取り136、算術と反復処理124、証明型と適用列の遅延照合71、算術式の展開抑制62、局所環境付き型検査と証明型29、その他17 |
| 作業量上限 | 173 | 逐次βと証明型106、適用列の遅延照合32、16Mの証明再試行25、算術式の展開抑制6、遅延WHNF 4 |

7,000万〜8,000万行の区間はCPU 191.32秒から103.87秒に短縮したが、8,000万〜9,000万行では124.01秒から157.04秒に増えた。値はそれぞれの通し計測で出力した累積時間の差分。試行の集計は `profile/heavy-declaration-windows/mathlib.log` と `profile/retry-order-v1/mathlib-fast.log` で確認できる。

### 小予算の算術照合を加えたPGO版

改良版 `133ebc1` のバイナリSHA-256は `af8a04ad489568dc865ff1426f4451a052876a1b5ac3f2bc3c61e602e1414298`。旧版と同じ独立51入力でGCCのPGOをやり直し、学習時と最適化後に各入力の判定が一致することを確認した。公式Arena入力は学習に使用していない。独立51件は受理26件・拒否7件・保留18件。

同じ固定Mathlib、Linux CPU 10、15 GiB、スワップなし、アイドル優先度で各1回。両版とも全体を受理し、1,000万行ごとの11地点で検査した宣言数が一致した。入力読み取りと失敗した検査を含む。ビルドと計測時点が異なるため、差にはコンパイラの最適化結果や同時負荷の影響も含まれる。CPU秒はユーザー時間とシステム時間の合計。

| 構成 | CPU秒 | 壁時計秒 | 最大RSS (KiB) |
|---|---:|---:|---:|
| 旧PGO版 | 948.25 | 948.37 | 2,506,120 |
| 改良PGO版 | 632.84 | 632.92 | 2,506,832 |
| lean-meat（公開バイナリ比較用ビルド） | 69.98 | 70.08 | 14,192,928 |

| 区間（百万行） | 旧PGO版 CPU秒 | 改良PGO版 CPU秒 |
|---|---:|---:|
| 20–30 | 105.63 | 46.98 |
| 40–50 | 99.25 | 51.58 |
| 70–80 | 172.70 | 101.90 |
| 80–90 | 126.33 | 63.44 |

改良版の全体計測でcgroupのメモリ最大値は2,569,826,304バイト、上限到達・OOMは0件。ログは `profile/independent-profile-compiler/` と `profile/retry-order-v2/`。比較用のlean-meatは公開手順でビルドした実行ファイルを使用した。

同じ改良版で公式SHA-256を照合したCedar全146,058宣言（CPU 58.55秒）とCSLib全476,170宣言（CPU 144.17秒）を受理した。こちらはCPU 6で試行の集計を有効にして計測した。元のMathlibで受理0件だった44構成のうち、Cedarで3構成、CSLibでそのうち1構成が受理に使われた。異なる入力での受理件数を確認せずに経路を削除するのは避ける。

改良PGO版で `run-arena.sh` に試行集計だけを追加し、公式小規模493件を再検査した。正例244件受理・14件保留、反例156件拒否・79件保留。誤判定、エラー、時間切れは0件。全ファイルの終了値が従来の起動設定と一致したので、`--prioritize-retries` を起動設定に加えた。小規模パックには公式採点対象の正例10件が含まれない。

初版で遅くなった5件をCPU 10の同じ改良PGOバイナリで再検査し、`--prioritize-retries` の有無を各1回比較した。整数関連の4件はCPU 11.98〜12.79秒から0.53〜0.60秒に短縮した。`Nat.trailingZeros_lowWord_eq_mod` の依存閉包では5.14秒から5.46秒に増えた。全試行で受理した。

一括代入の共有もCPU 6で検証した。`AlgebraicGeometry.ΓSpec.adjunction._proof_3` の診断では、初回構成の一括βが800万workに達し、うち6,997,085が一括代入だった。`--batch-open-after=64` を加えた再プレイは一括代入58,743で受理した。一方、`AlgebraicGeometry.StructureSheaf.commRingCatStalkEquivModuleStalk._proof_1` の一括βは共有しても上限に達し、逐次βは共有の有無にかかわらず受理した。

7,000万〜8,000万行の代表3位の依存閉包（24,566宣言）は、代入共有を有効にすると再試行を要した宣言が7件から2件、CPUが15.78秒から11.98秒に減った。同区間の代表1位（17,629宣言）は5件から3件に減ったが、CPUが10.14秒から14.15秒に増え、最大RSSも248,528 KiBから409,172 KiBに増えた。両構成とも受理し、代入共有の常時有効化は見送った。

### 遅延展開とK規則の計測

固定の依存閉包に対し、再試行を残したまま、それぞれの展開方式を最初から有効にした。Linux CPU 10、15 GiB、改良PGO版 `133ebc1` で各1回。通常の20–30百万行の代表では16Mの証明再試行、80–90百万行の代表では24Mのスコープ付きWHNFで受理した。遅延δの成功回数だけでは受理に至った試行は特定できない。

| 代表の区間（百万行） | 通常 CPU秒 | 初回から拡張遅延δ | 初回からスコープ付きWHNF |
|---|---:|---:|---:|
| 20–30 | 1.53 | 1.57 | 0.51 |
| 80–90 | 6.41 | 6.42 | 23.69（136,439行で保留） |

`--k-major-stats` はδ展開有効時のK型リカーサで、主引数のWHNFに消費したworkを集計する。ネストした呼び出しのworkは外側にだけ計上し、K規則での照合に成功した件数には内側も含む。次の表は通常のGMPビルドで試行集計を併用した結果。4件すべてで受理した。主引数のWHNFは宣言本体検査の総workと対比して最大でも約0.0112%で、型の照合を先に行う変更は見送った。workはCPU時間や命令数とは別のカーネル内部の指標。

| 代表の区間（百万行） | K呼出 | 主引数WHNF work | K照合成功 | うち外側の主引数WHNF work |
|---|---:|---:|---:|---:|
| 20–30 | 40 | 107 | 2 | 0 |
| 40–50 | 1,309 | 25,958 | 288 | 880 |
| 70–80 | 3,446 | 10,884 | 1,123 | 3,030 |
| 80–90 | 4 | 17 | 2 | 0 |

同じ4件をCPU 6で、宣言単位の再試行を有効にして各ビルド1回ずつ測った。全12試行が受理し、追加の宣言単位の再試行は0回だった。CPU合計は通常ビルド28.99秒、合成2件で学習したPGO版29.91秒、独立51件で学習したPGO版26.31秒。合成2件のビルドは再現手順の動作確認用とする。ログは `profile/k-major-profile/compiler-*`。632.84秒は宣言単位の再試行を追加する前の `133ebc1` の全体実測で、これら3ビルドのMathlib全体は未計測。

### NDJSON読み取りと検査の分離

`e829a68` では、固定形式の `lam`、`forallE`、`const`、文字列名・数値名を直接読み、数字を最大8バイトずつ検査する。適用行は参照先と連続番号を検査してから、関数の頭部・自由変数の範囲・宇宙変数の有無を付けて追加する。フィールド順・空白・文字列のエスケープ・非ASCII名・長い宇宙引数列などは汎用JSON経路に戻す。どちらの経路も宣言検査を通る。

固定MathlibのSHA-256は `69b9d2463f562f5aef126a74b64629fe55922370edccbbf00540c9c25a46c290`。通常ビルドでの全体読み取りだけの診断はCPU 15.29秒、壁時計15.30秒、RSS 2,438,772 KiB。116,951,951行（98.55%）が直接読み取りに該当した。検査込みの520.59秒は独立51入力で学習した別のPGOビルド（SHA-256 `595f8972fdb28910831eb96643be7b75ed8491291fb81608750825de9fdbacb9`）。CPU 10で各1回の全体比較には再試行処理の差、再学習、同時負荷も含まれる。全体の時間差から読み取り単独の寄与は求められない。

Linux CPU 8でCallgrind 3.26.0の命令参照数（Ir）を比較した。GCC 15.2、GMP、起動スクリプト相当の検査設定と `--stats` を共通にし、読み取り診断にだけ `--load-only` を追加した。先頭2区間のSHA-256は順に `863143e506fe8b1c1ddca997fb28daac008b808dff2ac90a867cd3628ec5c2c8`、`6cb672b94415f32ffa0a91252026e89a484e741f60b082d8fa4471d97852ad27`。20–30百万行の代表依存閉包は317,246行、SHA-256 `39858c8e83bb61912b603bcacbc0b03124a72e97c76ae496ae7635c685123b51`。

| 対象 | de41945 通常 | 専用形式追加 | e829a68 通常 | de41945 PGO | e829a68 PGO | PGO同士の削減率 |
|---|---:|---:|---:|---:|---:|---:|
| 461,789行 読み取り | 1,033,077,457 | 476,247,718 | 406,217,785 | 772,996,927 | 301,277,210 | 61.02% |
| 1,991,821行 読み取り | 3,894,363,597 | 1,880,052,535 | 1,509,785,187 | 2,869,520,643 | 1,071,700,291 | 62.65% |
| 461,789行 検査込み | 4,326,550,632 | 3,769,746,022 | 3,690,938,776 | 3,480,423,261 | 2,985,122,221 | 14.23% |
| 代表依存閉包 検査込み | 8,351,912,648 | 8,007,795,642 | 7,944,618,615 | 6,770,920,021 | 6,415,040,290 | 5.26% |

PGO版の1,991,821行の読み取りは初期化込みで平均538 Ir/行。別の合成入力で `arg` と `fn` を直前の項とする適用行を10万行から60万行に増やすと、追加1行あたり445から352 Irに減った。通常ビルドに行情報を付けた60万行の診断では、3整数の解析に約112.4M Ir、連続番号の検査関数に7.2M Ir、範囲検査のソース行に8.4M Irが帰属した。行切り出しや表への追加はインライン化とライブラリ呼び出しに分散し、単独の正確な費用は未分離。合成入力・接頭辞のIrからArena全体の順位は推定しない。

`verify_reader.py` は正常・変異入力78件で汎用経路との判定一致を確認した（受理40、拒否35、保留3）。通常版とPGO版で小規模493件は正例244受理・14保留、反例156拒否・79保留、誤判定・異常終了・時間切れ0件。小規模パック外の正例10件はこの集計に含めていない。以下を含む計測ログの保存先は `profile/reader-six/`。

SSSE3対応Linuxではコンパイラに `-mssse3 -DSCOPECHECK_SIMD_READER` を加えると、適用行の3整数（各1〜8桁）をまとめて変換する実験経路が有効になる。入力範囲に収まる8バイトずつを読み、不一致なら通常経路に戻る。以下のテストは桁数の全組み合わせ、途中切断、1バイトずつ全256値に置換したケース等を `std::from_chars` と照合する。ASan・UBSan有効で3,619,584件一致した。

```sh
g++ -std=c++20 -O2 -mssse3 -fsanitize=address,undefined -fno-sanitize-recover=all verify_app_fields.cpp -o /tmp/verify-app-fields
/tmp/verify-app-fields
```

実験経路のPGO版では合成適用行が約316 Ir/行。1,991,821行の読み取りは1,025,180,211 Ir（4.34%減）、検査込みの461,789行は2,972,644,868 Ir（0.42%減）、代表依存閉包は6,406,077,885 Ir（0.14%減）。全体の読み取りだけをCPU 8で通常・実験・実験・通常の順に測ると、平均CPU秒は通常10.41、実験10.53。全体検査の時間短縮は未確認で、既定では無効にした。

### 一括代入と一時項の利用状況

50–60百万行で旧構成のCPU時間が長かった上位3宣言を、固定したLeanとMathlibから依存閉包ごとに再出力し、公式Leanで受理を確認した。元の区間の退行に対する各宣言の寄与は未確定。専用形式追加段階の通常版をCPU 6で順方向・逆方向に各1回ずつ実行した。24試行すべて受理。秒数はCPU平均、適用列は `--batch-infer-application`、メモ化は `--batch-open-after=64`。

| 元の行 | 閉包の行数 | 基準 | 適用列 | メモ化 | 併用 | 基準→併用の一括代入訪問数 |
|---:|---:|---:|---:|---:|---:|---:|
| 50,980,159 | 210,491 | 0.795 | 0.750 | 0.950 | 0.770 | 771,599 → 3,524,614 |
| 55,595,973 | 175,471 | 0.625 | 0.550 | 0.430 | 0.400 | 9,940,665 → 2,466,561 |
| 57,669,654 | 55,056 | 0.300 | 0.335 | 0.280 | 0.320 | 3,091,564 → 3,158,568 |

同じ通常版の基準→併用で、461,789行の検査は3,769,746,022→3,725,519,118 Ir、20–30百万行の代表は8,007,795,642→7,319,015,803 Ir。閉包3件のSHA-256は表の順に以下のとおり。

```text
c0b1ffbd6b46bdea201a171834573b01761a1ada332b1a8f2b95de08f013a982
0040d87b451c64caec8a495ec012c65e9e6c7d687379a07a514812930337aeab
9d99c0989739825b8e031ee7b711676595ed33da803a587d2bb493751126a9c2
```

`-DSCOPECHECK_NODE_PROFILE` の診断ビルドでは、各試行内で局所変数を除く一時項の実キー `(op,a,b,c)` を完全一致で数える。異なる子IDや宇宙引数の格納位置は区別し、試行間で共有しない。代入・リフト・宇宙具体化で新規生成した項のうち、WHNF・比較・型推論・型検査の処理中に添字アクセスされた項を一度ずつ数える。内部ヘルパーによる参照も含むため、遅延評価で省ける費用の直接測定には使えない。10万項以上を作った試行と、全試行の合計（line=0）を標準エラーへ出力する。診断用テーブルは通常ビルドには含まれない。

| 依存閉包 | 生成数 / 異なるキー数 | 代入等で生成 | 参照した割合 |
|---|---:|---:|---:|
| 50,980,159 | 1.00087 | 4,834,951 | 22.37% |
| 55,595,973 | 1.00082 | 4,091,162 | 24.07% |
| 57,669,654 | 1.00077 | 1,358,440 | 45.52% |
| 70–80百万行の代表3 | 1.00112 | 117,240,855 | 30.34% |
| 20–30百万行の代表1 | 1.00058 | 10,217,919 | 36.92% |

70–80百万行の代表3は3,743,059行、SHA-256 `0eec5afe3ca71b72550694dbfaea81ecf49c25b771268944bc96ae738543b361`。5件とも同じキーの再生成は少なく、参照率は20%を超えた。全面的なキャッシュ拡大と遅延評価の導入は見送った。

### 一括代入とメモ化の併用を全体で比較

`e829a68` の独立51件で学習したPGOバイナリを固定して、Linux CPU 10、15 GiB、スワップなし、アイドル優先度で基準と併用を順に各1回実行した。入力とバイナリのSHA-256は読み取りの節に記載した。全体の読み込み、検査、失敗試行を含む。2027/1/1 01:54 JSTと02:02 JSTの両実行で受理し、1,000万行ごとの11地点で検査済み宣言数が一致した。

| 設定 | CPU秒 | 壁時計秒 | 最大RSS (KiB) | 逐次再試行 | 一時項の再利用 |
|---|---:|---:|---:|---:|---:|
| 基準 | 520.59 | 520.70 | 2,506,844 | 1,631 | 4,453,883,730 |
| 適用列＋64訪問後のメモ化 | 454.55 | 454.65 | 2,509,056 | 1,276 | 2,164,849,047 |

| 区間（百万行） | 基準 CPU秒 | 併用 CPU秒 |
|---|---:|---:|
| 20–30 | 36.948 | 34.167 |
| 40–50 | 44.917 | 46.970 |
| 50–60 | 34.691 | 30.118 |
| 70–80 | 84.206 | 51.593 |
| 80–90 | 47.887 | 51.089 |

PGO版のCallgrindで検査込みの461,789行は2,985,122,221→3,068,083,841 Ir（2.78%増）、20–30百万行の代表依存閉包は6,415,040,290→6,098,691,754 Ir（4.93%減）。全体の命令数削減は未確認。全体CPU時間の66.04秒短縮と判定維持を根拠に、`run-arena.sh` に `--batch-infer-application --batch-open-after=64` を追加した。計測は追加前の起動設定で学習した同一バイナリへの実行時オプションの変更であり、新設定で再学習した結果とは区別する。

両設定で小規模493件のファイル別判定に差はなく、正例244受理・14保留、反例156拒否・79保留、誤判定・エラー・時間切れ0件。公式Leanの判定がある独立51件は両設定とも受理26、拒否7、保留18。この51件はPGOの学習にも使用した。ログは `profile/reader-six/{packed,combo}-mathlib.*`、`pgo-{normal,both}.json`、`pgo-combo-*.cg`。

### 併用版の全体プロファイル

2027/1/1、454.55秒で完走したバイナリと入力のSHA-256を再照合し、CPU 10の同じ実行枠で計測を追加した。全118,667,316行・820,355宣言を受理。計測込みのプロセス全体はCPU 679.22秒、壁時計679.40秒、最大RSS 2,515,900 KiB。以下はこの診断実行内の比率で、通常実行の454.55秒を按分した値ではない。

再現するには `9337114` の起動オプションに以下を追加して標準エラーを保存する。正常終了後、Linuxで `python3 summarize_profile.py combo-profile.log` を実行する。中間の累積表を加算せず、最終行の累積表と終了時の集計を照合する。実測ログは `profile/profile-seven/combo-profile.log`。

```text
--stats --check-attempts --declaration-times --progress-work --progress-every=10000000 --phase-checkpoint=118667316
```

| 試行の結果 | 回数 | CPU秒 |
|---|---:|---:|
| 受理 | 812,809 | 603.206 |
| 作業量上限 | 305 | 47.917 |
| 再帰深さ上限 | 3,390 | 14.476 |
| 型変換の未決 | 75 | 0.408 |

通常宣言の本体検査で失敗した3,770試行は62.801秒、試行CPUの9.43%だった。試行の失敗は宣言の拒否件数とは異なる。帰納型などを含む全宣言の検査CPUは668.459秒で、このうち型変換に427.719秒、その他のカーネル処理に240.740秒を使った。読み取りと項構築などに9.731秒を使い、集計出力前のCPUは678.190秒だった。

| 重い宣言の上位 | 累積CPU秒 | 宣言検査内の割合 | 集計出力前の全CPUに対する割合 |
|---:|---:|---:|---:|
| 1 | 7.587 | 1.13% | 1.12% |
| 10 | 36.576 | 5.47% | 5.39% |
| 100 | 85.068 | 12.73% | 12.54% |
| 1,000 | 144.725 | 21.65% | 21.34% |

| 作業の種類 | 回数 | 全workに対する割合 |
|---|---:|---:|
| 一括代入 | 3,906,493,691 | 33.72% |
| 単項代入 | 2,999,412,068 | 25.89% |
| 宇宙の具体化 | 1,659,427,597 | 14.32% |
| WHNF | 696,062,255 | 6.01% |
| 型推論 | 509,296,569 | 4.40% |
| 定義的等しさ | 480,557,296 | 4.15% |
| 宇宙比較 | 434,147,182 | 3.75% |
| β | 427,555,563 | 3.69% |
| ι | 260,209,915 | 2.25% |
| その他 | 199,381,279 | 1.72% |
| 束縛を閉じる処理 | 13,152,678 | 0.11% |
| 添字の持ち上げ | 0 | 0% |
| 合計 | 11,585,696,093 | 100% |

単項・一括代入は59.61%、宇宙の具体化・比較は18.07%だった。workはカーネルで数えた処理回数で、種類ごとに1回の費用が違う。命令数やCPU時間の比率としては使えない。

初回の失敗は深さ431件、作業量41件。作業量で止まった41件のうち、逐次βによる800万workの再試行が14件、反復処理を含む1,600万workの再試行が14件、25万workの算術照合が9件、その他の経路が4件を受理した。1,600万の試行を800万より先にする試作では、通常ビルドの20–30百万行の代表が1.63→1.07 CPU秒、40–50が10.63→8.76、70–80が14.78→14.01、80–90が8.38→8.45。各1回、全8試行受理。全体での改善を確認していないので順序は維持した。

### 適用列の長さと依存範囲

通常ビルド、CPU 8、各1回。既定の最小3引数に対し4・6引数を試した。範囲条件は、既知のΠ型の列で各本体の自由なde Bruijn添字の上限 `loose` がすべて2未満のときに単項代入へ戻す。これは異なる自由変数の個数を数える処理より安価な近似である。計測区間は入力開始から最終行までの累積CPU秒。

| 代表 | 基準 | 4引数 | 6引数 | 範囲条件 | 4引数と範囲条件 |
|---|---:|---:|---:|---:|---:|
| 先頭461,789行 | 0.564 | 0.567 | 0.585 | 0.549 | 0.564 |
| 40–50百万行の代表1 | 10.432 | 10.417 | 10.363 | 10.120 | 10.456 |
| 70–80百万行の代表3 | 14.340 | 15.062 | 15.253 | 14.091 | 14.453 |
| 80–90百万行の代表1 | 8.519 | 8.400 | 8.346 | 8.588 | 8.416 |

全20試行で受理。入力によって増減が逆転し、範囲条件の差も小さいので既定の3引数を維持した。40–50と80–90百万行の代表1のSHA-256はそれぞれ `7a9ac5cb6ef3dd9defd32269015b4b2485c18e65ea0d3bacc0891bf5e643452a`、`04c75de1cbc6b330fdbeaeb7a6be342b7097cebc49a1fff33ab05a121d14cd98`。他の入力は読み取りと一時項の節と同一。

### WHNFでの遅延代入の試作

70–80百万行の代表3で、WHNFからの一括β・ι簡約の結果だけを遅延した。閉じた引数列で自由な添字をすべて置換できる場合に、本体ID・試行内の環境ID・束縛の深さを保持し、必要になった節を1段ずつ開いて結果を記録した。置換対象を含まない枝は共有し、終了時の一括実体化は行わない。型推論の適用列には適用していない。

同じ通常ビルドでの有効・無効の比較では、両設定で全24,566宣言を受理した。比較の入口で直接IDが一致した回数は無効時4,961,111回、有効時5,408,325回。異なるIDの両辺を1段開いて追加で296,244回が一致した。ただし比較自体が19,917,075回から25,608,264回に増え、IDで決着した割合は24.91%から22.28%に下がった。逐次再試行が6回から67回に増え、CPU時間も14.07秒から27.56秒に増えた。

遅延した25,587,454節のうち23,864,858節（93.27%）を開いた。以前の参照率は一部の検査経路だけを数えており、代入や項構築を含む全処理で開く節の割合とは異なる。束縛下で自由な添字の上限を保守的に保持する試作では、添字の持ち上げが0から289,535,940 workに増えた。試作限定の結果で、遅延代入一般の限界ではない。

Callgrindでの継続条件を代表3のIrが20%以上減ることとした。既存PGO版（CPU 8）と試作PGO版（CPU 6）で、代表3の検査は85,485,835,971→219,378,578,363 Ir（2.57倍）、先頭461,789行は3,068,083,841→10,546,806,067 Ir。両入力を受理したが、条件を満たさず実装を採用しなかった。比較にはPGOの再学習と試作の計数処理も含まれる。ログは `profile/profile-seven/{stock70-ir,lazy70-ir,lazy461-ir}.*`、先頭の基準は `profile/reader-six/pgo-combo-check461.*`。

### 適用引数の先行比較に割く作業量

同じ頭部を持つ適用の引数比較は、局所的な作業量上限を超えたら通常の定義展開に戻す。上限到達は不一致の証明として扱わない。70–80百万行の代表3で、先行比較が上限を使い切った項の組を記録し、同じ試行内で繰り返す先行比較だけを省く試作では7,336回が該当した。CPU時間は14.32→15.01秒で採用しなかった。

`--spine-work=N` はこの先行比較を有効にして1回の上限を指定する。正の整数のみ受け付ける。従来の `--bounded-spine-search` 単独では2,048を使用する。宣言全体の作業量上限や深さ上限は変更しない。

PGOバイナリのSHA-256は `45ecc2598c3872adbc9ec8258ac01b8ca2fad508e93618267e276b623d7fb592`。独立51件を使用した学習時の上限は2,048。Linux CPU 8で実行ごとに先行比較の上限だけを変更した。各1回のCPU秒で全15試行受理。

| 入力 | 2,048 | 4,096 | 8,192 |
|---|---:|---:|---:|
| 先頭461,789行 | 0.47 | 0.53 | 0.54 |
| 20–30百万行の代表1 | 1.48 | 1.40 | 1.48 |
| 40–50百万行の代表1 | 8.36 | 8.03 | 8.36 |
| 70–80百万行の代表3 | 13.20 | 12.36 | 12.39 |
| 80–90百万行の代表1 | 8.04 | 7.87 | 7.82 |

2,048→4,096で、Callgrind 3.26.0の検査込みのIrは先頭461,789行で2,913,961,274→2,785,312,440（4.42%減）、20–30百万行の代表1で5,837,738,173→5,761,847,656（1.30%減）。同じ51件の受理26・拒否7・保留18も全件一致した。

固定Mathlib全体を同じLinux CPU 10、15 GiB、スワップなし、アイドル優先度で4,096、2,048の順に各1回実行した。入力とバイナリのSHA-256をそれぞれ検証し、全体を受理した。1,000万行ごとの11地点でも検査済み宣言数が一致した。

| 先行比較の上限 | CPU秒 | 壁時計秒 | 最大RSS (KiB) | 比較打ち切り回数 | 逐次再試行 |
|---|---:|---:|---:|---:|---:|
| 2,048 | 462.82 | 462.88 | 2,509,260 | 1,527,165 | 1,276 |
| 4,096 | 452.16 | 452.32 | 2,508,696 | 681,124 | 1,270 |

40–50百万行で51.167→41.777 CPU秒、50–60百万行で32.169→29.959秒と短縮した。70–80百万行では57.153→58.705秒、80–90百万行では51.252→51.333秒と増加した。全体での10.66秒差には実行中の負荷やばらつきも含む。従来の別ビルド454.55秒との差は0.53%で、これを同一バイナリでの効果と混同しない。

小規模493件について、両設定と従来版で全ファイルの判定が一致した。正例244受理・14保留、反例156拒否・79保留、誤判定・時間切れ・エラー0件。全体CPU時間と短い2入力のIrがともに減ったため、`run-arena.sh` で4,096を採用した。採用後の設定でのPGO再学習と、公式ハードウェア命令数による全体比較は未実施。ログは `profile/profile-seven/mathlib-{2048,4096}.*`、`s{2048,4096}.json`、`s{2048,4096}-{check461,heavy}.cg`。

### 束縛列と検査済み適用列の代入

`--open-lengths --stats` で、単項代入の呼出数とその中で訪問した節の数を長さ別に出力する。束縛は開く段を含む構文上の残りの長さ、検査済み適用はその時点で型を復元する適用の引数数。16以上は最終欄にまとめる。途中で例外が出た呼び出しは長さ集計に含まれない。別途 `checked_cache` で検査済みの型を復元するときの通常推論表への命中、復元専用表への命中、両方のミスを数える。

固定Mathlib先頭17,353,126行、先行比較上限4,096、変更前の経路での訪問数。長さの分布は削減できる訪問数の予測には使えない。まとめた結果を構築する費用も発生するため、比較には単項と一括の合計を使う。

| 経路 | 1 | 2 | 3–4 | 5–8 | 9以上 | 2以上の割合 |
|---|---:|---:|---:|---:|---:|---:|
| 束縛 | 12,106,390 | 13,454,743 | 25,684,494 | 45,509,084 | 49,901,173 | 91.75% |
| 検査済み適用 | 15,913,170 | 14,339,505 | 17,782,409 | 18,731,640 | 10,852,628 | 79.50% |

- `--batch-binders` は最大24段のλ・Π・letについて、各定義域とlet値に先行する値を代入し、最後に本体を開く。未検査入力の定義域とlet値は個別に検査する。期待型を使うλの検査では、型の展開で消費済みの置換と項本体に必要な置換を別々に管理する。Πの宇宙とλの結果型は内側から組み立てる。
- `--batch-checked-application` は `--checked-conversion-inference` による型復元でのみ、現在の世代で型が分かる接頭辞まで遡り、Πが尽きた時点と最後にまとめて置換する。省略した中間型は復元専用表に書かない。未検査入力の検査ではこの表を参照しない。
- 両経路とも、未束縛の添字のある入口と、再生のために局所変数の識別子を保存する処理では従来の経路を使う。深さと作業量の上限は変更していない。

LinuxでLean 4.38.0-rc1とlean4export 3.2.0の実行ファイルを同じディレクトリに置き、次のコマンドで検証する。出力先はテスト用ディレクトリを指定する。

```sh
python3 verify_telescopes.py ./ayu /path/to/lean/bin /path/to/probes
```

`TelescopeProbes.lean` の正例を出力し、各例の参照先を1か所だけ変更する。依存するlet、途中で別名を展開する期待型、証明引数の型復元、24段の境界をまたぐ2例を含む。公式 `leanchecker --from-export` は5件受理・5件拒否。通常、束縛のみ、検査済み適用のみ、併用の4構成で各5件受理・4件拒否・1件保留。26段の `throughChunk` で証明を自然数に差し替えた例は保留、`throughChunkEq` で異なる等式の証明に差し替えた例は拒否。どの反例も受理していない。

#### 一括化の比較と宣言単位の再検査

試作 `440ee32`（PGOなし、GCC 15.2、SHA-256 `63bbe0464e800c7ad9e10d00d8de75b78e780f8ebcb8f0e9bbde10b7dd9171f9`）の設定を実行時に変更した。基準でも未検査の適用列には既存の `--batch-infer-application --batch-open-after=64` を使用した。適用列の列見出しは追加の**検査済み**適用を指す。単位は読込と検査を含むCallgrind 3.26.0のIr。5入力×4構成で全件受理。代表は各区間の重い宣言の依存閉包で、区間全体の測定ではない。基準と各単独設定は入力ごとに同じLinuxコア（6、8、10のいずれか）、併用はCPU 6。公式の実行命令数とは区別する。

| 入力 | 基準 | 束縛のみ | 適用のみ | 併用 | 併用の削減率 |
|---|---:|---:|---:|---:|---:|
| 先頭461,789行 | 3,515,251,830 | 3,163,835,761 | 3,513,200,297 | 3,161,583,053 | 10.06% |
| 20–30百万行の代表1 | 7,201,435,547 | 6,689,843,799 | 7,187,995,669 | 6,660,848,615 | 7.51% |
| 40–50百万行の代表1 | 55,880,225,507 | 55,036,959,728 | 55,689,019,807 | 54,308,236,328 | 2.81% |
| 70–80百万行の代表3 | 85,010,400,737 | 80,965,103,081 | 90,240,570,279 | 74,114,976,784 | 12.82% |
| 80–90百万行の代表1 | 23,827,162,192 | 23,762,136,809 | 23,827,536,582 | 23,761,878,300 | 0.27% |

別実行で計測した `open + batch_substitute` の訪問数は次の通り。

| 入力 | 基準 | 束縛のみ | 適用のみ | 併用 |
|---|---:|---:|---:|---:|
| 先頭461,789行 | 6,749,448 | 6,022,531 | 6,752,087 | 6,024,442 |
| 20–30百万行の代表1 | 14,935,305 | 13,980,194 | 14,944,755 | 13,974,159 |
| 40–50百万行の代表1 | 142,017,609 | 140,393,914 | 142,172,411 | 139,064,528 |
| 70–80百万行の代表3 | 161,222,187 | 151,261,757 | 176,021,571 | 145,185,812 |
| 80–90百万行の代表1 | 52,088,934 | 51,957,842 | 52,088,452 | 51,957,210 |

代表3で基準→適用のみ→併用の順に、通常推論表の命中は20,808→20,855→21,052、復元専用表の命中は276,501→161,209→135,929、両表のミスは1,017,916→1,556,469→1,286,794。併用では新規一時項が91,163,572→57,749,429に減り、同じCPU 6での各1回のCPU時間は基準12.03秒、束縛のみ10.13秒、適用のみ11.19秒、併用8.15秒。適用のみのIrは6.15%増で、単独採用は見送った。ログは `profile/telescope-eight/{461,20,40,70,80}-{base,bind,app,both}*`。

この試作を併用設定でPGO学習したところ、Mathlibの25,590,209行目 `_private.Mathlib.Algebra.Lie.CartanCriterion.0.LieModule.isNilpotent_derivedSeries_of_traceForm_eq_zero_aux` で作業量の上限に達した。反例 `bvar-index-overflow` でも66,572行目で深さ上限に達し、従来は67,208行目で拒否した入力が保留になった。どちらも判定を返す前に、一括化の試行で使った一時領域を破棄し、その宣言だけ両オプションを無効にして従来の全経路で検査し直すよう修正した。通常の宣言で一括化を試すのは先行検査と優先再試行まで。失敗は受理・拒否の根拠にせず、後続の宣言で設定を復元する。再検査した宣言数は `--stats` の `telescope_fallbacks` に出力する。

#### 採用版の全体検査

修正後のソースからGCC 15.2でPGOを再学習した。学習は先行比較上限4,096と両方の一括化を有効にして、独立51件のみを使用した。バイナリのSHA-256は `fb234d43db9e2fd000b0fb0d03d90e518d26f70810d394674b22533312e76e8d`。入力SHA-256 `69b9d2463f562f5aef126a74b64629fe55922370edccbbf00540c9c25a46c290` を照合し、同じLinux CPU 10、15 GiB、スワップなし、アイドル優先度で併用→両方オフの順に各1回検査した。両構成とも全118,667,316行・820,355宣言を受理し、1,000万行ごとの11地点で宣言数も一致した。読込と全再試行を含む。

| 設定 | CPU秒 | 壁時計秒 | 最大RSS (KiB) | 逐次再試行 | 従来の代入順で再検査した宣言 |
|---|---:|---:|---:|---:|---:|
| 両方オフ | 412.46 | 412.52 | 2,508,764 | 1,270 | 0 |
| 併用 | 341.83 | 341.87 | 2,528,648 | 1,143 | 44 |

同一バイナリで70.63 CPU秒（17.12%）短縮した。各1回の差には測定のばらつきが含まれる。30–40百万行は32.958→22.678秒、70–80百万行は47.936→40.152秒。80–90百万行は44.028→45.700秒に増えた。代表入力と全区間の結果は必ずしも一致しない。

同じPGOバイナリで両構成をCallgrindで再検査した。入力ごとに同じコアを使い、全10試行を受理した。

| 入力 | 両方オフのIr | 併用のIr | 削減率 |
|---|---:|---:|---:|
| 先頭461,789行 | 2,794,137,140 | 2,526,829,780 | 9.57% |
| 20–30百万行の代表1 | 5,782,237,738 | 5,376,666,386 | 7.01% |
| 40–50百万行の代表1 | 45,202,313,186 | 44,060,625,461 | 2.53% |
| 70–80百万行の代表3 | 69,000,422,633 | 60,608,645,083 | 12.16% |
| 80–90百万行の代表1 | 19,603,238,566 | 19,553,086,224 | 0.26% |

`run-arena.sh` で両方を採用した。起動スクリプト経由の小規模493件は正例244受理・14保留、反例156拒否・79保留、誤判定・エラー・時間切れ0件。前版のファイル単位の判定と全件一致し、`bvar-index-overflow` は4構成とも67,208行目で拒否した。独立51件は4構成とも受理26・拒否7・保留18。追加の10件も試作と判定が一致した。ログは `profile/telescope-eight-resume/` の `mathlib-{both,base}.*`、`*-ir.cg`、`final-wrapper.json`、`final-pgo-probes.txt`、`final-check.json`。公式全テストの完走、全体ハードウェア命令数、Arena順位は未確認。

### 先行比較の打ち切り、簡約、型のキャッシュ

#### 打ち切りで例外を使う範囲

`--soft-spine-limit` は同じ頭部を持つ適用の先行比較を有効にし、上限到達時に進行中の探索を未決にする。最初の超過で打ち切り回数を更新する。処理中の代入や簡約から比較へ戻ると探索を終了し、最も外側の先行比較を抜けて通常の展開へ戻る。追加消費が4,096 workに達する場合や、入れ子の型検査で未決を拒否と誤認し得る場合は例外で脱出する。宣言全体の作業量上限は変えない。

未決の間は否定結果、WHNF、推論結果を新規にキャッシュしない。打ち切りをまたいだ比較の否定結果も再利用しない。通常の宣言で先行試行が失敗した場合、従来の検査経路へ切り替える際にこの方式も解除する。診断には `--stats --search-stats` を使う。

GCC 15.2のPGOなしの初期試作で、上限4,096、同じバイナリ内で切り替えた。例外は先行比較上限の例外を捕捉した回数。Irは読込と検査を含むCallgrindの命令参照数で、診断カウンタの集計は別実行。

| 入力 | 例外のみの回数 | 変更後の例外回数 | 例外のみのIr | 変更後のIr | 増減 |
|---|---:|---:|---:|---:|---:|
| 先頭461,789行 | 235 | 71 | 3,291,097,468 | 3,354,101,833 | +1.91% |
| 40–50百万行の代表1 | 17,637 | 5,882 | 56,907,003,350 | 60,106,000,424 | +5.62% |
| 70–80百万行の代表3 | 21,101 | 1,045 | 76,269,979,266 | 70,470,776,150 | −7.60% |

代表3の上限到達22,298回のうち、比較関数へ再入する前に探索を抜けたものは14,910回（例外を含む）。再入までの追加workが1–8、9–64、65–512、513–2,048、2,049–4,096の順で671、1,927、4,221、562、7回。40–50百万行の代表1では17,093回のうち再入なし16,934回。各区分は20、58、70、11、0回。例外の減少と検査全体の短縮は一致しなかった。

```sh
python3 verify_spine_limits.py ./ayu /path/to/lean/bin /path/to/spine-probes
```

`SpineLimitProbes.lean` から同じ型の引数を2回検査する例、η変換、簡約で現れるλを使う例を生成する。2番目の証明引数の参照先だけを変更して反例を作り、公式Leanの `leanchecker --from-export` に正例3件の受理と反例3件の拒否を確認させる。先行比較上限1、8、64、4,096、例外とフラグ、推論・型変換・単項代入キャッシュの有効と無効を組み合わせる。上限1、8、64では各入力で打ち切り発動も検査する。PGO版の96試行で正例48回受理、反例32回拒否、16回保留。保留はすべてη変換の反例だった。

#### 簡約で現れたλの一括代入

80–90百万行の代表1で、簡約中の単項代入43,604,884訪問の内訳はletが3,930,093、1引数βが39,674,791。関数側を簡約した結果が連続したλなら外側の未消費引数もまとめて代入し、引数を消費した内側の結果をWHNF表に書かない試作を行った。85,113組・173,860引数を処理し、1引数βの訪問数は38,694,799に減った。PGOなしの同一バイナリでIrは25,335,140,975→25,254,550,955（0.32%減）。効果が小さく、標準実装への追加を見送った。試作は `6b739f5` の `--batch-exposed-beta`。

#### キャッシュ容量を独立に変更

`--infer-cache-bits=N` と `--universe-cache-bits=N` で、型推論と宇宙の代入表を個別に調整する。Nは12–16、指定しない場合は各4,096枠。検査済み適用の復元専用表は既存の `--wide-cache-bits` の対象で、ここでの型推論表とは別。世代と完全なキーの照合は共通。

PGOなし、同一バイナリでの主な検索経路の計測。衝突は同じ宣言の試行中に別のキーが入っていたミス、初回はその世代で空の枠へのミス。型推論表の数値は `cache_event` を通る推論要求に限り、型復元の接頭辞探索等は含まない。

| 代表・対象表 | 枠数 | 命中 | 初回 | 衝突 |
|---|---:|---:|---:|---:|
| 70–80百万行の代表3・宇宙 | 4,096 | 5,886,352 | 14,693,631 | 11,945,666 |
| 同上 | 16,384 | 5,512,722 | 19,629,235 | 5,109,519 |
| 同上 | 65,536 | 5,382,900 | 21,899,680 | 2,569,269 |
| 40–50百万行の代表1・型推論 | 4,096 | 1,632,747 | 803,162 | 1,015,080 |
| 同上 | 16,384 | 1,563,683 | 1,038,697 | 641,046 |
| 同上 | 65,536 | 1,547,067 | 1,336,105 | 314,777 |

診断を外したLinux CPU 8での各2回の平均CPU秒。実行順は表の左から右、次に逆順。全24試行で受理。単独変更では他方を4,096枠に固定した。

| 代表 | 両方4,096 | 宇宙16,384 | 宇宙65,536 | 推論16,384 | 推論65,536 | 両方65,536 |
|---|---:|---:|---:|---:|---:|---:|
| 70–80百万行の代表3 | 8.770 | 8.265 | 7.625 | 8.770 | 8.795 | 7.510 |
| 40–50百万行の代表1 | 8.430 | 8.130 | 8.080 | 7.155 | 6.785 | 6.755 |

#### PGO版の比較

GCC 15.2、ソース `9a3b249`、バイナリSHA-256 `d713adce7608f704df67526ac5dceb9e5908590291f6b284fd3334c21bda5424`。学習は独立51件、両表を65,536枠、先行比較上限4,096、打ち切りは従来の例外方式とした。学習にArenaの入力は使っていない。計測では同じバイナリで次の設定だけを変えた。

- 基準は両表4,096枠、従来の例外方式。
- 表拡大は `--infer-cache-bits=16 --universe-cache-bits=16`。
- 打ち切り変更は `--soft-spine-limit`。併用では表拡大と打ち切り変更の両方を指定した。

Linux CPU 10、アイドル優先度、15 GiB、スワップなし。固定Mathlib入力のSHA-256を照合。表拡大→併用→基準の順に実行し、次に逆順で再測定した。打ち切り変更単独は逆順測定の後に1回だけ実行した。各回とも入力読込から全118,667,316行・820,355宣言の受理まで。CPU秒はuserとsysの和。

| 設定 | CPU秒 1回目 | CPU秒 2回目 | CPU秒 平均 | 壁時計秒 1回目 / 2回目 | 最大RSS KiB 1回目 / 2回目 |
|---|---:|---:|---:|---|---|
| 基準 | 310.79 | 302.44 | 306.615 | 310.86 / 302.47 | 2,529,028 / 2,528,944 |
| 表拡大 | 332.93 | 274.79 | 303.860 | 332.98 / 274.82 | 2,528,484 / 2,528,476 |
| 併用 | 329.42 | 269.78 | 299.600 | 329.47 / 269.82 | 2,535,188 / 2,535,348 |
| 打ち切り変更のみ | 286.91 | — | — | 286.96 / — | 2,529,880 / — |

併用の平均は基準より2.29%、表拡大のみより1.40%短い。併用は表拡大のみより両回とも短かったが、基準に対しては1回目が遅く、2回目が速い。別コアでの計測ジョブ数も変動した。打ち切り回数・逐次再試行数・従来経路での再検査数は同じ設定の2回でそれぞれ一致した。CPU差のすべてを実装変更による短縮とは判断できない。

Callgrind 3.26.0で読込から検査完了までのIrを測定した。各入力で3構成とも受理した。

| 入力 | 基準 | 表拡大 | 併用 | 表拡大→併用 |
|---|---:|---:|---:|---:|
| 先頭461,789行 | 2,541,693,615 | 2,540,652,283 | 2,586,175,213 | +1.79% |
| 20–30百万行の代表1 | 5,413,539,394 | 5,695,327,541 | 5,663,174,710 | −0.56% |
| 40–50百万行の代表1 | 44,140,808,557 | 42,148,443,784 | 44,411,769,947 | +5.37% |
| 70–80百万行の代表3 | 60,941,915,259 | 53,463,190,254 | 49,227,504,333 | −7.92% |
| 80–90百万行の代表1 | 19,537,091,207 | 19,617,281,488 | 19,640,108,258 | +0.12% |
| 5入力の合計 | 132,575,048,032 | 123,464,895,350 | 121,528,732,461 | −1.57% |

5入力の合計では併用が基準より8.33%少なかった。効果は70–80百万行の代表3に集中している。各依存閉包には重複があり、Mathlib全体の削減率として外挿できない。`5c2656f` で併用を採用した。公式ハードウェア命令数による優位性は未確認。

小規模493件では、表拡大だけの起動スクリプトと併用の直接実行で、いずれも `cd25ac4` と同じファイル単位の判定だった。正例244受理・14保留、反例156拒否・79保留。誤判定・時間切れ・エラー0。独立51件は基準・表拡大・併用で受理26・拒否7・保留18。採用した起動スクリプトのオプションと併用の直接実行の設定が一致することを照合し、追加の独立6件を再検査した。

ログは `profile/spine-nine/`。診断は `{40,70,80,461}-{base,soft}.log`、`*-cache-*.log`、`*-trial-*.time`。PGO版は `mathlib-*`、`reverse-*`、`*-pgo-*-ir.cg`、`final-wrapper.json`、`combined.json`、`pgo-probes/results.json`。

#### 旧版と採用版の交互測定

設定比較中に他コアの負荷が変わったため、ayuの別のベンチマークを重ねず、旧版→採用版→旧版→採用版と交互に検査した。上の設定比較とは別の4回である。同一Linuxホスト、CPU 10、15 GiB、スワップなし、アイドル優先度。固定MathlibのSHA-256と両バイナリのSHA-256を確認した。読込から検査終了までの全時間で、全宣言の受理と1,000万行ごとの11地点での検査済み宣言数の一致も確認した。

| PGOバイナリ | CPU秒 1回目 / 2回目 | 平均CPU秒 | 壁時計秒 1回目 / 2回目 | 最大RSS KiB 1回目 / 2回目 |
|---|---:|---:|---:|---:|
| 旧版 `cd25ac4` | 285.38 / 285.24 | 285.31 | 285.43 / 285.28 | 2,528,988 / 2,528,728 |
| 採用版・併用 | 269.59 / 271.27 | 270.43 | 269.63 / 271.31 | 2,535,408 / 2,535,148 |

平均CPU時間の短縮は14.88秒（5.22%）。旧版の記録341.83秒と採用版の最速値を直接比べると過大評価になる。70–80百万行の区間平均は33.023→27.412秒、80–90百万行は35.406→36.220秒。打ち切り回数は696,141→647,671、逐次再試行は1,143→1,130、従来経路での再検査はいずれも44宣言。打ち切り回数には例外を使わずに終了した探索も含む。

ログは `profile/spine-nine/control-{cd25ac4,current1,old2,current2}.{log,time}`。この併用版のPGO学習条件を再現する場合は、`5c2656f` の `run-arena.sh` から学習時だけ `--soft-spine-limit` を外し、計測時に戻す。

### 先行比較の打ち切り後に簡約を止める実験

`4315c42` で `--stop-expired-whnf` を追加した。`--soft-spine-limit` による先行比較が予算を消費したら、弱頭正規形（WHNF）を求める処理からも早く戻る。反復処理の途中で未適用の引数が残る場合は、元の適用式を返す。先行比較の結果は未決として捨て、通常の展開を続ける。中断した簡約の結果はキャッシュに保存しない。関数型・ソート・射影の型の形が必要な箇所では、中断を検知して先行比較を抜ける。

先行比較自体の予算 `--spine-work=4096` と宣言全体の予算は固定した。予算超過後、強制的に例外で抜けるまでの猶予だけを `--spine-grace=N`（1～4,096、既定4,096）で変えられる。

| 別実行の診断 | 基準の例外回数 | WHNF停止のみ | 猶予512のみ | 両方 | WHNF停止のみでの早期リターン数 |
|---|---:|---:|---:|---:|---:|
| 40–50百万行の代表1 | 5,768 | 10 | 12,341 | 1,283 | 73,844 |
| 70–80百万行の代表3 | 1,032 | 219 | 3,593 | 879 | 23,659 |

`--search-stats` の `throws` は例外で抜けた回数、`stopped_whnf` は簡約から早期に戻った回数。1回の打ち切りで複数の簡約から戻ることがある。上の8試行では宣言の再検査は0件だった。

`verify_spine_limits.py` では独立した正反例6件をLeanで照合し、比較予算4,096・1・8・64、キャッシュ有無、即時例外と猶予ありの組を検査した。上の4構成に加え、WHNF停止を含む2構成では `--iterative-whnf-spines --whnf-path-cache` 付きでも実行した。各構成96試行の内訳は正例48受理、反例32拒否・16保留。全6構成で試行ごとの判定が一致した。WHNF停止を指定した場合、キャッシュ有無の双方で実際に中断したことも検証した。

#### 5入力の命令参照数

GCC 15.2で独立51件を使い、`5c2656f` の起動設定でPGOを学習した。Arena入力は学習に使っていない。`4315c42` の同一バイナリ（SHA-256 `5048907531dc87db482e232557db210a8a746ab9b0b190469f9e032897e7480f`）で実行時オプションを変え、Callgrind 3.26.0のIrを読込から受理まで計測した。基準はWHNF停止なし、猶予4,096。各代表は該当区間の宣言の依存閉包で、区間全体ではない。

| 入力 | 基準 | WHNF停止のみ | 猶予512のみ | 両方 | 基準→WHNF停止のみ |
|---|---:|---:|---:|---:|---:|
| 先頭461,789行 | 2,607,950,450 | 2,521,141,751 | 2,563,643,177 | 2,521,142,009 | −3.33% |
| 20–30百万行の代表1 | 5,711,214,702 | 5,665,009,811 | 5,689,707,926 | 5,665,074,648 | −0.81% |
| 40–50百万行の代表1 | 44,836,681,710 | 39,130,921,300 | 42,400,765,458 | 39,448,212,672 | −12.73% |
| 70–80百万行の代表3 | 49,714,515,586 | 46,985,067,355 | 48,304,360,928 | 47,445,690,906 | −5.49% |
| 80–90百万行の代表1 | 19,754,924,504 | 19,703,385,599 | 19,732,162,479 | 19,703,386,852 | −0.26% |
| 合計 | 122,625,286,952 | 114,005,525,816 | 118,690,639,968 | 114,783,507,087 | −7.03% |

全20試行とも受理し、各入力の行数、宣言数と宣言再検査数（0）が構成間で一致した。5入力すべてでIrが最小のWHNF停止のみを選び、猶予は4,096のままにした。旧PGOバイナリ（`5c2656f` の起動設定）との比較では合計121,528,732,461から6.19%減。内訳は表の順に−2.52%、+0.03%、−11.89%、−4.56%、+0.32%で、2入力は増えた。代表間の依存宣言には重複があり、全体の命令数や公式スコアには換算できない。

計測中はCPU 4で査読用の旧版の全体Callgrind計測が同居した。こちらの比較はCPU 10とCPU 8→12の2系列で、40–50百万行の代表1のWHNF停止のみの測定中に競合を避けるため自分のジョブをCPU 8から12へ移した。Callgrind実行中の経過時間は比較に用いていない。

#### 固定Mathlibと回帰検査

Linux CPU 10、アイドル優先度、15 GiB、スワップなし。入力SHA-256 `69b9d2463f562f5aef126a74b64629fe55922370edccbbf00540c9c25a46c290` を確認した。同じPGOバイナリでWHNF停止あり→なしの順に各1回、読込から検査完了までを計測した。両方とも全118,667,316行・820,355宣言を受理し、1,000万行ごとの11地点で旧版とも検査済み宣言数が一致した。

| 構成 | CPU秒 | 壁時計秒 | 最大RSS KiB | 比較打ち切り | 逐次再試行 | 従来経路での宣言再検査 |
|---|---:|---:|---:|---:|---:|---:|
| WHNF停止あり | 276.68 | 276.71 | 2,521,192 | 649,251 | 1,120 | 43 |
| WHNF停止なし | 315.02 | 315.08 | 2,535,460 | 647,671 | 1,130 | 44 |

全体計測中にはCPU 4の査読用ジョブに加え、CPU 12の代表入力計測と回帰検査が時間帯により同居した。CPU秒は大幅な悪化がないかを見るための参考値。独立51件は4構成の全件で同一判定（26受理・7拒否・18保留）だった。

小規模493件の終了値は `profile/spine-nine/combined.json` とファイル単位で一致した。正例は244受理・14保留、反例は156拒否・79保留。誤判定・時間切れ・エラーは0件。公式全テストの完走は未確認。`run-arena.sh` に `--stop-expired-whnf` を追加し、計測時の実効オプションと一致することを確認した。起動スクリプト経由で独立6件を再検査し、正例3受理・反例2拒否・1保留だった。

ログは `profile/spine-ten/`。5入力のSHA-256は `inputs.json`、各構成の計測は `{461,20,40,70,80}-{base,stop,short,both}-ir.{log,cg}`、全体は `mathlib-{stop,base}.{log,time}`、回帰検査は `stop-corpus.json`、`final-pgo-probes.txt`、`wrapper-check.json`、`check-*/results.json`、`iter-*/results.json`。この測定のPGO学習時は `--stop-expired-whnf` を無効にした。次節の基準版では早期停止を有効にして再学習した。

### Arena用設定の固定と一括代入の葉の処理

事前に決まる設定だけを固定し、プロファイル記録先をコンパイル時に無効にした。固定版の一括代入は束縛変数の葉を呼び出し元で処理する。束縛を越える添字の調整、作業量の加算、深い項での反復処理を維持した。再試行で切り替わるオプションは固定していない。スタック保護・制御フロー保護・FORTIFYを外す案は採用しなかった。GCC 15.2の既定の保護設定を両版で使用した。

基準は `ec5dbdf`。両版とも早期停止を含む同じ起動設定、同じ独立51件でPGOを学習した。バイナリのSHA-256は基準 `a0a7e0ba1b6973e5a26109b32755b58d226ff3447b3d11f4f7d0ef81dad6c3c9`、固定版 `6d251c1ef73e0d36bcf00cb21660db8e04ab189c954c58382ed3419501bb1ab6`。固定版のビルドでは `CPPFLAGS` に `-DSCOPECHECK_ARENA` を追加した。

#### Callgrind 3.26.0 の命令参照数

読込から検査完了まで。基準はLinux CPU 12、固定版はCPU 14。5入力とも両版で受理し、`--stats` の時間を除く全項目が一致した。入力は `profile/spine-ten/inputs.json` に記録したものと同じ。区間の代表は宣言の依存閉包で、互いに重複するため、合計の減少率を全体の見積もりには使えない。

| 入力 | 基準 Ir | 固定版 Ir | 削減率 | 一時項再利用回数（共通） |
|---|---:|---:|---:|---:|
| 先頭461,789行 | 2,523,212,064 | 2,145,480,067 | 14.97% | 2,016,676 |
| 20–30百万行の代表1 | 5,669,077,285 | 4,854,480,940 | 14.37% | 4,552,015 |
| 40–50百万行の代表1 | 39,117,300,512 | 32,834,129,526 | 16.06% | 57,071,958 |
| 70–80百万行の代表3 | 47,003,965,355 | 39,370,503,181 | 16.24% | 54,226,483 |
| 80–90百万行の代表1 | 19,729,287,450 | 17,609,292,283 | 10.75% | 4,991,190 |
| 合計 | 114,042,842,666 | 96,813,885,997 | 15.11% | — |

40–50百万行の代表1で `open_batch_uncached` の呼出回数は108,302,555→72,347,571、自己Irは18,307,431,677→14,307,859,588。70–80百万行の代表3では114,409,007→70,974,265回、自己Irは19,550,935,956→14,931,993,671。呼び出し元に移った処理も含めて上表の総Irで評価した。PGOによるインライン化も影響するため、設定固定・診断除去・葉の処理それぞれの寄与は分離していない。

#### 固定Mathlib全体の確認

入力SHA-256を確認し、固定版 `fd82736` →基準版 `ec5dbdf` の順で各1回実行した。Linux CPU 14、アイドル優先度、15 GiB、スワップなし。読込と再試行込みで両版とも全118,667,316行・820,355宣言を受理した。時間とメモリを除き、1,000万行ごとの11地点と最終統計が一致した。逐次再試行1,120回、比較打ち切り649,251回、従来経路での再検査43件、一時項再利用2,491,758,667回。

| ビルド | CPU秒 | 壁時計秒 | 最大RSS KiB |
|---|---:|---:|---:|
| 基準 | 301.72 | 301.76 | 2,521,156 |
| 固定 | 298.55 | 298.60 | 2,520,976 |

CPUの差は3.17秒（1.05%）。CPU 4では旧バイナリの査読用Callgrindが同居し、CPU 12でも時間帯ごとに検証やビルドが動いていた。CPU時間のばらつきに対して差が小さく、全体の速度向上は断定できない。外部基準のlean-meatは同一入力の別測定で69.98 CPU秒、固定版はその約4.27倍。公式の順位評価には使えない。

#### 回帰検査

診断版と固定版を `run-arena.sh` で動かすと、独立51件で26受理・7拒否・18保留が一致した。固定値に反する指定や非対応の診断オプション20通りで、ファイルを開く前にオプション名を表示して終了値3を返した。

小規模493件では診断版・固定版とも、旧版 `profile/spine-ten/stop-corpus.json` と全ファイルの終了値が一致した。正例244受理・14保留、反例156拒否・79保留。誤受理・誤拒否・時間切れ・エラーはすべて0件。公式の全テストは未完了。固定5入力でのIr削減と判定の維持を根拠に、固定版をArena向けのビルドとして追加した。

依存する束縛やLetを含む正反例10件は、基準と固定版で5通りの宣言予算と2通りの設定を照合した。大容量キャッシュ指定を外し、通常の簡約と `--iterative-substitution --spine-work=1` を比較した。予算1・16・128では各20件すべて保留。1,024と8,000,000では各10受理・8拒否・2保留。全100通りで終了値が一致し、Leanに対する誤受理・誤拒否はなかった。

固定版をAddressSanitizerとUndefinedBehaviorSanitizer付きでビルドし、独立51件・上記100通り・読取78件を実行した。サニタイザの報告はなく、読取は通常版と同じ40受理・35拒否・3保留だった。`make` と `make ayu-arena` の両方が警告なしで完了し、別の作業ディレクトリで `build_pgo.py --arena` を使って再学習したバイナリは計測した固定版とバイト単位で一致した。

ログは `profile/spine-eleven/`。命令参照数は `{461,20,40,70,80}-{control,fixed}-ir.{cg,log}`、全体は `mathlib-{control,fixed}.{time,log}`、小規模検査は `{diagnostic,fixed}-corpus.json`。独立入力と予算検査は `options.log`、`budget.json`、`sanitized-budget.json`、`sanitized.log`、`sanitized-reader.log` に記録した。

### 宣言内で一括代入の呼び出し全体を再利用する

`--batch-call-bits=N` で直接写像の表を有効にする（12～18、指定なしで無効）。`--batch-call-values=N` は記録する値の個数の上限（1～12、既定12）。従来の `--batch-open-after` による部分項の表は1回の代入でのみ有効だが、この表は同じ宣言の同じ試行内で共有する。

ハッシュは格納位置だけを決める。世代、対象式ID、個数と全引数IDが一致した場合だけ結果を使う。自由な添字が参照できない外側の引数は鍵から除く。上限より多くの引数が必要な場合は通常計算に戻す。宣言の再試行では新しい世代に切り替え、世代番号が周回したら表をクリアする。

初回の消費量を記録し、再利用時にも同じ量を予算から差し引く。残り予算がその量以下の場合や、先行比較の下限に達する場合は通常の逐次チェックを通す。前回より深い呼び出しでは記録した作業量が残りの再帰深さに収まる場合にだけ使う。反復代入モードと打ち切り済みの先行比較では使わず、途中で打ち切りが発生した呼び出しも保存しない。

`--stats` の `reused_batch_calls` は呼び出し全体の再利用数、`charged_batch_work` は再利用時に差し引いた作業量。実際に訪問したノードの計測とは区別する。表への命中で一時項の作成や他の表へのアクセスが減るため、全体の探索順・打ち切り回数まで同一になる保証はない。

#### 5入力の計測

基準は `7568076` の固定版。新しい固定版のSHA-256は `e6535f059324394ba1fc51b34cbdcf205a79db4bc5c80fb7ecb95f35e3e723d3`。新しい起動設定で同じ独立51件を使いPGOを再学習した。GCC 15.2の防御設定はそのまま。入力のSHA-256を照合し、読込から検査完了までをCallgrind 3.26.0で測定した。基準は固定版の既存ログを使用したため、ビルドと学習の差も含む。

| 入力 | 基準 Ir | 再利用あり Ir | 削減率 | 再利用回数 |
|---|---:|---:|---:|---:|
| 先頭461,789行 | 2,145,480,067 | 2,138,586,802 | 0.32% | 85,630 |
| 20–30百万行の代表1 | 4,854,480,940 | 4,805,842,678 | 1.00% | 202,031 |
| 40–50百万行の代表1 | 32,834,129,526 | 30,798,807,413 | 6.20% | 2,041,552 |
| 70–80百万行の代表3 | 39,370,503,181 | 37,692,331,845 | 4.26% | 1,262,720 |
| 80–90百万行の代表1 | 17,609,292,283 | 16,896,809,209 | 4.05% | 196,717 |
| 合計 | 96,813,885,997 | 92,332,377,947 | 4.63% | — |

全5入力を受理した。依存閉包は互いに重なるので、合計の削減率をMathlib全体に外挿できない。

先頭461,789行だけでサイズも比較した。表の各欄はIr。値の上限は格納可否を変え、1枠あたりの確保量は変えない。

| 枠数 | 最大4個 | 最大8個 | 最大12個 |
|---:|---:|---:|---:|
| 16,384 | 2,157,453,694 | 2,140,131,794 | 2,138,781,772 |
| 65,536 | 2,157,895,202 | 2,139,939,295 | 2,138,586,802 |
| 262,144 | 2,160,394,052 | 2,141,676,907 | 2,140,325,803 |

この範囲では65,536枠・最大12個が最少。ほかの入力での最適サイズは未確定。

#### 同一バイナリでの全体比較

Linux CPU 14、アイドル優先度、15 GiB、スワップなし。固定入力のSHA-256を確認して `38ef2cc` の固定版で表あり→なしの順に各1回計測した。両方とも全118,667,316行・820,355宣言を受理し、1,000万行ごとの11地点で検査済みの宣言数も一致した。CPU 4では査読用の旧版の全体Callgrind計測が同居し、CPU 12では回帰検査やビルドなどが動いていた。

| 設定 | CPU秒 | 壁時計秒 | 最大RSS KiB | 比較打ち切り | 逐次再試行 | 従来経路での再検査 |
|---|---:|---:|---:|---:|---:|---:|
| 表あり | 305.85 | 305.88 | 2,512,624 | 630,669 | 1,125 | 43 |
| 表なし | 281.17 | 281.25 | 2,521,160 | 649,251 | 1,120 | 43 |

全体では58,824,303回再利用し、合計589,802,383 workを差し引いた。表ありのCPU時間が長かった。各1回の計測なので、メモリ待ちや他の要因の寄与は不明。代表入力でのIrの減少と判定の維持を根拠に表を採用した。全体の命令数に対する効果は未確認。

#### 再利用の境界テスト

小規模493件は `7568076` の固定版と全終了値が一致した。正例244受理・14保留、反例156拒否・79保留。誤受理・誤拒否・時間切れ・エラー0件。独立51件は診断版と固定版の判定が一致した。依存する束縛を含む独立正反例10件は大容量キャッシュ指定を外し、作業量上限8段階と通常・先行比較上限8・反復代入付き先行比較上限1の3設定を組み合わせた。全240通りで再利用の有無による判定差はなかった。

`verify_batch_calls.cpp` は全キーを同じ枠に衝突させ、列の順序と長さ、束縛下の変数捕捉、深さ制限、残り予算、先行比較の打ち切り、局所変数IDの再使用、世代番号の周回を検査する。診断版と固定版でASan・UBSan付きのテストを通過した。

```sh
g++ -std=c++20 -O1 -fsanitize=address,undefined -fno-sanitize-recover=all \
  -DSCOPECHECK_GMP -DSCOPECHECK_ARENA verify_batch_calls.cpp -lgmpxx -lgmp -o /tmp/ayu-test-batch
/tmp/ayu-test-batch
```

### 作業量チェックの統合

通常の検査では先行比較の予算下限が0で、正の下限を設けるのは予算を制限した先行比較だけ。そこで `step` の通常経路では残量と下限を1回比較し、下限に到達したときだけ宣言全体の予算切れと先行比較の打ち切りを区別する。深さ制限を先に調べる順序と、先行比較を抜ける際に下限を0に戻す処理は維持した。

統合版のPGOバイナリSHA-256は `578b9cd1aa7e0d67dfe862eba179c3d1b09cb79e124f9bc259c05c9b1052bfb1`。固定MathlibをLinux CPU 14で検査し、全118,667,316行・820,355宣言を受理した。CPU 271.57秒、壁時計271.89秒、最大RSS 2,512,740 KiB。宣言内の再利用のみを有効にした版と、1,000万行ごとの11地点および最終統計が時間・メモリを除きすべて一致した。各1回のため、CPU時間差だけで改善量は判断できない。

#### ビルド差と設定差を分けた比較

先の旧版比較に加えて、`38ef2cc` の同一バイナリで `--batch-call-bits=16` の有無を比較した。統合版は同じ学習条件で別途ビルドした。単位はCallgrindのIr。5入力すべてで3構成とも受理した。

| 入力 | 表なし | 表あり | 表あり＋判定統合 | 表の効果 | 統合の追加効果 |
|---|---:|---:|---:|---:|---:|
| 先頭461,789行 | 2,171,037,851 | 2,138,586,802 | 2,087,382,490 | −1.49% | −2.39% |
| 20–30百万行の代表1 | 4,900,046,438 | 4,805,842,678 | 4,701,894,009 | −1.92% | −2.16% |
| 40–50百万行の代表1 | 33,142,783,159 | 30,798,807,413 | 29,970,358,819 | −7.07% | −2.69% |
| 70–80百万行の代表3 | 39,674,541,006 | 37,692,331,845 | 36,562,369,440 | −5.00% | −3.00% |
| 80–90百万行の代表1 | 17,599,480,494 | 16,896,809,209 | 16,643,123,130 | −3.99% | −1.50% |
| 合計 | 97,487,888,948 | 92,332,377,947 | 89,965,127,888 | −5.29% | −2.56% |

表ありと統合版は、各入力で時間を除く検査統計が一致した。両変更を含む統合版の合計は、旧版 `7568076` の96,813,885,997 Irから7.07%減。上表の各列の比と旧版からの比では分母が異なる。公式のハードウェア命令数は未測定。

統合版の固定ビルドで小規模493件、独立51件、作業量の境界240通りを再検査し、表ありの統合前と各終了値が一致した。ログは `profile/batch-twelve/`。命令参照数は `{461,20,40,70,80}-{off,memo,step}-ir.{log,cg}`、全体は `mathlib-{off,memo,step}.{log,time}`、検証は `{memo,step}-corpus.json`、`{budget,step-budget}.json`、`unit*.log`、`step-unit.log`、`step-options.log`。

同じ統合後のソースで診断版も再ビルドした。固定版・診断版は小規模493件すべてで終了値が一致し、正例244受理・14保留、反例156拒否・79保留、誤判定・時間切れ・エラー0件だった。独立51件でも26受理・7拒否・18保留が一致した。固定版の境界テストはASan・UBSanを有効にして再実行した。ログは `final-diagnostic-corpus.json`、`final-options.log`、`step-sanitized-unit.log`。小規模パックには公式の全入力は含まれない。

別の試作では単項代入の束縛変数を呼び出し元で処理し、シフト量が0または置換値が閉じている場合に `lift` を省略した。先頭461,789行で2,087,382,490→2,079,914,414 Ir（0.36%減）、20–30百万行の代表1で4,701,894,009→4,683,909,908 Ir（0.38%減）。この2入力での効果が小さく、全体検査には進めず採用を見送った。ログは `{461,20}-leaf-ir.{log,cg}`。

### コンパイラのプロファイル誘導最適化

Linux、Python 3、C++20対応GCC、GMPの開発用ファイルを用意し、次のどちらかを使う。1行目はリポジトリ内で生成する合成入力2件だけを使う。2行目は `verify_kernel_probes.py` の出力ディレクトリと、標準出力を保存したJSONレポートを使う。

```sh
python3 build_pgo.py --output ayu-synthetic
python3 build_pgo.py --probes path/to/probes path/to/probes.json --output ayu-probes
```

毎回専用の一時ディレクトリを作り、同一コンパイラ、同一バイナリパスで学習と再ビルドを行う。再検査の終了値が一致したときだけ指定先へ配置する。`.gcda` は配布しない。コンパイルには `CXX`、`CPPFLAGS`、`CXXFLAGS`、`LDFLAGS`、`LDLIBS` を指定できる。固定した[公式ワークフロー](https://github.com/leanprover/lean-kernel-arena/blob/cb9adefe39a8b3a42d32e19212dfa4da45fa6ea8/.github/workflows/build-and-deploy.yml) はテスト生成より先にチェッカーをビルドする。[Nix環境](https://github.com/leanprover/lean-kernel-arena/blob/cb9adefe39a8b3a42d32e19212dfa4da45fa6ea8/flake.nix) にPythonとGMPは含まれるが、公式ランナーでのビルドと性能は未検証。ローカルのGCC 15.2では合成2件、独立51件の両方で学習時と最適化後の終了値が一致した。

GCC 15.2で `-fprofile-generate` と `-fprofile-use` を使い、ayu自身の独立検証用に生成した51入力から分岐と呼び出しの頻度を取得した。公式Arena入力は学習に使っていない。カーネルのコードと検査オプションは基準版と共通。Linux CPU 8の15 GiB枠で各2回交互に検査したCPU中央値は、70–80百万行の代表で45.72秒から39.50秒、80–90百万行の代表で21.77秒から19.25秒。いずれも全試行で受理した。

再現する場合は `verify_kernel_probes.py` で独立入力を生成する。GMP対応ビルドに `-fprofile-generate=/absolute/path/to/gcda` を加え、その入力を検査させる。次に同じ出力パスを使い、そのフラグを `-fprofile-use=/absolute/path/to/gcda -Werror=missing-profile -fprofile-correction` に置き換えて再ビルドする。計測したバイナリのSHA-256は `9bc037297a737c0b08ce90265bfcf7773a5831b19eb3acc686d95089a4fbb93b`。

固定Mathlib先頭461,789行（SHA-256 `863143e506fe8b1c1ddca997fb28daac008b808dff2ac90a867cd3628ec5c2c8`）では、Callgrindの命令参照数が4,327,265,545から3,427,386,217に減った（20.8%減）。同じコアとCallgrindで同じ入力を検査した固定Leanは8,747,769,359命令参照だった。全構成が受理した。これは同じ短い入力を使う計測器上での比較で、Arenaが記録する全体命令数とは別の値。ログは `profile/independent-profile-compiler/`。

固定Mathlib全118,667,316行・820,355宣言も、Linux CPU 10・15 GiB枠で両ビルドが受理した。基準版からPGO版へのCPU時間は1,092.81秒から948.25秒（144.56秒・13.2%減）、壁時計は1,092.88秒から948.37秒、最大RSSは2,506,088 KiBから2,506,120 KiB。入力、ソース、GMPライブラリ、検査設定を揃え、各構成を1回ずつ計測した。検査カウンタも一致した。Arena起動経路からの小規模493件は、基準版とPGO版で個別の判定がすべて一致した。ログは `profile/window-diagnostics-clean/base-mathlib.*` と `profile/independent-profile-compiler/`。

同じ固定Mathlib全体を、同じLinux CPU 10・15 GiB枠で、公開手順でビルドしたlean-meatにも通した。CPU 69.98秒、壁時計70.08秒、最大RSS 14,192,928 KiBで受理した。この同一コアの比較ではayuのPGO版がCPU時間で約13.55倍。両者について公式Arena方式の命令数を比較できるローカル計測は未実施。ログは `profile/independent-profile-compiler/lean-meat-mathlib.*`。[lean-meatの公式Mathlib結果](https://arena.lean-lang.org/run/lean-meat/mathlib/)

### 同一ArenaデプロイでのMathlib全体

公式結果を2026/12/31 17:43 JST公開の revision `cb9adefe39a8b3a42d32e19212dfa4da45fa6ea8` から取得した。命令数のGは10億、Tは1兆。Arenaの順位表は60億命令あたり1仮想秒で表示する。ayu接頭辞のローカル計測値との倍率は算出していない。[公式順位表と計測方式](https://arena.lean-lang.org/)

| 順位 | チェッカー | 命令数 | 壁時計 | 最大RSS |
|---:|---|---:|---:|---:|
| 1 | [leaner](https://arena.lean-lang.org/run/leaner/mathlib/) | 33.4 G | 13.1 s | 14.0 GB |
| 2 | [lojok](https://arena.lean-lang.org/run/lojok/mathlib/) | 64.0 G | 24.4 s | 6.8 GB |
| 3 | [lean-meat](https://arena.lean-lang.org/run/lean-meat/mathlib/) | 66.6 G | 55.0 s | 13.5 GB |
| 4 | [bee-lean](https://arena.lean-lang.org/run/bee-lean/mathlib/) | 74.0 G | 65.3 s | 10.9 GB |
| 5 | [diesis](https://arena.lean-lang.org/run/diesis/mathlib/) | 83.2 G | 13.3 s | 8.9 GB |
| 6 | [doppio](https://arena.lean-lang.org/run/doppio/mathlib/) | 99.1 G | 60.7 s | 10.7 GB |
| 7 | [pluplu](https://arena.lean-lang.org/run/pluplu/mathlib/) | 155.7 G | 5.10 s | 3.7 GB |
| 8 | [sieve](https://arena.lean-lang.org/run/sieve/mathlib/) | 156.6 G | 11.1 s | 3.0 GB |
| 9 | [orleans](https://arena.lean-lang.org/run/orleans/mathlib/) | 167.9 G | 6.76 s | 5.0 GB |
| 10 | [lean-jl](https://arena.lean-lang.org/run/lean-jl/mathlib/) | 178.7 G | 1.80 min | 12.4 GB |
| 比較用 | [公式Lean](https://arena.lean-lang.org/run/official/mathlib/) | 7.2 T | 10.8 min | 5.7 GB |

Arenaの全体値では首位の命令数は公式Leanの約1/216、10位は約1/40。現在の首位基準は同じ全体入力で約334億命令を下回ること。ayuの公式順位と命令数での差は未計測。
