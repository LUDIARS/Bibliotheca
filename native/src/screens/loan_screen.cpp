// Domain: screens
#include "screens/loan_screen.h"

#include "screens/item_screen.h"

#include <optional>
#include <string>

namespace bibliotheca::screens {
namespace {

using portus::markup::html;
using portus::markup::Html;

// 見る人の時計での表示は、ブラウザ側で datetime から作る
Html local_time(const std::string& at) { return html(R"(<time datetime="{}">{}</time>)", at, at); }

bool has_text(const std::optional<std::string>& text) { return text && !text->empty(); }

Html loan_item(const ledger::LabelledLoan& labelled, LoanActions actions) {
    const store::Loan& loan = labelled.loan;
    const bool is_book = loan.source == store::ItemSource::Book;
    const Html due = has_text(loan.due_at) ? html(" — 返却予定 {}", *loan.due_at) : Html();
    const Html returned = loan.returned_at ? html(R"( <span class="returned">— 返却済 {}</span>)",
                                                  local_time(*loan.returned_at))
                                           : Html();
    const Html note =
        has_text(loan.note) ? html(R"(<div class="meta">📝 {}</div>)", *loan.note) : Html();
    const Html buttons =
        actions == LoanActions::Return && !loan.returned_at
            ? html(R"(<div class="actions"><button type="button" class="danger" data-return="{}">)"
                   R"(返却済にする</button></div>)",
                   loan.id)
            : Html();
    return html(R"(<li class="loan-item"><div class="row1"><span class="source-tag {}">{}</span> )"
                R"(<span class="label">{}</span> <span class="key">{}</span></div>)"
                R"(<div class="meta">{} が {} に貸出{}{}</div>{}{}</li>)",
                store::source_name(loan.source), is_book ? "本" : "機材",
                labelled.label.value_or("(no label)"), loan.external_key,
                loan.borrower_display_name.value_or(loan.borrower_user_id),
                local_time(loan.borrowed_at), due, returned, note, buttons);
}

Html return_choice(const ledger::LabelledLoan& labelled) {
    const store::Loan& loan = labelled.loan;
    return html(R"(<li><label class="loan-pick"><input type="checkbox" value="{}"><span>)"
                R"(<strong>{}</strong> <small>{} ・ {}</small> <small>{} に貸出</small>)"
                R"(</span></label></li>)",
                loan.id, labelled.label.value_or(loan.external_key),
                loan.source == store::ItemSource::Book ? "📖 本" : "🔧 機材", loan.external_key,
                local_time(loan.borrowed_at));
}

std::string name_of(const store::ReturnToken& token) {
    constexpr std::size_t kShortId = 8;
    return token.display_name.value_or("user-" + token.user_id.substr(0, kShortId));
}

} // namespace

Html loan_list(const std::vector<ledger::LabelledLoan>& loans, LoanActions actions,
               std::string_view empty) {
    if (loans.empty()) return html(R"(<li class="muted">{}</li>)", empty);
    Html list;
    for (const ledger::LabelledLoan& loan : loans) list += loan_item(loan, actions);
    return list;
}

Html return_qr(const store::ReturnToken& token) {
    return html(R"(<div data-expires-at="{}">{}</div>)", token.expires_at, qr_image(token.token));
}

Html return_choices(const store::ReturnToken& token,
                    const std::vector<ledger::LabelledLoan>& loans) {
    Html rows;
    for (const ledger::LabelledLoan& loan : loans) rows += return_choice(loan);
    if (loans.empty()) rows = html(R"(<li class="muted">貸出中のアイテムはありません</li>)");
    return html(
        R"(<p><strong>{}</strong> の貸出中アイテム:</p><ul class="return-loan-list">{}</ul>)"
        R"(<div class="simple-actions">)"
        R"(<button type="button" class="primary" data-confirm-return disabled>選択したものを返却</button>)"
        R"(<button type="button" class="ghost" data-cancel-return>キャンセル</button></div>)",
        name_of(token), rows);
}

} // namespace bibliotheca::screens
