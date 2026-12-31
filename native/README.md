# Bibliotheca の C++ 版

Node 版 (`server/`、`public/src/`) を置き換えるための実装。順番と決まりは [spec/plan/cpp-port.md](../spec/plan/cpp-port.md)。
本番は Node 版のまま。切り替えと Node 版の削除は、持ち主の返事をもらってから行う。

```sh
git submodule update --init lib/portus lib/lapilli lib/lorica
cd native
cmake --preset verify && cmake --build --preset verify && ctest --preset verify
```

- 要るもの: CMake 3.24 以上、Ninja、OpenSSL 3、C++23 のコンパイラ (clang 19、GCC 13、MSVC)。SQLite はハッシュを決めて取得する。
- preset: `ninja-dev`、`verify` (警告はエラー)、`asan-ubsan`、`tsan`。
- 書き方は AIFormat の `cpp/RULE_CODE_CPP.md`。`.clang-format`、`.clang-tidy`、`cmake/LudiarsCxxBaseline.cmake` はその写しなので、ここでは直さない。

| 場所 | 中身 |
|---|---|
| `src/support/` | 失敗の型、環境変数、パス、時刻、Ed25519 の署名 |
| `src/store/` | `bibliotheca.db` を開き、表をそろえる。貸出、返却の QR、持っている物の読み書き。要求ごとに接続を貸す |
| `src/master/` | 本の書誌 (OpenBD) と、その控え |
| `src/access/` | Cernere の token から、だれの要求かを確かめる |
| `src/delegation/` | GLAB から委譲された 1 回分の要求の検査と、Cernere への問い合わせ |
| `src/ledger/` | 台帳の操作と、応答の JSON |
| `src/qr/` | QR コードを作る |
| `src/screens/` | 画面の HTML ([仕様](../spec/feature/screens.md))。ブラウザ側の JS と CSS はリポの直下の `web/` |
| `src/intake/` | 機材の一覧の署名と、署名した一覧の取り込み ([仕様](../spec/feature/executive-equipment-import.md)) |
| `src/transfer/` | 台帳の書き出しと取り込み ([仕様](../spec/feature/aws-bootstrap.md)) |
| `src/runtime/` | 起動の設定 |
| `src/app/` | HTTP の経路、Corpus の案内、`main()` |
| `tests/`、`testing/` | 単体テストと、その枠 |
| `parity/` | Node 版と並べて動かし、応答と、外に送った要求と、DB を比べる (`run.mjs` はサービス、`commands.mjs` はコマンド。`--native <bibliotheca-server>` を付けて動かす。先に `lib/vestigium` を取り出し、リポの直下で `npm ci`) |
| `browser/` | 本物の Chrome で画面を操作する。カメラの代わりに、作った絵を流す |
