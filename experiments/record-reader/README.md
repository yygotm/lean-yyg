# 適用行の読み取りと式登録の統合

2027/1/1。固定Mathlibの全行で `--load-only` の命令参照数を **57,178,094,743 → 43,968,221,370（23.10%減）** にした。検査を有効にして別に全820,355宣言を受理した。読み取りだけの短縮率を検査込みの全体に適用することはできない。比較対象は[manifest](../universe-store/README.md)。SSSE3対応の実験ビルドとして残し、通常のビルドは変更しない。

## 費用の所在

固定Mathlibは118,667,316行、SHA-256 `69b9d2463f562f5aef126a74b64629fe55922370edccbbf00540c9c25a46c290`。manifestの全体プロファイル1,056,088,094,752 Irから、互いに重ならない3つの入口への呼び出し費用を引いた。

| 範囲 | Callgrind Ir |
|---|---:|
| Kernel::check | 995,536,096,731 |
| Export::inductive | 3,282,525,238 |
| Export::quotient | 56,763 |
| 残り | 57,269,416,020 |
| うち1行を処理するラムダの自己Ir | 30,132,223,051 |

残りは1行あたり482.60 Ir。初期化、読み取り、宣言の復号などを含む。別に測った `--load-only` は帰納型・商型の検査を呼ばず、環境への登録状況も異なるため、同一の区間ではない。

先頭1,991,821行（SHA-256 `6cb672b94415f32ffa0a91252026e89a484e741f60b082d8fa4471d97852ad27`）の `--load-only --stats` を `--dump-instr=yes` で測り、逆アセンブルした命令位置と対応させた。1行処理の自己Irは487,625,790。下表は主な命令範囲で、分岐先の低頻度経路をすべて含むものではない。

| 1行処理のうち調べた部分 | Ir | 自己Irに対する割合 |
|---|---:|---:|
| 適用行の数字の認識と変換 | 221,287,382 | 45.38% |
| キーと区切りの照合 | 36,771,580 | 7.54% |
| 重複・範囲の検査 | 21,002,632 | 4.31% |
| 適用の式登録 | 70,899,784 | 14.54% |

行末を探す `memchr` 呼び出しの68,858,275 Irはこのラムダの外。入力の式IDは既にそのまま内部の式IDなので、番号変換表への書き込みはない。[診断用スクリプト](profile_sites.py) は測定済みのバイナリとプロファイル専用で、チェッカーに組み込まない。

## 方法と境界

[record.hpp](record.hpp) と [record.patch](record.patch) で読込バッファから連続する適用行を直接処理する。LFで終わる決まった順序の `app` オブジェクトだけが対象。3整数の各桁がASCIIの0〜9であることを調べ、1〜9桁で先頭の余分な0がないこと、すべてのキー・区切り・改行位置を確認する。SSSE3の並べ替えと積和で3整数をまとめて得る。9桁目の寄与は別に足す。最も後ろの16バイト読み取りは先頭から45バイト以内で始まり、実データが64バイト未満なら処理に入らない。

式番号の連続性と両方の参照が既存の式を指すことを確かめてから、従来の適用行と同じ規則で登録する。形や参照が違えばその行の状態を変更せず既存の経路に戻す。ブロック境界をまたぐ行、最終改行のない行、汎用JSON指定、行単位の読み取り、進捗やフェーズのチェックポイント指定時も従来経路が処理する。進捗表示を入れてしまった全体実行1本はこのため中止し、表示なしで測り直した。

## 読み取りの比較

Linux、GCC 15.2.0、独自51件のPGO、Callgrind 3.26.0。1プロセスにつき1論理CPU、メモリ15 GiB、スワップなし、アイドル優先度。各1回。読み取り専用の正常な終了値は2。既存の経路に `-mssse3` を付けただけの版と、既存の `SCOPECHECK_SIMD_READER` を有効にした版を分けた。

| 入力 | manifest | コンパイラ指定のみ | 既存SIMD | 新方式 | manifest比 |
|---|---:|---:|---:|---:|---:|
| 先頭461,789行 | 328,494,942 | 328,495,810 | 317,908,703 | 282,088,626 | −14.13% |
| 先頭1,991,821行 | 1,084,105,208 | 1,084,108,571 | 1,045,267,325 | 875,019,417 | −19.29% |
| [中規模24定理の依存閉包](../universe-store/middle/README.md) | 3,653,633,185 | 3,653,625,904 | 3,531,353,103 | 2,837,694,847 | −22.33% |
| 固定Mathlib全行 | 57,178,094,743 | 未測定 | 未測定 | 43,968,221,370 | −23.10% |

