// Domain: holdings
#include "ledger/loan_view.h"

#include "store/holdings.h"

#include <optional>
#include <string>
#include <utility>

namespace bibliotheca::ledger {
namespace {

using portus::Json;

Json or_null(const std::optional<std::string>& text) { return text ? Json(*text) : Json(); }

std::optional<std::string> label_of(const master::BookMaster& books,
                                    lapilli::sqlite::Database& database, const store::Loan& loan) {
    if (loan.source == store::ItemSource::Book) {
        const std::optional<master::BookMeta> book = books.look_up(database, loan.external_key);
        return book ? std::optional(book->title()) : std::nullopt;
    }
    const std::optional<store::Equipment> equipment =
        store::find_equipment(database, loan.external_key);
    return equipment ? std::optional(equipment->name) : std::nullopt;
}

} // namespace

std::vector<LabelledLoan> with_labels(const master::BookMaster& books,
                                      lapilli::sqlite::Database& database,
                                      std::vector<store::Loan> loans) {
    std::vector<LabelledLoan> labelled;
    labelled.reserve(loans.size());
    for (store::Loan& loan : loans) {
        std::optional<std::string> label = label_of(books, database, loan);
        labelled.push_back({.loan = std::move(loan), .label = std::move(label)});
    }
    return labelled;
}

Json loan_json(const store::Loan& loan) {
    return Json::object({{"id", loan.id},
                         {"source", store::source_name(loan.source)},
                         {"external_key", loan.external_key},
                         {"borrower_user_id", loan.borrower_user_id},
                         {"borrower_display_name", or_null(loan.borrower_display_name)},
                         {"borrowed_at", loan.borrowed_at},
                         {"due_at", or_null(loan.due_at)},
                         {"returned_at", or_null(loan.returned_at)},
                         {"returned_by_user_id", or_null(loan.returned_by_user_id)},
                         {"note", or_null(loan.note)}});
}

Json labelled_loans_json(const std::vector<LabelledLoan>& loans) {
    Json items = Json::array();
    for (const LabelledLoan& loan : loans) {
        Json item = loan_json(loan.loan);
        item.set("label", or_null(loan.label));
        items.push_back(std::move(item));
    }
    return items;
}

} // namespace bibliotheca::ledger
