# 自分の貸出 (`my-loans`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

開く所: `#my-loans`、メニューにある

必須パーツ:

- `my-loan-list`: 何を、いつまで借りているかを確かめます。
- `return-qr`: 返す時に、管理者へ見せます。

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

### `loans.mine`

自分が借りた物。段は `read`。使うパーツ: `my-loan-list`

今の口: `GET /api/loans/mine`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `all` | `1` | 任意 | `{$state.all}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].borrowed_at` | ISO 8601 の時刻 | 必ず |
| `items[].due_at` | 文字 (空あり) | 必ず |
| `items[].external_key` | 文字 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].label` | 文字 (空あり) | 必ず |
| `items[].note` | 文字 (空あり) | 必ず |
| `items[].returned_at` | ISO 8601 の時刻 (空あり) | 必ず |
| `items[].source` | `book` `equipment` | 必ず |

1 件も無い時: 「借りている物はありません。」

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。

`all` を 1 にすると、返した物も入る。その時は新しい 200 件まで。

## 行う

### `returns.issue`

返す時に見せる QR の番号を出す。60 秒で切れる。段は `write`。使うパーツ: `return-qr`

今の口: `POST /api/returns/token`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `expiresAt` | ISO 8601 の時刻 | 必ず |
| `token` | 文字 | 必ず |

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。

番号は QR にして見せるだけで、文字では出さない。

## 移る先

`#borrow`
