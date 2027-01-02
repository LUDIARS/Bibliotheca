# 本の下調べ (`book-cache`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

管理者だけが使います。

開く所: `#book-cache`、メニューにある

必須パーツ:

- `books-cache`: 貸し出しの日の前に、本の中身を控えておきます。

## 読む

### `me.get`

サインインしている人。段は `read`。使うパーツ: `books-cache`

今の口: `GET /api/me`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `isAdmin` | 真偽 | 必ず |

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。

## 行う

### `books.cache-lines`

本の番号をまとめて調べて、中身を控えておく。管理者だけ。段は `write`。使うパーツ: `books-cache`

**Bibliotheca (C++) に、まだ口が無い。** 口はあるが (`native/src/ledger/item_handlers.cpp` の warm_books)、番号の並びでだけ受ける。行で分けるのは画面がしている (`web/admin.js` の warmBooks)。1 つの文を受けて、サービスの側で分ける。 想定する口: `POST /api/items/books/bulk`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `lines` | 文字 | 必須 | 入力欄「ISBN」 |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `ok` | 整数 | 必ず |
| `results[].isbn` | 文字 | 必ず |
| `results[].ok` | 真偽 | 必ず |
| `results[].title` | 文字 | 無い時がある |
| `total` | 整数 | 必ず |

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。
- `admin_required`: 管理者だけができます。
- `isbns_required`: ISBN を 1 つ以上書いてください。
- `request_ended`: 途中で通信が切れました。もう一度やり直してください。
- `payload_too_large`: 送った文が長すぎます。分けて送ってください。
