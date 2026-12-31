// Domain: holdings
#include "store/loans.h"

#include <utility>

namespace bibliotheca::store {
namespace {

using lapilli::sqlite::Statement;

constexpr std::string_view kColumns =
    "id, source, external_key, borrower_user_id, borrower_display_name, borrowed_at, due_at, "
    "returned_at, returned_by_user_id, note";

Loan read_loan(const Statement& row) {
    return {.id = row.column_int64(0),
            .source = source_from_name(row.column_text(1)).value_or(ItemSource::Equipment),
            .external_key = row.column_text(2),
            .borrower_user_id = row.column_text(3),
            .borrower_display_name = row.column_optional<std::string>(4),
            .borrowed_at = row.column_text(5),
            .due_at = row.column_optional<std::string>(6),
            .returned_at = row.column_optional<std::string>(7),
            .returned_by_user_id = row.column_optional<std::string>(8),
            .note = row.column_optional<std::string>(9)};
}

std::string select(std::string_view rest) {
    return "SELECT " + std::string(kColumns) + " FROM loan " + std::string(rest);
}

std::optional<Loan> find_loan(lapilli::sqlite::Database& database, std::int64_t id) {
    return database.prepare(select("WHERE id = ?")).bind_all(id).first(read_loan);
}

std::vector<Loan> all_of(Statement statement) {
    std::vector<Loan> loans;
    statement.for_each([&loans](const Statement& row) { loans.push_back(read_loan(row)); });
    return loans;
}

} // namespace

std::variant<Loan, AlreadyBorrowed> borrow(lapilli::sqlite::Database& database,
                                           const NewLoan& wanted, support::UtcTime now) {
    lapilli::sqlite::Transaction transaction(database); // IMMEDIATE: 書き込みの鍵を先に取る
    std::optional<Loan> open =
        database
            .prepare(select("WHERE source = ? AND external_key = ? AND returned_at IS NULL "
                            "ORDER BY id DESC LIMIT 1"))
            .bind_all(source_name(wanted.source), wanted.external_key)
            .first(read_loan);
    if (open) return AlreadyBorrowed{*std::move(open)};
    const std::int64_t id =
        database
            .prepare(
                "INSERT INTO loan (source, external_key, borrower_user_id, "
                "borrower_display_name, borrowed_at, due_at, returned_at, "
                "returned_by_user_id, note) VALUES (?, ?, ?, ?, ?, ?, NULL, NULL, ?)")
            .bind_all(source_name(wanted.source), wanted.external_key, wanted.borrower_user_id,
                      wanted.borrower_display_name, support::iso_text(now), wanted.due_at,
                      wanted.note)
            .run()
            .last_insert_rowid;
    Loan created = find_loan(database, id).value();
    transaction.commit();
    return created;
}

std::optional<Loan> mark_returned(lapilli::sqlite::Database& database, std::int64_t loan_id,
                                  std::string_view admin_id, support::UtcTime now) {
    const std::int64_t changes = database
                                     .prepare(
                                         "UPDATE loan SET returned_at = ?, returned_by_user_id = ? "
                                         "WHERE id = ? AND returned_at IS NULL")
                                     .bind_all(support::iso_text(now), admin_id, loan_id)
                                     .run()
                                     .changes;
    if (changes == 0) return std::nullopt;
    return find_loan(database, loan_id);
}

std::vector<Loan> list_open_loans(lapilli::sqlite::Database& database) {
    return all_of(database.prepare(select("WHERE returned_at IS NULL ORDER BY borrowed_at DESC")));
}

std::vector<Loan> list_loans_of(lapilli::sqlite::Database& database, std::string_view user_id,
                                bool includes_returned) {
    Statement statement = database.prepare(
        includes_returned ? select("WHERE borrower_user_id = ? ORDER BY borrowed_at DESC LIMIT 200")
                          : select("WHERE borrower_user_id = ? AND returned_at IS NULL "
                                   "ORDER BY borrowed_at DESC"));
    statement.bind_all(user_id);
    return all_of(std::move(statement));
}

} // namespace bibliotheca::store
