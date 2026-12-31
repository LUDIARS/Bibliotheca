// Domain: holdings
#pragma once
// 返却のときに借りた人が見せる QR の中身 (return_token)。短い間だけ有効で、1 回で使い切る
#include "support/utc_time.h"

#include <lapilli/sqlite.hpp>

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace bibliotheca::store {

inline constexpr std::chrono::seconds kReturnTokenLifetime{60};

struct ReturnToken {
    std::string token;
    std::string user_id;
    std::optional<std::string> display_name;
    std::string expires_at;
};

[[nodiscard]] ReturnToken issue_return_token(lapilli::sqlite::Database& database,
                                             std::string_view user_id,
                                             const std::optional<std::string>& display_name,
                                             support::UtcTime now);

// 期限の中で、まだ使っていないものだけを返す
[[nodiscard]] std::optional<ReturnToken> find_valid_return_token(
    lapilli::sqlite::Database& database, std::string_view token, support::UtcTime now);

// 使い切る。もう使ったか、期限が切れていれば false
bool consume_return_token(lapilli::sqlite::Database& database, std::string_view token,
                          support::UtcTime now);

// 期限の切れたものを消して、消した数を返す
std::int64_t prune_return_tokens(lapilli::sqlite::Database& database, support::UtcTime now);

} // namespace bibliotheca::store
