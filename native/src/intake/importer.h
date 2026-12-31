// Domain: executive-equipment-import
#pragma once
// 署名した一覧を確かめて、機材の台帳に足す。前からある機材は書き換えない
#include "support/expected.h"

#include <lapilli/sqlite.hpp>

#include <portus/json.hpp>

#include <cstddef>
#include <cstdint>
#include <string>

namespace bibliotheca::intake {

struct ImportResult {
    std::size_t count = 0;
    bool is_replay = false; // 同じ一覧を、もう取り込んである
};

// 全部入るか、1 つも入らない。now は秒。public_key は PEM
[[nodiscard]] support::Expected<ImportResult> import_equipment(lapilli::sqlite::Database& database,
                                                               const portus::Json& envelope,
                                                               const std::string& public_key,
                                                               std::int64_t now);

} // namespace bibliotheca::intake
