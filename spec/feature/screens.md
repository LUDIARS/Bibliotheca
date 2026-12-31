# 画面 (C++ 版)

## 決まり

- HTML はすべて C++ (`native/src/screens/`) が作る。値のエスケープもそこで済ませ、ブラウザ側では HTML を組み立てない。
- 外枠は誰にでも返す。中身は、Cernere の token (`Authorization: Bearer`) を持つ会員にだけ、HTML の断片で返す。断片は控えを残させない。
- 台帳を変える操作は、[REST API](../interface/rest-api.md) をそのまま呼ぶ。画面だけの操作の口は作らない。
- ブラウザ側の JS (`web/`) は手書きで、変換 (バンドル) しない。React も TypeScript も使わない。

## 口

| 口 | だれ | 中身 |
|---|---|---|
| `GET /`、`/index.html` | 誰でも | 最初の画面の外枠と、サインインの案内 |
| `GET /labels` | 誰でも | QR ラベルの印刷の外枠。`#` の後ろの JSON の並びで、出す機材を絞る |
| `GET /declarative.html` | 誰でも | Corpus に渡す宣言だけで描く画面の外枠 |
| `GET /screen/shell` | 会員 | 名前、タブ、「借りる」「自分の貸出」「貸出中一覧」。管理者には「管理」も |
| `GET /screen/mine` (`?all=1` で返したものも)、`/screen/open` | 会員 | 貸出の一覧 |
| `GET /screen/lookup?source=…&key=…` | 会員 | 借りる前に確かめる、本か機材の中身 |
| `POST /screen/return-qr` | 会員 | 返却の QR を発行した SVG と、期限 |
| `GET /screen/panel` | 会員 | 宣言 (`/.well-known/corpus-service.json`) の form と list |
| `GET /screen/equipment`、`POST /screen/labels` | 管理者 | 機材の一覧と、ラベル |
| `POST /screen/books` | 管理者 | 書誌をまとめて控えた結果 |
| `POST /screen/return` | 管理者 | 返却の QR の持ち主が借りているもの |

サインインの入口は `<CERNERE_BASE_URL>/auth/login?project=bibliotheca&return=<BIBLIOTHECA_PUBLIC_URL>/`。
戻ったときの `#token=…` を取り込み、URL からは消す。401 が返ったら token を捨てて、案内に戻す。

## QR とカメラ

- QR は `native/src/qr/` が作る (JIS X 0510、誤り訂正 M、版 1 から 40)。余白は 1 マス。
- カメラの読み取りは ZXing (`web/vendor/`)。使うときにだけ取ってくる。本は EAN-13、EAN-8、UPC-A、機材と返却は QR だけを読む。
- 1 つ読むか、やめるか、ほかのタブに移ると、カメラを止める。

## 確かめ方

`native/browser/run.mjs` が本物の Chrome を動かし、サインイン、バーコードと QR の読み取り、貸出、返却、ラベル、宣言の画面までを操作する。
カメラには、作った絵 (ISBN のバーコードと、この画面自身が出した QR) を、手に持ったときのように少しずつ向きを変えて流す。
ZXing は、向きが 1 つだけだと、正しい QR でも 4% ほどを見つけられない。向きが少し変われば読める (300 個の返却の QR と 8 つの向きで確かめた)。

```sh
node native/browser/run.mjs --native <bibliotheca-server> --chrome <Chrome> --pictures <絵の置き場所>
```
