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

Json label_of(const master::BookMaster& books, lapilli::sqlite::Database& database,
              const store::Loan& loan) {
    if (loan.source == store::ItemSource::Book) {
        const std::optional<master::BookMeta> book = books.look_up(database, loan.external_key);
        return book ? Json(book->title()) : Json();
    }
    const std::optional<store::Equipment> equipment =
        store::find_equipment(database, loan.external_key);
    return equipment ? Json(equipment->name) : Json();
}

} // namespace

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

Json labelled_loans(const master::BookMaster& books, lapilli::sqlite::Database& database,
                    const std::vector<store::Loan>& loans) {
    Json items = Json::array();
    for (const store::Loan& loan : loans) {
        Json item = loan_json(loan);
        item.set("label", label_of(books, database, loan));
        items.push_back(std::move(item));
    }
    return items;
}

} // namespace bibliotheca::ledger
