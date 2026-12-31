// Domain: holdings
#include "store/return_tokens.h"

#include <portus/crypto.hpp>

namespace bibliotheca::store {

ReturnToken issue_return_token(lapilli::sqlite::Database& database, std::string_view user_id,
                               const std::optional<std::string>& display_name,
                               support::UtcTime now) {
    constexpr std::size_t kRandomBytes = 24; // base64url で 32 文字
    ReturnToken issued{.token = portus::base64url_encode(portus::random_bytes(kRandomBytes)),
                       .user_id = std::string(user_id),
                       .display_name = display_name,
                       .expires_at = support::iso_text(now + kReturnTokenLifetime)};
    database
        .prepare(
            "INSERT INTO return_token(token, user_id, display_name, issued_at, expires_at, "
            "consumed_at) VALUES (?, ?, ?, ?, ?, NULL)")
        .bind_all(issued.token, issued.user_id, issued.display_name, support::iso_text(now),
                  issued.expires_at)
        .run();
    return issued;
}

std::optional<ReturnToken> find_valid_return_token(lapilli::sqlite::Database& database,
                                                   std::string_view token, support::UtcTime now) {
    std::optional<ReturnToken> found =
        database
            .prepare(
                "SELECT token, user_id, display_name, expires_at FROM return_token "
                "WHERE token = ? AND consumed_at IS NULL")
            .bind_all(token)
            .first([](const lapilli::sqlite::Statement& row) {
                return ReturnToken{.token = row.column_text(0),
                                   .user_id = row.column_text(1),
                                   .display_name = row.column_optional<std::string>(2),
                                   .expires_at = row.column_text(3)};
            });
    if (!found) return std::nullopt;
    const std::optional<support::UtcTime> expires_at = support::time_from_iso(found->expires_at);
    if (!expires_at || *expires_at < now) return std::nullopt;
    return found;
}

bool consume_return_token(lapilli::sqlite::Database& database, std::string_view token,
                          support::UtcTime now) {
    const std::string at = support::iso_text(now);
    return database
               .prepare(
                   "UPDATE return_token SET consumed_at = ? "
                   "WHERE token = ? AND consumed_at IS NULL AND expires_at > ?")
               .bind_all(at, token, at)
               .run()
               .changes > 0;
}

std::int64_t prune_return_tokens(lapilli::sqlite::Database& database, support::UtcTime now) {
    const std::string at = support::iso_text(now);
    return database
        .prepare(
            "DELETE FROM return_token "
            "WHERE expires_at < ? AND (consumed_at IS NULL OR consumed_at < ?)")
        .bind_all(at, at)
        .run()
        .changes;
}

} // namespace bibliotheca::store
