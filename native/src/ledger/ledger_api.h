// Domain: holdings
#pragma once
// 台帳の操作。だれの要求かは、呼ぶ側 (app) が確かめて渡す。経路と応答の形は
// spec/interface/rest-api.md
#include "access/identity.h"
#include "master/openbd.h"
#include "store/connection_pool.h"

#include <portus/http.hpp>

#include <cstdint>
#include <span>
#include <string_view>

namespace bibliotheca::ledger {

// 答えに入れてよい範囲。委譲で来た要求には、ほかの人に関わるものを入れない
enum class Audience : std::uint8_t { Member, Delegate };

struct LedgerContext {
    store::ConnectionPool& database;
    const master::BookMaster& books;
    Audience audience = Audience::Member;
};

using LedgerHandler = portus::Reply (*)(const LedgerContext& context,
                                        const portus::RequestContext& request,
                                        const access::Identity& caller);

struct LedgerRouteView {
    std::string_view method;
    std::string_view path; // /api より後
    LedgerHandler handle;
    bool is_admin_only = false;
};

[[nodiscard]] std::span<const LedgerRouteView> ledger_routes();
// 表に無ければ nullptr。path は表の書き方のまま比べる
[[nodiscard]] const LedgerRouteView* find_ledger_route(std::string_view method,
                                                       std::string_view path);

} // namespace bibliotheca::ledger
