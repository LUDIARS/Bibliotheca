// Domain: screens
#pragma once
// 貸出の一覧と、返却の部品
#include "ledger/loan_view.h"
#include "store/return_tokens.h"

#include <portus/markup.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

namespace bibliotheca::screens {

enum class LoanActions : std::uint8_t { None, Return };

// empty は、1 件も無いときの文
[[nodiscard]] portus::markup::Html loan_list(const std::vector<ledger::LabelledLoan>& loans,
                                             LoanActions actions, std::string_view empty);

// 借りた人が見せる QR。期限は data-expires-at
[[nodiscard]] portus::markup::Html return_qr(const store::ReturnToken& token);

// 管理者が QR を読んだあとの、返す物を選ぶ一覧
[[nodiscard]] portus::markup::Html return_choices(const store::ReturnToken& token,
                                                  const std::vector<ledger::LabelledLoan>& loans);

} // namespace bibliotheca::screens
