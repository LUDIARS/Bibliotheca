// Domain: holdings
#pragma once
// 貸出と、返却。返却は、管理者が物を見て確かめてから記録する
#include "ledger/ledger_api.h"

namespace bibliotheca::ledger {

[[nodiscard]] portus::Reply list_open(const LedgerContext& context,
                                      const portus::RequestContext& request,
                                      const access::Identity& caller);
[[nodiscard]] portus::Reply list_mine(const LedgerContext& context,
                                      const portus::RequestContext& request,
                                      const access::Identity& caller);
[[nodiscard]] portus::Reply create_loan(const LedgerContext& context,
                                        const portus::RequestContext& request,
                                        const access::Identity& caller);
[[nodiscard]] portus::Reply return_loan(const LedgerContext& context,
                                        const portus::RequestContext& request,
                                        const access::Identity& caller);

// 返却の待ち合わせ: 借りた人が短い QR を出し (issue)、管理者が読んで (look_up)、確かめて返す
// (confirm)
[[nodiscard]] portus::Reply issue_return_qr(const LedgerContext& context,
                                            const portus::RequestContext& request,
                                            const access::Identity& caller);
[[nodiscard]] portus::Reply look_up_return(const LedgerContext& context,
                                           const portus::RequestContext& request,
                                           const access::Identity& caller);
[[nodiscard]] portus::Reply confirm_return(const LedgerContext& context,
                                           const portus::RequestContext& request,
                                           const access::Identity& caller);

} // namespace bibliotheca::ledger
