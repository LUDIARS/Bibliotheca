// Domain: holdings
#pragma once
// 持っている本 (book_holding) と機材 (equipment)、外で調べた書誌の控え (item_meta_cache)
#include "support/utc_time.h"

#include <lapilli/sqlite.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bibliotheca::store {

struct Equipment {
    std::string qr_code;
    std::string name;
    std::optional<std::string> spec;
    std::string added_at;
    std::string added_by_user_id;
};

[[nodiscard]] std::optional<Equipment> find_equipment(lapilli::sqlite::Database& database,
                                                      std::string_view qr_code);
[[nodiscard]] std::vector<Equipment> list_equipment(lapilli::sqlite::Database& database);

struct BookHolding {
    std::string isbn;
    std::optional<std::string> title; // 控えが無ければ、題名は分からない
    std::string added_at;
    bool is_on_loan = false;
};

// 書誌を調べただけの本は、持っている本に数えない (SPEC-BB-HOLDINGS-001)
[[nodiscard]] std::vector<BookHolding> list_book_holdings(lapilli::sqlite::Database& database);
// 何度入れても 1 行
void register_book_holding(lapilli::sqlite::Database& database, std::string_view isbn,
                           std::string_view user_id, support::UtcTime now);

// 控えた書誌の JSON。無ければ nullopt
[[nodiscard]] std::optional<std::string> find_cached_book(lapilli::sqlite::Database& database,
                                                          std::string_view key);
void cache_book(lapilli::sqlite::Database& database, std::string_view key, std::string_view label,
                std::string_view detail_json, support::UtcTime now);

} // namespace bibliotheca::store
