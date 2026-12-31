// Domain: screens
#include "screens/item_screen.h"

#include "qr/qr_code.h"

#include <optional>
#include <string>

namespace bibliotheca::screens {
namespace {

using portus::Json;
using portus::markup::html;
using portus::markup::Html;

// 横に続く黒いマスを 1 つの長方形にした、SVG の path
std::string dark_path(const qr::QrCode& code, int margin) {
    std::string path;
    for (int y = 0; y < code.size(); ++y) {
        for (int x = 0; x < code.size(); ++x) {
            const int start = x;
            while (x < code.size() && code.is_dark(x, y)) ++x;
            if (x == start) continue;
            const std::string width = std::to_string(x - start);
            path += 'M';
            path += std::to_string(start + margin);
            path += ' ';
            path += std::to_string(y + margin);
            path += 'h';
            path += width;
            path += "v1h-";
            path += width;
            path += 'z';
        }
    }
    return path;
}

Html spec_line(const std::optional<std::string>& spec) {
    return spec && !spec->empty() ? html(R"(<div class="spec">{}</div>)", *spec) : Html();
}

} // namespace

Html book_found(const Json& book) {
    const std::string& publisher = book.at("publisher").as_string();
    return html(R"(<div class="title">📖 {}</div><div class="sub">{}{}</div>)"
                R"(<div class="sub">ISBN: {}</div>)",
                book.at("title").as_string(), book.at("author").as_string(),
                publisher.empty() ? "" : " / " + publisher, book.at("isbn").as_string());
}

Html equipment_found(const store::Equipment& equipment) {
    const Html spec = equipment.spec && !equipment.spec->empty()
                          ? html(R"(<div class="sub">{}</div>)", *equipment.spec)
                          : Html();
    return html(R"(<div class="title">🛠 {}</div>{}<div class="sub">QR: {}</div>)", equipment.name,
                spec, equipment.qr_code);
}

Html equipment_list(const std::vector<store::Equipment>& items) {
    if (items.empty()) return html(R"(<li class="muted">登録された機材はありません</li>)");
    Html list;
    for (const store::Equipment& item : items) {
        list += html(R"(<li class="equip-item"><div class="pick">)"
                     R"(<input type="checkbox" value="{}" aria-label="{} を選ぶ"></div>)"
                     R"(<div class="body"><div class="name">{}</div>{}<div class="qr">QR: {}</div>)"
                     R"(</div></li>)",
                     item.qr_code, item.name, item.name, spec_line(item.spec), item.qr_code);
    }
    return list;
}

Html qr_image(std::string_view text) {
    constexpr int kMargin = 1;
    const std::optional<qr::QrCode> code = qr::encode(text);
    if (!code) return html(R"(<span class="muted">QR にするには長すぎます</span>)");
    const int side = code->size() + 2 * kMargin;
    return html(
        R"(<svg xmlns="http://www.w3.org/2000/svg" viewbox="0 0 {} {}" width="256" height="256")"
        R"( shape-rendering="crispEdges" role="img" aria-label="QR コード">)"
        R"(<rect width="{}" height="{}" fill="#ffffff"></rect><path fill="#000000" d="{}"></path></svg>)",
        side, side, side, side, dark_path(*code, kMargin));
}

Html labels(const std::vector<store::Equipment>& items) {
    if (items.empty()) return html(R"(<p>印刷対象がありません</p>)");
    Html cards;
    for (const store::Equipment& item : items) {
        cards += html(R"(<div class="label"><div class="qr">{}</div><div class="meta">)"
                      R"(<div class="name">{}</div>{}<div class="code">{}</div></div></div>)",
                      qr_image(item.qr_code), item.name, spec_line(item.spec), item.qr_code);
    }
    return html(R"(<h1>QR Labels — {} items</h1><div class="grid">{}</div>)", items.size(), cards);
}

Html bulk_result(const Json& answer) {
    Html rows;
    for (const Json& row : answer.at("results").items()) {
        const std::string& isbn = row.at("isbn").as_string();
        rows += row.at("ok").as_bool()
                    ? html(R"(<li class="ok">✓ {} — {}</li>)", isbn, row.at("title").as_string())
                    : html(R"(<li class="err">× {} — 見つかりませんでした</li>)", isbn);
    }
    return html(R"(<div class="summary">{} / {} 件キャッシュ済</div><ul>{}</ul>)",
                answer.at("ok").dump(), answer.at("total").dump(), rows);
}

} // namespace bibliotheca::screens
