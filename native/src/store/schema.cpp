// Domain: holdings
#include "store/schema.h"

namespace bibliotheca::store {
namespace {

// 字下げも Node 版のまま (sqlite_schema に、書いたとおりに残る)
constexpr const char* kLedgerTables = R"sql(
    CREATE TABLE IF NOT EXISTS loan (
      id INTEGER PRIMARY KEY AUTOINCREMENT,
      source TEXT NOT NULL CHECK(source IN ('book', 'equipment')),
      external_key TEXT NOT NULL,
      borrower_user_id TEXT NOT NULL,
      borrower_display_name TEXT,
      borrowed_at TEXT NOT NULL,
      due_at TEXT,
      returned_at TEXT,
      returned_by_user_id TEXT,
      note TEXT
    );
    CREATE INDEX IF NOT EXISTS idx_loan_open
      ON loan(source, external_key)
      WHERE returned_at IS NULL;
    CREATE INDEX IF NOT EXISTS idx_loan_borrower
      ON loan(borrower_user_id, returned_at);

    CREATE TABLE IF NOT EXISTS equipment (
      qr_code TEXT PRIMARY KEY,
      name TEXT NOT NULL,
      spec TEXT,
      added_at TEXT NOT NULL,
      added_by_user_id TEXT NOT NULL
    );

    CREATE TABLE IF NOT EXISTS item_meta_cache (
      source TEXT NOT NULL,
      external_key TEXT NOT NULL,
      label TEXT NOT NULL,
      detail_json TEXT NOT NULL,
      fetched_at TEXT NOT NULL,
      PRIMARY KEY (source, external_key)
    );

    -- 返却ランデブー: ゲストが発行する短命 token を保管。
    -- admin がスキャンした QR の正当性検証と単回消費に使う。
    CREATE TABLE IF NOT EXISTS return_token (
      token        TEXT PRIMARY KEY,
      user_id      TEXT NOT NULL,
      display_name TEXT,
      issued_at    TEXT NOT NULL,
      expires_at   TEXT NOT NULL,
      consumed_at  TEXT
    );
    CREATE INDEX IF NOT EXISTS idx_return_token_user
      ON return_token(user_id, expires_at);
  )sql";

constexpr const char* kBookHoldingTable = R"sql(
    CREATE TABLE IF NOT EXISTS book_holding (
      isbn TEXT PRIMARY KEY,
      added_at TEXT NOT NULL,
      added_by_user_id TEXT NOT NULL
    )
  )sql";

constexpr const char* kEquipmentImportTable =
    R"sql(CREATE TABLE IF NOT EXISTS equipment_import_batch (
    digest TEXT PRIMARY KEY, source TEXT NOT NULL, actor_id TEXT NOT NULL,
    instruction_hash TEXT NOT NULL, imported_at TEXT NOT NULL
  ))sql";

} // namespace

void ensure_schema(lapilli::sqlite::Database& database) {
    database.exec(kLedgerTables);
    database.exec(kBookHoldingTable);
    database.exec(kEquipmentImportTable);
}

} // namespace bibliotheca::store