全行の読み取りは481.84 → 370.52 Ir/行。2027/1/1の[固定した公式表](../../README.md#上位実装との比較)の首位leanerの総命令数33,442,591,389に対して、読み取りだけで約1.31倍。公式カウンタとCallgrindの違いがあり、これは目安に限る。

## 検査込みの比較

同じ入力について同じLinuxホストのCallgrindで読み取りから終了までを測った。[6位doppioの固定バイナリとの比較方法](../universe-store/README.md#再現方法)は共通。既存の測定値を対照にした。すべての行でScopecheckの時間を除く終了統計は基準と一致した。

| 入力 | 6位doppio | manifest | 新方式 | manifest比 | 新方式 / doppio |
|---|---:|---:|---:|---:|---:|
| 先頭461,789行 | 333,652,447 | 1,812,839,276 | 1,769,998,097 | −2.36% | 5.30倍 |
| [20代表1](../universe-store/stream/README.md) | 235,539,901 | 4,157,260,491 | 4,123,723,316 | −0.81% | 17.51倍 |
| 中規模24定理の依存閉包 | 5,675,260,798 | 47,302,737,541 | 46,514,914,150 | −1.67% | 8.20倍 |

固定Mathlibの全体検査は新方式のネイティブ実行で受理、終了値0。CPU 255.85秒（user 252.81 + sys 3.04）、経過255.87秒、最大RSS 3,920,128 KiB。他の計測と並行しており、時間の改善率は算出しない。検査込みの全Mathlibの新方式Irは未測定。Valgrindの大きな入力の一部で `brk segment overflow` の警告が出た。収集した全プロファイルのCollectedとtotalsが一致し、行数・宣言数も期待値に一致した。

## 判定の検証

- 小規模493件はmanifestの終了値と全ファイルで一致。正例244受理・14保留、反例166拒否・69保留。誤判定・エラー・時間切れはすべて0。全公式テストの網羅はしていない。
- [数字とレコード境界の試験](verify_record.cpp) はASan・UBSan付きで8,258,850件を `from_chars` による参照処理と照合した。1〜9桁の全組み合わせ、1バイトずつの全256値への置換、短い入力、先頭ゼロなどを含む。
- [読込バッファの試験](verify_stream.cpp) は汎用JSON経路と2万項の種類・全フィールド・自由変数の範囲・宇宙パラメータ依存性を照合した。19,948行が新経路を通過。重複、欠番、範囲外、不正バイトを含む45件で行の位置と項数が変わらず元の経路に戻った。既存の `verify_reader.py` も78件一致。
- [再現用スクリプト](build.sh) で公開リポジトリのコピーから作り直した実行ファイルは計測版とバイト一致。SHA-256 `5b92ea62ba0a33b8f9a7af596051263a419144222094ee0e4b84b8c51fc70f83`。

## Linuxでの再現

[manifestと同じGMPと学習用のPROBES、REPORT](../universe-store/README.md#再現方法)を用意する。変数は絶対パス。INは対象となるNDJSON、CORPUSは展開した小規模パック、出力先は空き容量のある作業領域を使う。ビルドの第1引数は `baseline`、`sse`、`simd`、`reader` のいずれか。readerの実行先にもSSSE3が必要。

```bash
set -euo pipefail
repo=$PWD
study=$repo/experiments/record-reader
work=$(mktemp -d)
bash "$study/build.sh" reader "$work/trial" "$PROBES" "$REPORT"
cd "$work/trial"
g++ -std=c++20 -O2 -mssse3 -fsanitize=address,undefined -fno-sanitize-recover=all verify_record.cpp -o verify_record
./verify_record
g++ -std=c++20 -O1 -mssse3 verify_stream.cpp -o verify_stream
./verify_stream
g++ -std=c++20 -O2 -mssse3 main.cpp -o diag
python3 "$repo/verify_reader.py" ./diag
flags=$(sed -n '/^exec "\$checker"/,$p' run-arena.sh | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
flags="$flags --bounded-spine-search"
./checker $flags --stats "$IN"
args=()
for flag in $flags; do args+=("--checker-arg=$flag"); done
python3 "$repo/check_corpus.py" ./checker "$CORPUS" --filewise --timeout 180 "${args[@]}" > corpus.json
rc=0
valgrind --tool=callgrind --callgrind-out-file=load.cg ./checker $flags --load-only --stats "$IN" 2>load.log || rc=$?
test "$rc" = 2
grep '^lines=' load.log
grep '^totals:' load.cg
```

検査込みの計測では `--load-only` を外し、終了値0を確認する。先頭461,789行と1,991,821行のmanifestおよび新方式の読み取り専用計測ではValgrindに `--dump-instr=yes` を付けた。実測のオプション順は上記と異なるが同じ設定。記録はLinuxの `profile/reader-twentyseven/` に保存した。
