// Domain: service-runtime
#pragma once
// 台帳の API の経路。会員 (Cernere の token) の口と、GLAB から委譲された 1 回分の口
#include "access/token_verifier.h"
#include "ledger/ledger_api.h"

#include <portus/http.hpp>
#include <portus/json.hpp>

#include <functional>
#include <vector>

namespace bibliotheca::app {

// Cernere に許可を 1 回使い切ってもらう。届かないか断られたら nullopt
using ConsumeDelegation = std::function<std::optional<portus::Json>(const portus::Json& request)>;

struct ApiOptions {
    store::ConnectionPool& database;
    const master::BookMaster& books;
    const access::TokenVerifier& verifier;
    ConsumeDelegation consume_delegation;
};

// options が指すものは、サーバーより長く生きること
[[nodiscard]] std::vector<portus::RouteDef> api_routes(const ApiOptions& options);

// 委譲の口で、本文を読む前か、表に無いために断る応答。委譲の口でなければ nullopt
[[nodiscard]] std::optional<portus::Reply> refuse_delegated_head(const portus::RequestHead& head,
                                                                 bool is_too_large);

} // namespace bibliotheca::app
