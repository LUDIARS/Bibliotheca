# 借りる (`borrow`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

本か機材を読み取り、中身を確かめてから借ります。

開く所: `#borrow`、メニューにある

受け取る値 (`#borrow?名前=値`): `source` (初めは book)、`key`

必須パーツ:

- `item-pick`: 借りる物の番号を、カメラか手で入れます。
- `item-borrow`: 違う物を借りないように、中身を確かめてから借ります。

## 読む

### `me.get`

サインインしている人。段は `read`。使うパーツ: `me-line`

今の口: `GET /api/me`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `displayName` | 文字 (空あり) | 必ず |
| `isAdmin` | 真偽 | 必ず |
| `userId` | 文字 | 必ず |

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。

### `items.lookup`

番号から、本か機材の中身を調べる。段は `read`。使うパーツ: `item-borrow`

今の口: `GET /api/items/lookup`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `source` | `book` `equipment` | 必須 | `{$props.source}` |
| `key` | 文字 | 必須 | `{$props.key}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `meta.author` | 文字 (空あり) | 無い時がある |
| `meta.isbn` | 文字 | 無い時がある |
| `meta.name` | 文字 | 無い時がある |
| `meta.publisher` | 文字 (空あり) | 無い時がある |
| `meta.qrCode` | 文字 | 無い時がある |
| `meta.spec` | 文字 (空あり) | 無い時がある |
| `meta.title` | 文字 | 無い時がある |
| `source` | `book` `equipment` | 必ず |

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。
- `bad_source`: 本か機材かを選んでください。
- `bad_key`: 番号を入れてください。
- `not_found`: 見つかりませんでした。本は OpenBD に無い事があります。機材は、管理者に登録を頼んでください。

本の時は isbn から publisher まで、機材の時は qrCode から spec までが付く。本は、控えに無ければ外の OpenBD に聞く。

## 行う

### `loans.create`

自分の名前で借りる。段は `write`。行う前に確かめる。使うパーツ: `item-borrow`

今の口: `POST /api/loans`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `due_at` | 文字 (空あり) | 任意 | 入力欄「返す予定の日」 |
| `note` | 文字 (空あり) | 任意 | 入力欄「メモ」 |
| `source` | `book` `equipment` | 必須 | `{$props.source}` |
| `external_key` | 文字 | 必須 | `{$props.key}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。
- `bad_json`: 送った中身を読めませんでした。もう一度やり直してください。
- `bad_source`: 本か機材かを選んでください。
- `bad_external_key`: 番号を入れてください。
- `bad_due_at`: 返す予定の日を選び直してください。
- `bad_note`: メモを書き直してください。
- `book_not_found`: 本が見つかりませんでした。番号を確かめてください。
- `equipment_not_registered`: 登録していない機材です。管理者に登録を頼んでください。
- `already_borrowed`: これは、もう借りられています。「貸出中の一覧」で、だれが持っているかを見られます。
- `request_ended`: 途中で通信が切れました。もう一度やり直してください。
- `payload_too_large`: 送った文が長すぎます。分けて送ってください。

返した事にできるのは管理者だけなので、借りる前に確かめる。

## 移る先

`#borrow`、`#my-loans`
