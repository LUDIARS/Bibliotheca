# 返却の受け付け (`returns`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

管理者だけが使います。

開く所: `#returns`、メニューにある。Bibliotheca 自身の画面でだけ開ける

必須パーツ:

- `return-desk`: 目の前の人の QR を読んで、返す物を受け取ります。
- `return-choices`: 受け取った物だけを返却済みにします。

## 読む

### `me.get`

サインインしている人。段は `read`。使うパーツ: `return-desk`

今の口: `GET /api/me`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `isAdmin` | 真偽 | 必ず |

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。

### `returns.lookup`

読んだ QR の人と、その人がまだ返していない物。管理者だけ。段は `read`。使うパーツ: `return-choices`

今の口: `POST /api/returns/lookup`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `token` | 文字 | 必須 | `{$props.token}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `borrower.displayName` | 文字 (空あり) | 必ず |
| `borrower.userId` | 文字 | 必ず |
| `openLoans` | 並び | 必ず |
| `openLoans[].borrowed_at` | ISO 8601 の時刻 | 必ず |
| `openLoans[].external_key` | 文字 | 必ず |
| `openLoans[].id` | 整数 | 必ず |
| `openLoans[].label` | 文字 (空あり) | 必ず |
| `openLoans[].source` | `book` `equipment` | 必ず |

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。
- `admin_required`: 管理者だけができます。
- `bad_json`: 送った中身を読めませんでした。もう一度やり直してください。
- `token_invalid_or_expired`: QR が切れたか、もう使われています。借りた人に、新しい QR を出してもらってください。

道は POST だが、読むだけで何も変えない。

## 行う

### `returns.confirm`

読んだ QR の人の、選んだ物を返却済みにする。管理者だけ。段は `human`。行う前に確かめる。使うパーツ: `return-choices`

**Bibliotheca (C++) に、まだ口が無い。** 口はあるが (`native/src/ledger/loan_handlers.cpp` の confirm_return)、番号を数の並びでだけ受け、文字の番号は黙って捨てる。宣言の「いくつも選ぶ」欄は文字を送るので、文字の番号も受けるようにする。 想定する口: `POST /api/returns/confirm`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `loanIds` | 文字の並び | 必須 | 入力欄「返す物」 |
| `token` | 文字 | 必須 | `{$props.token}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `returned` | 並び | 必ず |
| `skipped` | 文字の並び | 必ず |

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。
- `admin_required`: 管理者だけができます。
- `bad_json`: 送った中身を読めませんでした。もう一度やり直してください。
- `no_loans_selected`: 返す物を 1 つ以上選んでください。
- `token_invalid_or_expired`: QR が切れたか、もう使われています。借りた人に、新しい QR を出してもらってください。
- `no_loans_returned`: 返却済みにできた物がありません。もう返されているかもしれません。

選んだ物が全部返せた時だけ、QR を使い切る。1 件ずつ送ると、1 件目で QR が切れる。
