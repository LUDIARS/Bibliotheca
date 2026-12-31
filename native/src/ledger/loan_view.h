// Domain: holdings
#pragma once
// 貸出 1 件の、答えに書く形
#include "ledger/ledger_api.h"
#include "store/loans.h"

#include <portus/json.hpp>

#include <vector>

namespace bibliotheca::ledger {

[[nodiscard]] portus::Json loan_json(const store::Loan& loan);
// 本の題名か機材の名前を label に足す。分からなければ null
[[nodiscard]] portus::Json labelled_loans(const master::BookMaster& books,
                                          lapilli::sqlite::Database& database,
                                          const std::vector<store::Loan>& loans);

} // namespace bibliotheca::ledger
