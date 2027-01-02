# 貸出中の一覧 (`open-loans`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

だれが何を借りているかです。

開く所: `#open-loans`、メニューにある

必須パーツ:

- `open-loan-list`: 借りたい物を、いまだれが持っているかを見ます。

## 読む

### `me.get`

サインインしている人。段は `read`。使うパーツ: `open-loan-list`

今の口: `GET /api/me`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `isAdmin` | 真偽 | 必ず |

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。

### `loans.open`

まだ返していない物の全部。段は `read`。使うパーツ: `open-loan-list`

今の口: `GET /api/loans/open`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].borrowed_at` | ISO 8601 の時刻 | 必ず |
| `items[].borrower_display_name` | 文字 (空あり) | 必ず |
| `items[].borrower_user_id` | 文字 | 必ず |
| `items[].due_at` | 文字 (空あり) | 必ず |
| `items[].external_key` | 文字 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].label` | 文字 (空あり) | 必ず |
| `items[].note` | 文字 (空あり) | 必ず |
| `items[].returned_at` | ISO 8601 の時刻 (空あり) | 必ず |
| `items[].source` | `book` `equipment` | 必ず |

1 件も無い時: 「借りられている物はありません。」

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。

## 行う

### `loans.return`

1 件を返却済みにする。管理者だけ。段は `human`。行う前に確かめる。使うパーツ: `open-loan-list`

今の口: `POST /api/loans/{id}/return`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `id` | 整数 | 必須 | `{id}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。
- `admin_required`: 管理者だけができます。
- `bad_id`: この貸し出しは見つかりません。
- `not_open_or_missing`: もう返却済みか、見つかりません。
