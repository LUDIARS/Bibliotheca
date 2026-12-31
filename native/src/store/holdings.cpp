// Domain: holdings
#include "store/holdings.h"

namespace bibliotheca::store {
namespace {

using lapilli::sqlite::Statement;

Equipment read_equipment(const Statement& row) {
    return {.qr_code = row.column_text(0),
            .name = row.column_text(1),
            .spec = row.column_optional<std::string>(2),
            .added_at = row.column_text(3),
            .added_by_user_id = row.column_text(4)};
}

} // namespace

std::optional<Equipment> find_equipment(lapilli::sqlite::Database& database,
                                        std::string_view qr_code) {
    return database
        .prepare(
            "SELECT qr_code, name, spec, added_at, added_by_user_id FROM equipment "
            "WHERE qr_code = ?")
        .bind_all(qr_code)
        .first(read_equipment);
}

std::vector<Equipment> list_equipment(lapilli::sqlite::Database& database) {
    std::vector<Equipment> list;
    database
        .prepare(
            "SELECT qr_code, name, spec, added_at, added_by_user_id FROM equipment "
            "ORDER BY added_at DESC")
        .for_each([&list](const Statement& row) { list.push_back(read_equipment(row)); });
    return list;
}

std::vector<BookHolding> list_book_holdings(lapilli::sqlite::Database& database) {
    std::vector<BookHolding> list;
    database
        .prepare(R"sql(
    SELECT h.isbn, m.label AS title, h.added_at,
      EXISTS(SELECT 1 FROM loan l WHERE l.source = 'book'
        AND l.external_key = h.isbn AND l.returned_at IS NULL) AS on_loan
    FROM book_holding h LEFT JOIN item_meta_cache m
      ON m.source = 'book' AND m.external_key = h.isbn
    ORDER BY COALESCE(m.label, h.isbn), h.isbn
  )sql")
        .for_each([&list](const Statement& row) {
            list.push_back({.isbn = row.column_text(0),
                            .title = row.column_optional<std::string>(1),
                            .added_at = row.column_text(2),
                            .is_on_loan = row.column_int64(3) != 0});
        });
    return list;
}

void register_book_holding(lapilli::sqlite::Database& database, std::string_view isbn,
                           std::string_view user_id, support::UtcTime now) {
    database
        .prepare(
            "INSERT INTO book_holding (isbn, added_at, added_by_user_id) VALUES (?, ?, ?) "
            "ON CONFLICT (isbn) DO NOTHING")
        .bind_all(isbn, support::iso_text(now), user_id)
        .run();
}

std::optional<std::string> find_cached_book(lapilli::sqlite::Database& database,
                                            std::string_view key) {
    return database
        .prepare(
            "SELECT detail_json FROM item_meta_cache "
            "WHERE source = 'book' AND external_key = ?")
        .bind_all(key)
        .first([](const Statement& row) { return row.column_text(0); });
}

void cache_book(lapilli::sqlite::Database& database, std::string_view key, std::string_view label,
                std::string_view detail_json, support::UtcTime now) {
    database
        .prepare(
            "INSERT INTO item_meta_cache(source, external_key, label, detail_json, "
            "fetched_at) VALUES ('book', ?, ?, ?, ?) "
            "ON CONFLICT(source, external_key) DO UPDATE SET label = excluded.label, "
            "detail_json = excluded.detail_json, fetched_at = excluded.fetched_at")
        .bind_all(key, label, detail_json, support::iso_text(now))
        .run();
}

} // namespace bibliotheca::store
