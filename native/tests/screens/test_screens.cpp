// Domain: screens
#include "app/corpus_manifest.h"
#include "screens/item_screen.h"
#include "screens/loan_screen.h"
#include "screens/page.h"
#include "screens/panel_screen.h"

#include <lapilli/test/check.hpp>

#include <string>
#include <vector>

using namespace bibliotheca;
using portus::Json;

namespace {

const std::string kTag = "<script>x</script>";
const std::string kSafeTag = "&lt;script&gt;x&lt;/script&gt;";

bool has(const portus::markup::Html& html, const std::string& text) {
    return html.str().find(text) != std::string::npos;
}

ledger::LabelledLoan sample_loan() {
    ledger::LabelledLoan loan;
    loan.loan.id = 7;
    loan.loan.source = store::ItemSource::Book;
    loan.loan.external_key = "9784101001029";
    loan.loan.borrower_user_id = "ann";
    loan.loan.borrowed_at = "2026-12-31T00:00:00.000Z";
    return loan;
}

} // namespace

LAPILLI_TEST("管理の画面は、管理者にだけ入れる") {
    access::Identity caller{.user_id = "ann", .role = "general", .display_name = kTag};
    LAPILLI_CHECK(has(screens::shell(caller), kSafeTag));
    LAPILLI_CHECK(!has(screens::shell(caller), "equipmentList"));
    LAPILLI_CHECK(!has(screens::shell(caller), R"(="admin")"));
    caller.is_admin = true;
    caller.display_name.reset();
    LAPILLI_CHECK(has(screens::shell(caller), "equipmentList"));
    LAPILLI_CHECK(has(screens::shell(caller), R"(<span class="me-badge">ann</span>)"));
}

