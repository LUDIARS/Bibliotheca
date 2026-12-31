// Domain: holdings
#pragma once
// 本人の確認と、物の照会と、本の登録
#include "ledger/ledger_api.h"

namespace bibliotheca::ledger {

[[nodiscard]] portus::Reply show_me(const LedgerContext& context,
                                    const portus::RequestContext& request,
                                    const access::Identity& caller);
[[nodiscard]] portus::Reply look_up_item(const LedgerContext& context,
                                         const portus::RequestContext& request,
                                         const access::Identity& caller);
[[nodiscard]] portus::Reply list_equipment_items(const LedgerContext& context,
                                                 const portus::RequestContext& request,
                                                 const access::Identity& caller);
// 機材は、執行役員が署名した取り込みからしか増やさない
[[nodiscard]] portus::Reply refuse_equipment(const LedgerContext& context,
                                             const portus::RequestContext& request,
                                             const access::Identity& caller);
[[nodiscard]] portus::Reply list_books(const LedgerContext& context,
                                       const portus::RequestContext& request,
                                       const access::Identity& caller);
[[nodiscard]] portus::Reply register_book(const LedgerContext& context,
                                          const portus::RequestContext& request,
                                          const access::Identity& caller);
[[nodiscard]] portus::Reply warm_books(const LedgerContext& context,
                                       const portus::RequestContext& request,
                                       const access::Identity& caller);

} // namespace bibliotheca::ledger
