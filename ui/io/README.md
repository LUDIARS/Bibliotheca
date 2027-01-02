# シーンごとの IN/OUT

<!-- node ui/tools/build.mjs が作る。手で直さない -->

シーンが、どの操作に何を渡し、答えのどの欄を使うか。宣言と操作の形から作る。同じ名前の `.json` は機械が読む物、`.md` は人が読む物で、中身は同じ。

| シーン | 題 | 読む | 行う | まだ口が無い物 |
|---|---|---|---|---|
| [`book-cache`](book-cache.md) | 本の下調べ | 1 | 1 | 1 |
| [`borrow`](borrow.md) | 借りる | 2 | 1 |  |
| [`equipment`](equipment.md) | 機材 | 2 | 0 |  |
| [`my-loans`](my-loans.md) | 自分の貸出 | 2 | 1 |  |
| [`open-loans`](open-loans.md) | 貸出中の一覧 | 2 | 1 |  |
| [`returns`](returns.md) | 返却の受け付け | 2 | 1 | 1 |
