// Domain: glab-delegation
#include "delegation/delegated_request.h"

#include "delegation/cernere_authority.h"

#include <portus/crypto.hpp>
#include <portus/text.hpp>
#include <portus/web/net/web_url.hpp>

#include <algorithm>
#include <array>
#include <chrono>

namespace bibliotheca::delegation {
namespace {

using portus::Json;

struct OperationRowView {
    std::string_view method;
    std::string_view path; // kGlabPrefix より後
    OperationView operation;
};

constexpr std::array<OperationRowView, 9> kOperations{{
    {"GET", "/items/equipment", {"equipment.list", OperationRisk::Read}},
    {"GET", "/items/lookup", {"items.lookup", OperationRisk::Read}},
    {"GET", "/items/books", {"inventory.books.list", OperationRisk::Read}},
    {"GET", "/items/books/", {"inventory.books.list", OperationRisk::Read}},
    {"POST", "/items/books", {"inventory.books.create", OperationRisk::Important}},
    {"POST", "/items/books/", {"inventory.books.create", OperationRisk::Important}},
    {"GET", "/me", {"identity.self.read", OperationRisk::SensitiveRead}},
    {"GET", "/loans/mine", {"loans.own.read", OperationRisk::SensitiveRead}},
    {"POST", "/loans", {"loans.create", OperationRisk::Important}},
}};

// 名前の順 (要約は、この並びで作る)
constexpr std::array<std::string_view, 9> kSemanticHeaders{
    "accept",           "accept-language", "content-encoding",
    "content-language", "content-type",    "idempotency-key",
    "if-match",         "if-none-match",   "range"};

std::string_view risk_name(OperationRisk risk) {
    switch (risk) {
        case OperationRisk::Read: return "read";
        case OperationRisk::SensitiveRead: return "sensitive_read";
        case OperationRisk::Important: break;
    }
    return "important";
}

bool is_token_shape(std::string_view text) {
    constexpr std::size_t kLength = 43;
    return text.size() == kLength && std::ranges::all_of(text, [](char c) {
               return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                      c == '_' || c == '-';
           });
}

// 見出しの値は 1 バイトを 1 文字として扱う (Fetch API の Headers と同じ)
std::string from_latin1(std::string_view bytes) {
    constexpr unsigned kAsciiEnd = 0x80;
    constexpr unsigned kLeadBits = 0xC0;
    constexpr unsigned kTrailMask = 0x3F;
    std::string text;
    text.reserve(bytes.size());
    for (const char c : bytes) {
        const unsigned value = static_cast<unsigned char>(c);
        if (value < kAsciiEnd) {
            text += c;
        } else {
            text += static_cast<char>(kLeadBits | (value >> 6U));
            text += static_cast<char>(kAsciiEnd | (value & kTrailMask));
        }
    }
    return text;
}

std::string sha256_base64url(std::string_view bytes) {
    return portus::base64url_encode(portus::sha256(bytes));
}

// 広い権限の token が付いて来る答えは、相手が違うとみなして使わない
bool carries_token(const Json& answer) {
    constexpr std::array<std::string_view, 5> kTokens{"accessToken", "refreshToken", "projectToken",
                                                      "serviceToken", "sessionToken"};
    return std::ranges::any_of(
        kTokens, [&answer](std::string_view name) { return answer.find(name) != nullptr; });
}

bool is_short_lived(const Json& expires_at, support::UtcTime now) {
    constexpr std::chrono::seconds kLongest{30};
    const std::optional<support::UtcTime> until = support::time_from_iso(expires_at.as_string());
    return until && *until > now && *until <= now + kLongest;
}

} // namespace

std::optional<OperationView> glab_operation(std::string_view method, std::string_view path) {
    if (!path.starts_with(kGlabPrefix)) return std::nullopt;
    path.remove_prefix(kGlabPrefix.size());
    for (const OperationRowView& row : kOperations)
        if (row.method == method && row.path == path) return row.operation;
    return std::nullopt;
}

std::optional<DelegatedRequest> read_delegated_request(OperationView operation,
                                                       std::string_view method,
                                                       std::string_view target,
                                                       const portus::Headers& headers) {
    constexpr std::string_view kScheme = "Cernere-Delegation ";
    constexpr std::size_t kMaxRequestId = 128;
    const std::string authorization = headers.get("authorization");
    if (!authorization.starts_with(kScheme) || !headers.get("cookie").empty()) return std::nullopt;
    const auto url =
        portus::web::net::parse_web_url("https://delegation.invalid" + std::string(target));
    DelegatedRequest request{.operation = operation,
                             .method = std::string(method),
                             .path = url ? url->pathname + url->search : std::string(),
                             .request_id = headers.combined("x-cernere-request-id").value_or(""),
                             .token = authorization.substr(kScheme.size())};
    if (request.path.empty() || !is_token_shape(request.token) || request.request_id.empty() ||
        request.request_id.size() > kMaxRequestId || request.request_id.contains(',')) {
        return std::nullopt;
    }
    return request;
}

std::size_t max_delegated_body(std::string_view method) {
    constexpr std::size_t kMaxPostBytes = std::size_t{64} * 1024;
    return method == "POST" ? kMaxPostBytes : 0;
}

std::string headers_digest(const portus::Headers& headers) {
    Json rows = Json::array();
    for (const std::string_view name : kSemanticHeaders) {
        const std::optional<std::string> value = headers.combined(name);
        rows.push_back(Json::array({name, value ? Json(from_latin1(*value)) : Json()}));
    }
    return sha256_base64url(rows.dump());
}

Json consume_request(const DelegatedRequest& request, const portus::Headers& headers,
                     std::string_view body) {
    return Json::object({{"delegationToken", request.token},
                         {"action", request.operation.action},
                         {"method", request.method},
                         {"path", request.path},
                         {"resource", request.path},
                         {"requestId", request.request_id},
                         {"headersDigest", headers_digest(headers)},
                         {"contentDigest", sha256_base64url(body)}});
}

std::optional<access::Identity> read_decision(const Json& answer, const DelegatedRequest& request,
                                              support::UtcTime now) {
    const Json& user = answer.at("user");
    const Json& email = user.at("email");
    const bool is_shaped =
        answer.is_object() && !carries_token(answer) && user.at("id").is_string() &&
        user.at("role").is_string() && user.at("displayName").is_string() &&
        (email.is_string() || (email.is_null() && user.find("email") != nullptr));
    const bool is_bound = answer.at("allowed") == Json(true) &&
                          answer.at("requestId") == Json(request.request_id) &&
                          answer.at("projectKey") == Json(kProjectKey) &&
                          answer.at("sourceProject") == Json("glab") &&
                          answer.at("risk") == Json(risk_name(request.operation.risk)) &&
                          is_short_lived(answer.at("expiresAt"), now);
    if (!is_shaped || !is_bound || portus::ecma_trim(user.at("id").as_string()).empty())
        return std::nullopt;
    return access::Identity{.user_id = user.at("id").as_string(),
                            .role = user.at("role").as_string(),
                            .display_name = user.at("displayName").as_string()};
}

} // namespace bibliotheca::delegation
