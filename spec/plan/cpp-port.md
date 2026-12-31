# C++ への移植

## 目的

Bibliotheca を Node / TypeScript から C++23 へ移す。台帳、API、画面 (ISBN のバーコードと QR のカメラ読み取りを含む)、
機材の取り込みと署名のコマンドまでを C++ にする。画面も React と TypeScript を使わない。

## 決めたこと

- 置き場所は `native/`、実行ファイルは `bibliotheca-server`。Node 版 (`server/`、`public/src/`) は、C++ 版が本番で動くまで消さない。
- HTTP、JSON、ログ、署名の検証、HTML の組み立ては Portus、SQLite の口は Lapilli の `cpp/sqlite`、守りは Lorica を使う。同じものをここに作らない。
- DB は今の `bibliotheca.db` をそのまま使う。表と索引の文は Node 版と 1 文字も変えない。どちらの版が作った DB も、もう片方が開ける。
- 環境変数、ポート、公開の URL、Cernere との約束、GLAB から委譲される口は変えない。
- 応答の状態、本文、見出しは Node 版と同じにする。
- 画面の HTML は C++ が作り、ブラウザ側は手書きの小さな JS だけにする。カメラの読み取りだけは、Node 版と同じ ZXing の配布物を固定して置く。
- 作業用の枝は `feat/cpp-native`。PR で積む。

## 段

| 段 | 中身 |
|---|---|
| P0 | ビルド、CI、起動の設定、DB の表、台帳の API、Corpus の案内、GLAB の委譲 |
| P1 | Node 版と並べて動かす見比べ |
| P2 | 機材の署名と取り込み、データの書き出しと取り込み |
| P3 | 画面、QR の作成、カメラの読み取り、本物の Chrome での操作 |
| P4 | 本番の切り替え、台帳のデータの移行、Node 版の削除 (どれも持ち主の返事をもらってから) |

## 確かめ方

- 単体テスト (`ctest`)。Linux は clang 19 と GCC 13、ASan + UBSan、TSan。Windows は MSVC。
- `native/parity/` が Node 版と C++ 版を並べて動かし、同じ要求を流して、応答、Cernere と OpenBD に送った要求、終わりの DB の行を比べる。
  相手が書いた DB を開けることも確かめる。
- `native/browser/` が本物の Chrome で画面を操作する ([画面の仕様](../feature/screens.md))。

## Node 版と変えたところ

- 形の違う入力 (数の `external_key` や `note` など) は、500 ではなく理由の付いた 400 で断る。
- 本文の上限は 1 MiB。長さの分からない (chunked の) 本文は受けない。
- token の発行時刻と有効開始時刻は、10 秒までの時計のずれを許す。期限は延ばさない。
- 貸出中かどうかの確認と記録、返却の QR の確認と返却は、それぞれ 1 つのトランザクションで行う。
- 画面の部品 (`/style.css` など) は GET と HEAD だけで返す。
- 読めない % 列を含むパスは、変数の経路に当てない (404)。
- 台帳の書き出しは、SQLite の backup の代わりに `VACUUM INTO` で写しを作る。束の形は同じ。
- 画面の部品には `last-modified` が付き、SVG の `content-type` には文字コードも書く (共通部品の動き)。
- 画面の機材の登録 (1 件と CSV) は無くした。API は前からいつも断る (取り込みのコマンドだけが足せる)。代わりに、その旨を書いた。
- 宣言の画面 (`/declarative.html`) は、最初の画面と同じ token でサインインする。Node 版は別の名前の token を読んでいた。
- カメラは、読み終わると止まる。ほかのタブに移ったときも止まる。
- 読み込みに失敗しただけでは、サインインの token を捨てない。捨てるのは 401 のときだけ。
- `/src/` の下の TypeScript は配らない。
