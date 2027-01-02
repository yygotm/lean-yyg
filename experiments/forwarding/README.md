# 二段のβ簡約で中間の関数適用を省く実験

2027/1/2、[stream](../rendezvous/README.md) の簡約中、代入先がさらに簡約できる呼び出しになる場合を試した。期限は19:12 JST。先頭または中間標本で総命令数が5%以上減り、独立試験で判定が維持できた場合だけ全量試験に進む。両案とも両標本で命令数が増えたので不採用。通常版と開発基準の stream は変更していない。両試作に対する全Mathlibと505件の試験は行っていない。

## 手法

[forward.py](forward.py) は独立したソースのコピーに [forward.inc](forward.inc) を挿入する。外側の関数の宇宙代入が完了し、全引数がλに対応した段階で、開く前の本体の頭を確認する。先頭が束縛変数なら実引数を取り出し、閉じたλか展開可能な定義で、引数分のλを構文上確認できる場合だけ進む。内側の本体に宇宙を代入してから、引数を一括で渡す。外側の実引数には内側の宇宙代入を適用しない。余剰引数、開いた実引数の参照、数値の専用簡約、未対応のモード等は既存経路に残す。

- slots は引数が閉じた項または束縛変数のときに限り、変数の番号を使って外側の引数列から値を転送する。
- parts は複合式の引数だけを個別に開く。内側の本体から参照できない外側の引数は作らない。どちらの案でも二つの本体をつなぐ中間の適用列は作らない。

## 実測

同じLinuxホスト・CPU 4–7、15 GiB上限、8 MiBスタック、独立51件PGO、読み込みから終了まで全スレッドの `instructions:u`。各1回、すべて受理。比較対象は[固定した10位のOrleans](../rendezvous/REPRODUCE.md)を同じ入力で実行した。部分入力での比較なので、全量の倍率には換算しない。

| 入力 | 版 | 命令数 | stream比 | Orleans比 | 経過秒 | 最大RSS KiB |
|---|---|---:|---:|---:|---:|---:|
| 先頭461,789行 | Orleans | 721,497,924 | | 1.00倍 | 0.07 | 105,928 |
| | stream | 1,463,958,328 | | 2.03倍 | 0.47 | 293,896 |
| | slots | 1,469,102,964 | +0.35% | 2.04倍 | 0.41 | 294,064 |
| | parts | 1,485,785,674 | +1.49% | 2.06倍 | 0.38 | 293,736 |
| 24定理の依存閉包7,589,002行 | Orleans | 10,274,197,544 | | 1.00倍 | 0.64 | 461,352 |
| | stream | 36,029,657,721 | | 3.51倍 | 7.38 | 558,000 |
| | slots | 36,175,052,251 | +0.40% | 3.52倍 | 8.27 | 558,044 |
| | parts | 36,405,250,147 | +1.04% | 3.54倍 | 6.98 | 557,480 |

中間標本の slots は47,075回成功し、124,244個の適用を組み立てずに済んだ。parts は334,045回成功し、1,324,830個の適用を省いた一方で、702,918個の複合引数を個別に開いた。stream の比較中の簡約回数は371,443から345,641へ6.95%減ったが、代入命令列の起動は1,760,481から1,784,921に増えた。総命令数には適用可否の判定、個別の代入と診断カウンタの費用も入っている。各要素の寄与は分離していない。

[追加試験](../rendezvous/crosscheck.py)は従来の84件に関数引数から現れるλ、複合引数、変数順・宇宙の差を含む24件を足した。公式Leanの正例30・反例78に対して3構成で受理30・拒否6・保留72が入力単位で一致した。slots は2入力、parts は4入力で転送を実行した。parts で複合引数の処理を通った入力は2件。51件の学習前後の判定も各構成で一致し、streamの記録と照合した。

## 再現

[比較元の手順](../rendezvous/REPRODUCE.md)で stream-src と stream を用意し、同じ環境と作業ディレクトリから実行する。変数も同手順に従う。

```bash
test "$(uname -s)" = Linux
for tag in slots parts;do
  python3 "$repo/experiments/forwarding/forward.py" stream-src "$tag-src" "$tag"
  python3 "$study/build_whole.py" "$tag-src" "$tag" "$PROBES" "$REPORT" "$study/rules.ayu"
  cmp stream/checks.json "$tag/checks.json"
done
python3 "$exp/crosscheck.py" --forward "$LEAN_CHECKER" "$OUT/src/run-arena.sh" stream/ayu slots/ayu parts/ayu
for tag in stream slots parts;do
  for file in "$SHORT" "$MIDDLE";do
    bash "$bench/bench36.sh" ayu "$PWD/$tag/ayu" "$file" $flags
  done
done
for file in "$SHORT" "$MIDDLE";do
  bash "$exp/bench-orleans.sh" orleans-local/pkg/orleans "$file"
done
```

実行ファイルのSHA-256は slots が `2c402bdd5babd68806df552032058661efc563df33d100f282f866abee3f6463`、parts が `546bd79bd2efbde173c16965e6ef87dc6738b2e0437d818d8074f6e2492d13db`。
