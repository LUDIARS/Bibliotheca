// Domain: holdings
#pragma once
#include <lapilli/sqlite.hpp>

namespace bibliotheca::store {

// 表と索引をそろえる。文は Node 版 (server/db.ts と server/migrations) と 1 文字も変えない。
// どちらの版が作った DB も、もう片方がそのまま開ける
void ensure_schema(lapilli::sqlite::Database& database);

} // namespace bibliotheca::store
