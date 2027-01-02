# 計測環境と再現

[frontiersの手順](../frontiers/REPRODUCE.md)でwideと比較対象を準備し、同じ変数を設定する。wideの全量記録 wide.full と orleans.full もこの手順の出力を使う。Linux上で、作業領域は外付けSSD、メモリ上限15 GiB、スワップなし、低優先度。診断には Valgrind 3.26.0 と perf record のユーザー権限が必要。ローカル展開のValgrindを使う場合は実行前にそのbinをPATHに加え、VALGRIND_LIBに対応するlibexec/valgrindを指定する。権限やシステム設定を変更しない。

```bash
bash "$repo/experiments/wide-cost/reproduce.sh"
```

[再現スクリプト](reproduce.sh)は各測定コマンドを順番に実行する。記録時は診断、別構成のビルド、一部の検査が別のコアで同時に走っていた。性能比較では実行対象を一つずつCPU 4–7に固定した。診断の perf record は1コア。結果表のfullタグは標本に対するwideの通常検査を指し、集計時にwideと表記する。読み取り単独だけは意図的な終了値2を要求する。再現時にログの命令数やサンプリング結果が完全に同じになる保証はない。

- [isolate.py](isolate.py) が関数分離のみのsplitと、回数も数えるeventsを別々に生成する。eventsの実行時間や命令数は使わない。
- [attribute.py](attribute.py) は実行位置を関数に分類する。info.tsv の200003、317227、split列はサンプル数。wide_cg、split_cgはCallgrindの自己Ir。呼び出し辺を除外した合計とログ全体の総数を照合する。
- [parent_index.py](parent_index.py) は診断版を含まないwideから直接2案を生成する。別にVERIFY_PARENTを有効にした実行で全命中を検証する。
- [compare_cost.py](compare_cost.py) は終了統計、バイナリ、プローブの照合と比較表の集計を行う。独立試験と追加反例の結果はjoins.logとextras.tsvに出る。

SHA-256

```text
short    863143e506fe8b1c1ddca997fb28daac008b808dff2ac90a867cd3628ec5c2c8
middle   b97e1af435eaf87bbf262977c7da31f34a1a6399ac76997f196fb800430ce23d
wide     1191688ce644913a3fd1774d02cf14d0100929f887652fa4c99a50572e6dbb55
first    431240f2c1fb84aef7047f9f0c0b8f2ac3fef579840c54cdf8d1c9d942400d6d
latest   36b6f1c2f546cf1a93b011e43a9f43c1dfbc66d4ed2672171b4e2ba2fc23ffa1
orleans  192669222ffa0818b961332cece4a78ff6e30d178aef0d9c2683a4c6bfe581a9
```
