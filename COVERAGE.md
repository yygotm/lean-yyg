# 固定Arena入力の判定と停止理由

> このページは `9b85914` と `a78b199` の記録。2027/1/1の深さ1,024の実験構成ではNavier–Stokes/Eulerを含む全件を実行した。[判定表](experiments/depth-comparison/matrix.tsv)と[集計](experiments/depth-comparison/README.md#採点対象503件)を参照。

[公式テスト定義](https://github.com/leanprover/lean-kernel-arena/tree/cb9adefe39a8b3a42d32e19212dfa4da45fa6ea8/tests) の採点対象503件（正268、反235）。判定自由の12件は除外。基準版は `9b85914`、変更版はリテラル検査追加版 `a78b199`。入力は実行した502件のSHA-256を公式記録と照合し、表には先頭16桁を掲載。未実行分は公式の期待ハッシュのみ。参照列は同じ公開記録の公式Leanチェッカーで、対象外は設定による実行省略を表す。

## 小規模493件のうち基準版が保留した93件

基準版で正判定した400件は全件維持。下表は最初に記録した停止理由で集計し、同じ理由に複数の原因が含まれうる。両版とも形式エラー・実行エラー・タイムアウト・誤判定は各0件。

| 分類 | 基準の正例保留 | 基準の反例保留 | 変更後の正例保留 | 変更後の反例保留 |
|---|---:|---:|---:|---:|
| 型変換 | 0 | 43 | 0 | 43 |
| 資源上限 | 12 | 8 | 12 | 8 |
| リテラル | 0 | 10 | 0 | 0 |
| 帰納型 | 2 | 8 | 2 | 8 |
| 計算規則 | 0 | 5 | 0 | 5 |
| 安全性区分 | 0 | 4 | 0 | 4 |
| 商型 | 0 | 1 | 0 | 1 |
| 合計 | 14 | 79 | 14 | 69 |

型変換の未決43件には η、商、証明無関係性、リテラル演算などが含まれる。比較不成立や予算切れだけで拒否は確定できない。資源上限は再帰深度13件、作業量7件。これら20件では公開記録の公式Leanが正例12件を受理、反例8件を拒否している。

### 共通の処理を調べる順序

1. 深さ上限のうち、`perf/args-before-unfold` とその木構造版、`perf/ite-taken-branch` の正反例を対にして、どの再帰で上限に達するかを調べる。
2. 計算規則5件は、再構成した右辺に対する引数のすり替え、自己参照、入れ子の一時名の衝突を区別する。構文の差だけで拒否しない。
3. 入れ子コンテナの共通制約に当たる正例2件と反例1件では、添字と相互帰納のどちらで止まるかを分け、正性と規則の再構成を検査する。

| 分類 | 入力 | SHA-256先頭 | 期待 | 参照 | 基準の停止理由 | 変更版 |
|---|---|---|---|---|---|---|
| 型変換 | `bad-prelude/nat-add-native` | `6281b2ecdb869ea6` | 拒否 | 対象外 | conversion outside the implemented rules | 保留 |
| 型変換 | `bad-prelude/nat-lor-sampled` | `9dfe40d049c0144a` | 拒否 | 対象外 | conversion outside the implemented rules | 保留 |
| 型変換 | `bugs/anonymous-name-bool` | `546744add1e6b847` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `bugs/anonymous-name-nat-ble` | `32535176998db153` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `bugs/binder-local-reuse-value` | `9e4415796f21ea98` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `bugs/closure-level-subst` | `ba61ad635f4a1e89` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `bugs/constlevels` | `8a2fdeb3d02a4013` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `bugs/eta-ctor-alias` | `4a909a3126221960` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `bugs/host-name-shadow` | `76a85c42edce9097` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `bugs/k-rec-conv` | `34a9477ec52faeb0` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `bugs/k-rec-nested-type-index` | `cef3b8d3638524ed` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `bugs/open-term-cache-context` | `22b9965e01a033e7` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `bugs/pi-closure-context` | `730013454f261b1c` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `bugs/str-lit-utf8-bad` | `896c9027448eedcc` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `bugs/string-fold-instance` | `901469908f65bba4` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `other/opaque-unread-arg` | `62d5e11ba97fd092` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `other/opaque-unread-arg-def` | `5056846db5f65e97` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `other/proj-of-prop` | `448fe994e8287315` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `other/str-nul` | `86c32a97c7edd5b6` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `perf/refute-cheap-first` | `3e6c10eeb94ca41f` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `perf/refute-cheap-last` | `efc962df558d257d` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/073_nEPairEta` | `f09062631db8ca5b` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/081_nEUnitEq` | `4d410616223916b4` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/082_nEUnitMk` | `bc1b5a5daf5d22fc` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/084_nPUnitEq` | `1e08666a88fb840e` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/094_nEPairMajorEta` | `4da900eb208906ef` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/132_notUnitLikeStruct` | `6979b6d9e50d2497` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/133_notUnitLikePi` | `058d405d4e7eb498` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/135_notUnitLikeNoEta` | `8e8ea44506c87de9` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/140_etaCtorNoEta` | `41e3da8075882bca` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/141_etaRecNoEta` | `1e477351e1f3fa40` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/143_quotOfPropNoProofIrrel` | `99cbd85720a9a4de` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/144_quotLiftNoProofIrrel` | `2563a37e66dcabe5` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/145_quotLiftDefNoProofIrrel` | `913dc614ddbdbfff` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/147_quotLiftTrans` | `f8ae7c704089615e` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/154_byteArrayGetWrong` | `619fa1a42cb3e480` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/156_byteArrayNe` | `ab94cae80e84ee72` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `renovation/162_stringToByteArrayLatin1` | `6c2f5a1278dc25fb` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `tutorial/100_ruleKbad` | `d8f55d9ac1e2fa32` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `tutorial/104_proofIrrelevanceBad` | `9c27d4d438fbc384` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `tutorial/110_indexedUnitEta` | `36f3b3f34cf2ef85` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `tutorial/112_indexedStructEta` | `0f33260f548d5608` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 型変換 | `tutorial/115_funEtaBad` | `bb3c478c86cb0940` | 拒否 | 拒否 | conversion outside the implemented rules | 保留 |
| 資源上限 | `bugs/binder-local-reuse-deferred` | `d33bb4443fa03ea9` | 拒否 | 拒否 | kernel recursion depth limit | 保留 |
| 資源上限 | `bugs/nat-pow-huge` | `f9884e409575a263` | 拒否 | 拒否 | kernel recursion depth limit | 保留 |
| 資源上限 | `perf/args-before-unfold` | `e92983b8b3af9afd` | 受理 | 受理 | kernel recursion depth limit | 保留 |
| 資源上限 | `perf/args-before-unfold-tree` | `042f76f388b801b7` | 受理 | 受理 | kernel recursion depth limit | 保留 |
| 資源上限 | `perf/beta-ladder` | `cb3b2dbe9b722f3b` | 受理 | 受理 | kernel recursion depth limit | 保留 |
| 資源上限 | `perf/church-numerals` | `0a41c0cbf73c9611` | 受理 | 受理 | kernel recursion depth limit | 保留 |
| 資源上限 | `perf/ite-taken-branch` | `a417b020e9229311` | 受理 | 受理 | kernel recursion depth limit | 保留 |
| 資源上限 | `perf/ite-taken-branch-bad` | `9b4c2a933f7eb454` | 拒否 | 拒否 | kernel recursion depth limit | 保留 |
| 資源上限 | `perf/let-ladder` | `a73fe6e49728e712` | 受理 | 受理 | kernel recursion depth limit | 保留 |
| 資源上限 | `perf/loop-unfolded-once-bad` | `15d5f435294ccb47` | 拒否 | 拒否 | kernel recursion depth limit | 保留 |
| 資源上限 | `perf/shared-subterm` | `8a01c16f05c86469` | 受理 | 受理 | kernel recursion depth limit | 保留 |
| 資源上限 | `perf/short-circuit-and-bad` | `8bdc24b4170960e4` | 拒否 | 拒否 | kernel recursion depth limit | 保留 |
| 資源上限 | `perf/unfold-before-literal-bad` | `95ab5e896d935069` | 拒否 | 拒否 | kernel recursion depth limit | 保留 |
| 資源上限 | `perf/gf3-matrix-product` | `fbc3dfaceb71c4f7` | 受理 | 受理 | kernel work limit | 保留 |
| 資源上限 | `perf/magma-list-deep-n36` | `c576c0f4ef28f0dc` | 受理 | 受理 | kernel work limit | 保留 |
| 資源上限 | `perf/magma-list-pair-n21` | `807917c1709c1809` | 受理 | 受理 | kernel work limit | 保留 |
| 資源上限 | `perf/proj-applied-struct-arg-bad` | `42500e586b891aa4` | 拒否 | 拒否 | kernel work limit | 保留 |
| 資源上限 | `perf/proj-applied-struct-bad` | `86c4ee63859a01b8` | 拒否 | 拒否 | kernel work limit | 保留 |
| 資源上限 | `perf/shared-type-nested` | `23b362872c949889` | 受理 | 受理 | kernel work limit | 保留 |
| 資源上限 | `perf/unit-like-eta-nested` | `cc8709d843869765` | 受理 | 受理 | kernel work limit | 保留 |
| リテラル | `bad-prelude/str-empty-type-lit` | `e0effc4bee4d24d2` | 拒否 | 対象外 | literal requires a checked constructor signature | 拒否 |
| リテラル | `bad-prelude/str-wrong-ctor-lit` | `4f8a279671e66bda` | 拒否 | 対象外 | literal requires a checked constructor signature | 拒否 |
| リテラル | `bad-prelude/nat-as-axiom-lit` | `262cb946c69dab57` | 拒否 | 対象外 | natural literal requires the certified Nat inductive | 拒否 |
| リテラル | `bad-prelude/nat-as-def-lit` | `ceda4e7056075f2d` | 拒否 | 対象外 | natural literal requires the certified Nat inductive | 拒否 |
| リテラル | `bad-prelude/nat-in-prop-lit` | `4c30cfd54f053c01` | 拒否 | 対象外 | natural literal requires the certified Nat inductive | 拒否 |
| リテラル | `bad-prelude/nat-one-ctor-lit` | `670d3591a32c2567` | 拒否 | 対象外 | natural literal requires the certified Nat inductive | 拒否 |
| リテラル | `bad-prelude/nat-swapped-ctor-order-lit` | `b6b1874ad6206246` | 拒否 | 対象外 | natural literal requires the certified Nat inductive | 拒否 |
| リテラル | `bad-prelude/nat-univ-poly-lit` | `89ffc0e91cb24854` | 拒否 | 対象外 | natural literal requires the certified Nat inductive | 拒否 |
| リテラル | `bad-prelude/nat-wrong-ctor-names-lit` | `cce28f9fa52af386` | 拒否 | 対象外 | natural literal requires the certified Nat inductive | 拒否 |
| リテラル | `bad-prelude/nat-zero-ctors-lit` | `1f465b24369f71e0` | 拒否 | 対象外 | natural literal requires the certified Nat inductive | 拒否 |
| 帰納型 | `bugs/nested-in-prop-container` | `baa7053279635cf1` | 拒否 | 拒否 | nested container requires a checked unindexed single-family declaration | 保留 |
| 帰納型 | `other/nested-binder-index` | `910be8010b981dfc` | 受理 | 受理 | nested container requires a checked unindexed single-family declaration | 保留 |
| 帰納型 | `other/nested-via-second-mutual` | `d02c7798960f5ed3` | 受理 | 受理 | nested container requires a checked unindexed single-family declaration | 保留 |
| 帰納型 | `other/nested-index-type-param` | `d65a7c04152a6bd1` | 拒否 | 拒否 | nested family depends on a constructor-local variable | 保留 |
| 帰納型 | `other/nested-container-universe` | `297f0c9c72b523aa` | 拒否 | 拒否 | nested family has a different result sort | 保留 |
| 帰納型 | `bugs/ctor-type-lambda` | `74dc3d07ac903cf3` | 拒否 | 拒否 | nonuniform constructor parameter | 保留 |
| 帰納型 | `bugs/ctor-num-fields` | `48e1f971601cb93f` | 拒否 | 拒否 | nonuniform constructor result | 保留 |
| 帰納型 | `bugs/nested-in-nonuniform` | `19d08019895d32d9` | 拒否 | 拒否 | nonuniform inductive parameter in constructor type | 保留 |
| 帰納型 | `bugs/anonymous-name-quot-lift` | `dc47aca32db43f81` | 拒否 | 拒否 | recursive occurrence in a field domain | 保留 |
| 帰納型 | `bugs/nested-negative` | `a8bbf570dd4fa809` | 拒否 | 拒否 | recursive occurrence in a field domain | 保留 |
| 計算規則 | `bugs/nat-rec-rules` | `3234bbca4aa8fa31` | 拒否 | 拒否 | recursor rule differs from derived computation | 保留 |
| 計算規則 | `bugs/nested-name-capture` | `91371f46be66ccb3` | 拒否 | 拒否 | recursor rule differs from derived computation | 保留 |
| 計算規則 | `bugs/rec-rule-ill-founded` | `97ac97e408e09d75` | 拒否 | 拒否 | recursor rule differs from derived computation | 保留 |
| 計算規則 | `bugs/rec-rule-wrong-arg` | `d9ea6e124ce8082b` | 拒否 | 拒否 | recursor rule differs from derived computation | 保留 |
| 計算規則 | `bugs/unit-rec-rule` | `f04ce31104a5bf3f` | 拒否 | 拒否 | recursor rule differs from derived computation | 保留 |
| 安全性区分 | `bad-prelude/unsafe-nat-false` | `5f910c126c0f51ed` | 拒否 | 対象外 | unsafe or partial definition | 保留 |
| 安全性区分 | `bad-prelude/unsafe-string-false` | `0415f81a1709868c` | 拒否 | 対象外 | unsafe or partial definition | 保留 |
| 安全性区分 | `tutorial/137_falseFromUnsafe` | `cd5596a42e44678d` | 拒否 | 拒否 | unsafe or partial definition | 保留 |
| 安全性区分 | `tutorial/138_falseFromPartial` | `b2e481a9aa7ff3cd` | 拒否 | 拒否 | unsafe or partial definition | 保留 |
| 商型 | `bugs/quot-bad-type` | `b5b0752c552fa779` | 拒否 | 拒否 | quotient type differs from derived telescope | 保留 |

## 小規模セット外の正例10件

| 入力 | SHA-256先頭 | Lean | 全行数 | 参照 | 基準版 | 変更版 | 状況 |
|---|---|---|---:|---|---|---|---|
| `cedar` | `787b0e0790186f14` | 4.36.0 | 15,913,292 | 対象外 | 受理 | 受理 | 完走 |
| `con-leche` | `18657ec210a349c4` | 4.37.0 | 13,112,834 | 対象外 | 保留 | 保留 | 作業量上限、3,798,263行目 `ConLeche.Frontend.scanBinderInfo_agrees` |
| `cslib` | `03c6643aae0ba149` | 4.38.0-rc1 | 48,102,808 | 受理 | 受理 | 受理 | 完走 |
| `init` | `08ba5bcf28eed731` | 4.38.0-rc1 | 7,368,427 | 受理 | 受理 | 受理 | 完走 |
| `mathlib` | `69b9d2463f562f5a` | 4.38.0-rc1 | 118,667,316 | 受理 | 受理 | 受理 | 完走 |
| `navier-stokes-euler` | `632943fca6795d48` | 4.34.0-rc2 | 28,569,038 | 対象外 | 未実行 | 未実行 | 固定版の依存ビルド未完、入力未生成 |
| `perf/grind-ring-5` | `b6a31d8cae4815d2` | 4.38.0-rc1 | 280,325 | 受理 | 受理 | 受理 | 完走 |
| `perf/unit-like-eta-fail` | `da21444ddfc76462` | 4.38.0-rc1 | 261,175 | 受理 | 受理 | 受理 | 完走 |
| `reachability` | `31d06d90f2cd6037` | 4.34.1 | 361,766 | 対象外 | 保留 | 保留 | 作業量上限、338,706行目 `Bench.Arena.path_reachable._proof_1` |
| `std` | `8eb5251da0805458` | 4.38.0-rc1 | 12,522,321 | 受理 | 受理 | 受理 | 完走 |

ConLecheの停止宣言を含む519,623行の依存閉包は、別の検査で固定Leanが受理した。ReachabilityとConLecheの全体の期待値は公式テスト定義による。両入力とも公式Leanの実行は省略されている。

変更版の合計は正例251件受理・16件保留・1件未実行、反例166件拒否・69件保留。実行分の誤受理・誤拒否は各0件。ローカルでの個別実行結果であり、Arenaの公式採点は未実施。
