// Domain: holdings
#pragma once
// 貸出台帳 (loan)。返した行も消さずに残す
#include "store/item_source.h"
#include "support/utc_time.h"

#include <lapilli/sqlite.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace bibliotheca::store {

struct Loan {
    std::int64_t id = 0;
    ItemSource source = ItemSource::Book;
    std::string external_key; // ISBN か、機材の QR の文字
    std::string borrower_user_id;
    std::optional<std::string> borrower_display_name;
    std::string borrowed_at;
    std::optional<std::string> due_at;
    std::optional<std::string> returned_at;
    std::optional<std::string> returned_by_user_id;
    std::optional<std::string> note;
};

struct NewLoan {
    ItemSource source = ItemSource::Book;
    std::string external_key;
    std::string borrower_user_id;
    std::optional<std::string> borrower_display_name;
    std::optional<std::string> due_at;
    std::optional<std::string> note;
};

struct AlreadyBorrowed {
    Loan loan;
};

// 貸し出し中でないことを確かめてから書く。確かめて書くまでの間に、ほかの要求は割り込めない
[[nodiscard]] std::variant<Loan, AlreadyBorrowed> borrow(lapilli::sqlite::Database& database,
                                                         const NewLoan& wanted,
                                                         support::UtcTime now);

// 貸し出し中の行だけを返却済みにする。無いか、もう返っていれば nullopt
[[nodiscard]] std::optional<Loan> mark_returned(lapilli::sqlite::Database& database,
                                                std::int64_t loan_id, std::string_view admin_id,
                                                support::UtcTime now);

[[nodiscard]] std::vector<Loan> list_open_loans(lapilli::sqlite::Database& database);
// 返した物も含めるときは、新しい順に 200 件まで
[[nodiscard]] std::vector<Loan> list_loans_of(lapilli::sqlite::Database& database,
                                              std::string_view user_id, bool includes_returned);

} // namespace bibliotheca::store
