// Domain: glab-delegation
#pragma once
// GLAB から委譲された要求 1 つ。中身の要約を Cernere に渡し、答えが要求と一致するかを確かめる
//   計算だけで、通信はしない (SPEC-BB-GLAB-SCOPED-DELEGATION-001)
#include "access/identity.h"
#include "support/utc_time.h"

#include <portus/http_message.hpp>
#include <portus/json.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace bibliotheca::delegation {

inline constexpr std::string_view kGlabPrefix = "/api/integrations/glab";

enum class OperationRisk : std::uint8_t { Read, SensitiveRead, Important };

struct OperationView {
    std::string_view action;
    OperationRisk risk = OperationRisk::Read;
};

// GLAB に開けている操作。表に無いものは断る (HEAD も)
[[nodiscard]] std::optional<OperationView> glab_operation(std::string_view method,
                                                          std::string_view path);

struct DelegatedRequest {
    OperationView operation;
    std::string method;
    std::string path; // クエリを含む、正規の形
    std::string request_id;
    std::string token; // 1 回だけ使える許可
};

struct Refusal {
    int status = 0;
    std::string error;
};

// authorization、x-cernere-request-id、cookie を確かめて読む。Cernere
// の前に断れるものは、ここで断る
[[nodiscard]] std::optional<DelegatedRequest> read_delegated_request(
    OperationView operation, std::string_view method, std::string_view target,
    const portus::Headers& headers);

// 本文の大きさ。GET は 0、POST は 64 KiB まで
[[nodiscard]] std::size_t max_delegated_body(std::string_view method);

// 意味を持つ見出しの要約。無い見出しは null のまま入れる
[[nodiscard]] std::string headers_digest(const portus::Headers& headers);

// Cernere の consume-delegation に送る本文
[[nodiscard]] portus::Json consume_request(const DelegatedRequest& request,
                                           const portus::Headers& headers, std::string_view body);

// 答えが、この要求への許可なら本人。1 つでも合わなければ nullopt。is_admin は入れない
[[nodiscard]] std::optional<access::Identity> read_decision(const portus::Json& answer,
                                                            const DelegatedRequest& request,
                                                            support::UtcTime now);

} // namespace bibliotheca::delegation
