// Domain: service-runtime
#pragma once
#include <lapilli/sqlite.hpp>

#include <filesystem>
#include <string_view>

namespace bibliotheca::store {

inline constexpr std::string_view kDatabaseFile = "bibliotheca.db";

// data_dir を (無ければ作って) 開き、表をそろえる。1 つの Database は 1 つのスレッドで使う
//   失敗は std::filesystem::filesystem_error か lapilli::sqlite::Error
[[nodiscard]] lapilli::sqlite::Database open_database(const std::filesystem::path& data_dir);

} // namespace bibliotheca::store
