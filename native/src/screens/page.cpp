// Domain: screens
#include "screens/page.h"

namespace bibliotheca::screens {
namespace {

using portus::markup::html;
using portus::markup::Html;

Html borrow_view() {
    return html(R"(<section class="view" data-view="borrow">
<div class="panel foundation-form">
<h2>借りる</h2>
<div class="scan-row">
<button type="button" id="scanBook" class="primary">📷 ISBN (本) をスキャン</button>
<button type="button" id="scanEquipment" class="primary">📷 QR (機材) をスキャン</button>
</div>
<label class="simple-field"><span>または key を直接入力</span>
<input type="text" id="itemKey" placeholder="ISBN-13 または QR 文字列" autocomplete="off"></label>
<div class="simple-field-row">
<label class="simple-field"><span>種類</span>
<select id="itemSource"><option value="book">本 (ISBN)</option><option value="equipment">機材 (QR)</option></select></label>
<label class="simple-field"><span>返却予定日 (任意)</span><input type="date" id="dueAt"></label>
</div>
<label class="simple-field"><span>メモ (任意)</span>
<input type="text" id="note" placeholder="例: 第3章まで読む予定"></label>
<div class="simple-actions">
<button type="button" id="lookUp" class="ghost">中身を確認</button>
<button type="button" id="borrow" class="primary" disabled>借りる</button>
</div>
<div id="lookupResult" class="lookup-result"></div>
</div>
<div id="borrowScanner" class="scanner-area" hidden>
<video autoplay muted playsinline></video>
<div class="scanner-actions"><span>バーコード/QR をカメラに写してください</span>
<button type="button" class="ghost" data-stop-scan>キャンセル</button></div>
</div>
</section>)");
}

Html mine_view() {
    return html(R"(<section class="view" data-view="mine" hidden>
<div class="panel return-qr-block">
<h2>📱 返却 QR</h2>
<p class="muted">admin にこの QR を見せると、 貸出中のものを返却できます。</p>
<div class="return-qr-display">
<div class="return-qr-svg" id="returnQr"></div>
<div class="return-qr-info">
<div><strong id="returnQrCountdown">--</strong> 秒で更新</div>
<button type="button" id="returnQrRefresh" class="ghost">手動で更新</button>
</div>
</div>
</div>
<div class="panel">
<h2>自分が借りているもの</h2>
<label class="toggle"><input type="checkbox" id="includeReturned"> 返却済も含める</label>
<ul id="mineList" class="loan-list"></ul>
</div>
</section>)");
}

Html open_view() {
    return html(R"(<section class="view" data-view="open" hidden>
<div class="panel"><h2>貸出中一覧</h2><ul id="openList" class="loan-list"></ul></div>
</section>)");
}

Html admin_view() {
    return html(R"(<section class="view" data-view="admin" hidden>
<div class="panel foundation-form">
<h2>機材マスタ</h2>
<p class="muted">機材は、執行役員の指示からの取り込みで足します。 この画面からは登録できません。</p>
<h3>📖 書籍 — ISBN 一括キャッシュ</h3>
<p class="muted">1 行 1 ISBN を OpenBD で予め取得してキャッシュ。 当日のスキャンが速くなる。</p>
<textarea id="bulkBooks" rows="4" placeholder="9784101001029&#10;9784167108014&#10;9784087461237"></textarea>
<div class="simple-actions"><button type="button" id="bulkBooksSubmit" class="primary">キャッシュ取得</button></div>
<div id="bulkBooksResult" class="bulk-preview"></div>
<h3>🏷 登録済機材 (QR ラベル印刷可)</h3>
<div class="simple-actions label-actions">
<button type="button" id="printAll" class="ghost">🖨 すべての QR ラベルを印刷</button>
<button type="button" id="printSelected" class="ghost" disabled>🖨 選択した QR を印刷 (<span id="selectedCount">0</span>)</button>
</div>
<ul id="equipmentList" class="equip-list"></ul>
</div>
<div class="panel foundation-form">
<h3>📷 返却ランデブー</h3>
<p class="muted">ゲストが「自分の貸出」 タブで表示している QR をスキャンします。</p>
<div class="simple-actions label-actions"><button type="button" id="scanReturn" class="primary">📷 返却 QR をスキャン</button></div>
<div id="returnScanner" class="scanner-area" hidden>
<video autoplay muted playsinline></video>
<div class="scanner-actions"><span>ゲスト画面の QR をカメラに写してください</span>
<button type="button" class="ghost" data-stop-scan>キャンセル</button></div>
</div>
<div id="returnResult" class="return-result" hidden></div>
</div>
</section>)");
}

} // namespace

Html page(const std::string& login_url) {
    return html(R"(<!doctype html><html lang="ja"><head><meta charset="utf-8">
<link rel="apple-touch-icon" href="/apple-touch-icon.png">
<link rel="icon" sizes="any" href="/favicon.ico">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no, viewport-fit=cover">
<meta name="theme-color" content="#2a6df4">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-title" content="Bibliotheca">
<title>Bibliotheca</title>
<link rel="manifest" href="/manifest.webmanifest">
<link rel="stylesheet" href="/style.css"><link rel="stylesheet" href="/screen.css">
<script type="module" src="/app.js"></script></head>
<body>
<header class="topbar"><div class="brand">Bibliotheca</div>
<div class="topbar-controls">
<a href="/declarative.html" class="me-badge" title="Corpus に渡す宣言だけで描いた画面">📋 β</a>
<span id="account"></span>
</div></header>
<div id="shell"></div>
<div id="signIn" class="content" hidden><div class="panel foundation-form sign-in">
<h2>サインイン</h2>
<p class="muted">Bibliotheca を使うには Cernere でサインインしてください。</p>
<div class="simple-actions"><a class="primary" id="signInLink" href="{}">Cernere でサインイン</a></div>
</div></div>
<div id="toast" class="toast" hidden></div>
</body></html>)",
                portus::markup::Link(login_url));
}

