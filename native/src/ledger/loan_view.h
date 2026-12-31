// Domain: holdings
#pragma once
// 貸出 1 件の、人に見せる形
#include "ledger/ledger_api.h"
#include "store/loans.h"

#include <portus/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace bibliotheca::ledger {

struct LabelledLoan {
    store::Loan loan;
    std::optional<std::string> label; // 本の題名か、機材の名前。分からないこともある
};

[[nodiscard]] std::vector<LabelledLoan> with_labels(const master::BookMaster& books,
                                                    lapilli::sqlite::Database& database,
                                                    std::vector<store::Loan> loans);

[[nodiscard]] portus::Json loan_json(const store::Loan& loan);
// label も入れる。分からなければ null
[[nodiscard]] portus::Json labelled_loans_json(const std::vector<LabelledLoan>& loans);

} // namespace bibliotheca::ledger