LAPILLI_TEST("外枠のログインの行き先は、http(s) だけ") {
    LAPILLI_CHECK(has(screens::page("https://cernere.example/auth/login?a=1&b=2"),
                      R"(href="https://cernere.example/auth/login?a=1&amp;b=2")"));
    LAPILLI_CHECK(!has(screens::page("javascript:alert(1)"), "alert"));
}

LAPILLI_TEST("貸出の行: 値はエスケープし、分からないものは代わりの言葉を出す") {
    ledger::LabelledLoan loan = sample_loan();
    const portus::markup::Html bare =
        screens::loan_list({loan}, screens::LoanActions::Return, "なし");
    LAPILLI_CHECK(has(bare, "(no label)"));
    LAPILLI_CHECK(has(bare, "ann が "));
    LAPILLI_CHECK(has(bare, R"(<time datetime="2026-12-31T00:00:00.000Z">)"));
    LAPILLI_CHECK(has(bare, R"(data-return="7")"));
    LAPILLI_CHECK(!has(bare, "返却予定"));

    loan.label = kTag;
    loan.loan.note = kTag;
    loan.loan.due_at = "2027-01-10";
    loan.loan.returned_at = "2027-01-02T00:00:00.000Z";
    const portus::markup::Html full =
        screens::loan_list({loan}, screens::LoanActions::Return, "なし");
    LAPILLI_CHECK(!has(full, kTag));
    LAPILLI_CHECK(has(full, "📝 " + kSafeTag));
    LAPILLI_CHECK(has(full, "返却予定 2027-01-10"));
    LAPILLI_CHECK(!has(full, "data-return"));
    LAPILLI_CHECK(has(screens::loan_list({}, screens::LoanActions::None, "該当なし"), "該当なし"));
}

LAPILLI_TEST("返却で選ぶ一覧: 名前の無い人は、id の先頭だけを出す") {
    const store::ReturnToken token{.token = "t",
                                   .user_id = "0123456789ab",
                                   .display_name = std::nullopt,
                                   .expires_at = "2027-01-01T00:00:00.000Z"};
    const portus::markup::Html html = screens::return_choices(token, {sample_loan()});
    LAPILLI_CHECK(has(html, "user-01234567<"));
    LAPILLI_CHECK(has(html, R"(<input type="checkbox" value="7">)"));
    LAPILLI_CHECK(has(html, "<strong>9784101001029</strong>"));
    LAPILLI_CHECK(has(screens::return_choices(token, {}), "貸出中のアイテムはありません"));
    LAPILLI_CHECK(
        has(screens::return_qr(token), R"(data-expires-at="2027-01-01T00:00:00.000Z"><svg)"));
}

LAPILLI_TEST("本と機材の部品") {
    const Json book = Json::object({{"isbn", "9784101001029"},
                                    {"title", kTag},
                                    {"author", "著者"},
                                    {"publisher", ""},
                                    {"cover", nullptr}});
    LAPILLI_CHECK(has(screens::book_found(book), "📖 " + kSafeTag));
    LAPILLI_CHECK(has(screens::book_found(book), R"(<div class="sub">著者</div>)"));
    const store::Equipment camera{
        .qr_code = "BB-1", .name = kTag, .spec = "4K", .added_at = {}, .added_by_user_id = {}};
    LAPILLI_CHECK(has(screens::equipment_found(camera), R"(<div class="sub">4K</div>)"));
    LAPILLI_CHECK(!has(screens::equipment_list({camera}), kTag));
    LAPILLI_CHECK(has(screens::equipment_list({}), "登録された機材はありません"));
    LAPILLI_CHECK(has(screens::labels({camera}), "QR Labels — 1 items"));
    LAPILLI_CHECK(has(screens::labels({camera}), "<svg"));
    LAPILLI_CHECK(has(screens::qr_image(std::string(3000, 'a')), "長すぎます"));

    const Json answer = Json::object(
        {{"ok", 1},
         {"total", 2},
         {"results", Json::array({Json::object({{"isbn", "1"}, {"ok", true}, {"title", "本"}}),
                                  Json::object({{"isbn", "2"}, {"ok", false}})})}});
    LAPILLI_CHECK(has(screens::bulk_result(answer), "1 / 2 件キャッシュ済"));
    LAPILLI_CHECK(has(screens::bulk_result(answer), "× 2 — 見つかりませんでした"));
}

LAPILLI_TEST("宣言の画面: 宣言どおりの部品を描き、管理者の操作は管理者にだけ出す") {
    const Json loans = Json::object(
        {{"items", Json::array({Json::object({{"id", 7},
                                              {"label", nullptr},
                                              {"external_key", kTag},
                                              {"borrowed_at", "2026-12-31T00:00:00.000Z"},
                                              {"borrower_display_name", "Ann"}})})}});
    std::vector<std::string> asked;
    const auto read = [&](std::string_view data_id) {
        asked.emplace_back(data_id);
        return data_id == "loans-open" ? loans : Json::object();
    };
    const Json& manifest = app::corpus_manifest();
    const portus::markup::Html member =
        screens::panel({.manifest = manifest, .is_admin = false, .read = read});
    LAPILLI_CHECK(asked == std::vector<std::string>({"loans-open", "loans-mine"}));
    LAPILLI_CHECK(has(member, R"(data-submit="/api/loans")"));
    LAPILLI_CHECK(has(member, R"(<select name="source" required>)"));
    LAPILLI_CHECK(has(member, R"(<input name="due_at" type="date")"));
    LAPILLI_CHECK(has(member, R"(maxlength="200")"));
    LAPILLI_CHECK(has(member, kSafeTag + " ・ <time"));
    LAPILLI_CHECK(has(member, "借りている物品はありません"));
    LAPILLI_CHECK(!has(member, "data-post"));

    const portus::markup::Html admin =
        screens::panel({.manifest = manifest, .is_admin = true, .read = read});
    LAPILLI_CHECK(has(admin, R"(data-post="/api/loans/7/return")"));
    LAPILLI_CHECK(has(admin, R"(data-confirm="返却済みにしますか?")"));
}