Html panel_page() {
    return html(R"(<!doctype html><html lang="ja"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no, viewport-fit=cover">
<meta name="theme-color" content="#2a6df4">
<title>Bibliotheca (declarative)</title>
<link rel="manifest" href="/manifest.webmanifest">
<link rel="stylesheet" href="/style.css"><link rel="stylesheet" href="/panel.css">
<script type="module" src="/panel.js"></script></head>
<body>
<header class="topbar"><div class="brand"><a href="/">Bibliotheca</a> · declarative</div></header>
<main class="content"><div id="root"><p class="hint">読み込み中…</p></div>
<div id="signIn" hidden><p class="hint">サインインしてください — <a href="/">通常 UI</a> から Cernere でログイン</p></div></main>
</body></html>)");
}

Html labels_page() {
    return html(R"(<!doctype html><html lang="ja"><head><meta charset="utf-8">
<title>Bibliotheca — QR Labels</title>
<link rel="stylesheet" href="/labels.css"><script type="module" src="/labels.js"></script></head>
<body>
<div class="controls"><button type="button" id="print">🖨 Print</button> <button type="button" id="close">Close</button></div>
<div id="labels">読み込み中…</div>
</body></html>)");
}

Html shell(const access::Identity& caller) {
    const Html admin_badge =
        caller.is_admin ? html(R"( <span class="admin-badge">admin</span>)") : Html();
    const Html admin_tab =
        caller.is_admin
            ? html(R"(<button type="button" class="tab" data-tab="admin">管理</button>)")
            : Html();
    return html(R"(<div data-account><span class="me-badge">{}</span>{}</div>
<nav class="tabbar">
<button type="button" class="tab active" data-tab="borrow">借りる</button>
<button type="button" class="tab" data-tab="mine">自分の貸出</button>
<button type="button" class="tab" data-tab="open">貸出中一覧</button>{}
</nav>
<main class="content">{}{}{}{}</main>)",
                caller.display_name.value_or(caller.user_id), admin_badge, admin_tab, borrow_view(),
                mine_view(), open_view(), caller.is_admin ? admin_view() : Html());
}

} // namespace bibliotheca::screens
