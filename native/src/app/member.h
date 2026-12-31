// Domain: service-runtime
#pragma once
// 会員 (Cernere の token を持つ人) への答え方。API の口と、画面の口が同じものを使う
#include "access/token_verifier.h"
#include "ledger/ledger_api.h"
#include "ledger/reply.h"

#include <portus/http.hpp>

#include <optional>
#include <string>
#include <utility>

namespace bibliotheca::app {

inline constexpr int kUnauthorized = 401;
inline constexpr int kForbidden = 403;

// 途中の proxy にもブラウザにも、控えを残させない
[[nodiscard]] inline portus::Reply never_stored(portus::Reply reply) {
    reply.headers.emplace_back("cache-control", "private, no-store");
    return reply;
}

[[nodiscard]] inline portus::Reply handle_as(const ledger::LedgerRouteView& route,
                                             const ledger::LedgerContext& context,
                                             const portus::RequestContext& request,
                                             const access::Identity& caller) {
    if (route.is_admin_only && !caller.is_admin)
        return ledger::error_reply(kForbidden, "admin_required");
    return route.handle(context, request, caller);
}

// token の持ち主が分かれば answer の応答、分からなければ 401
template <class Answer>
[[nodiscard]] portus::Reply for_member(const access::TokenVerifier& verifier,
                                       const portus::RequestContext& request,
                                       const Answer& answer) {
    const std::optional<std::string> token = access::token_of(request.headers);
    if (!token) return ledger::error_reply(kUnauthorized, "unauthorized");
    const std::optional<access::Identity> caller = verifier.verify(*token);
    return caller ? answer(*caller) : ledger::error_reply(kUnauthorized, "invalid_token");
}

} // namespace bibliotheca::app
