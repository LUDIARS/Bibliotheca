// Domain: service-runtime
#include "access/token_verifier.h"

#include <portus/text.hpp>
#include <portus/util.hpp>

#include <utility>

namespace bibliotheca::access {
namespace {

// Node 版の正規表現 /(?:^|;\s*)cernere_token=([^;]+)/ と同じ所を読む
std::optional<std::string> cookie_token(std::string_view cookie) {
    constexpr std::string_view kName = "cernere_token=";
    for (const std::string& part : portus::split(cookie, ';')) {
        std::string_view pair = portus::ecma_trim(part);
        if (!pair.starts_with(kName)) continue;
        pair.remove_prefix(kName.size());
        std::string token;
        if (pair.empty() || !portus::percent_decode_strict(pair, token)) return std::nullopt;
        return token;
    }
    return std::nullopt;
}

} // namespace

std::optional<std::string> token_of(const portus::Headers& headers) {
    constexpr std::string_view kBearer = "bearer ";
    const std::string authorization = headers.get("authorization");
    if (portus::to_lower(authorization).starts_with(kBearer)) {
        std::string token(
            portus::ecma_trim(std::string_view(authorization).substr(kBearer.size())));
        return token.empty() ? std::nullopt : std::optional(std::move(token));
    }
    return cookie_token(headers.combined("cookie").value_or(""));
}

TokenVerifier::TokenVerifier(std::string audience, std::set<std::string> admin_ids)
    : audience_(std::move(audience)), admin_ids_(std::move(admin_ids)) {}

bool TokenVerifier::is_admin(const std::string& user_id) const {
    return admin_ids_.contains(user_id);
}

std::optional<Identity> TokenVerifier::verify(std::string_view token) const {
    portus::PasetoVerifyOptions options;
    options.audience = audience_;
    const std::optional<portus::PasetoVerified> verified = keys_.verify_any(token, options);
    if (!verified) return std::nullopt;
    const portus::Json& payload = verified->payload;
    const std::string& user_id = payload.at("sub").as_string();
    if (payload.at("kind") != portus::Json("user_for_project") || user_id.empty())
        return std::nullopt;
    const portus::Json& role = payload.at("role");
    const portus::Json& name = payload.at("displayName");
    return Identity{
        .user_id = user_id,
        .role = role.is_string() ? role.as_string() : "general",
        .display_name = name.is_string() ? std::optional(name.as_string()) : std::nullopt,
        .is_admin = is_admin(user_id)};
}

} // namespace bibliotheca::access
