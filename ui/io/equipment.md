# 機材 (`equipment`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

管理者だけが使います。

開く所: `#equipment`、メニューにある

必須パーツ:

- `equipment-list`: どの機材に、どの QR の札を貼るかを見ます。

## 読む

### `me.get`

サインインしている人。段は `read`。使うパーツ: `equipment-list`

今の口: `GET /api/me`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `isAdmin` | 真偽 | 必ず |

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。

### `equipment.list`

登録してある機材。新しい物から。段は `read`。使うパーツ: `equipment-list`

今の口: `GET /api/items/equipment`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items` | 並び | 必ず |
| `items[].name` | 文字 | 必ず |
| `items[].qr_code` | 文字 | 必ず |
| `items[].spec` | 文字 (空あり) | 必ず |

1 件も無い時: 「登録した機材はありません。」

断り:

- `unauthorized`: サインインしてください。
- `invalid_token`: サインインが切れました。もう一度サインインしてください。

## 移る先

`/labels`
