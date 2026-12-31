// Domain: holdings
#include "store/database.h"
#include "store/holdings.h"
#include "store/loans.h"
#include "temp_folder.h"

#include <lapilli/test/check.hpp>

#include <chrono>
#include <vector>

using namespace bibliotheca;

namespace {

constexpr support::UtcTime kNow{std::chrono::milliseconds{1'791'968'400'000}};

} // namespace

LAPILLI_TEST("SPEC-BB-HOLDINGS-001: 調べただけの本は、持っている本にならない") {
    const bibliotheca::testing::TempFolder folder;
    lapilli::sqlite::Database database = store::open_database(folder.path());
    store::cache_book(database, "9784000000000", "調べた本", "{}", kNow);
    LAPILLI_CHECK(store::list_book_holdings(database).empty());

    store::register_book_holding(database, "9784000000000", "admin", kNow);
    store::register_book_holding(database, "9784000000000", "other", kNow);
    store::register_book_holding(database, "9784000000001", "admin", kNow);
    (void)store::borrow(database,
                        {.source = store::ItemSource::Book,
                         .external_key = "9784000000001",
                         .borrower_user_id = "ann",
                         .borrower_display_name = std::nullopt,
                         .due_at = std::nullopt,
                         .note = std::nullopt},
                        kNow);
    const std::vector<store::BookHolding> books = store::list_book_holdings(database);
    LAPILLI_CHECK_EQ(books.size(), std::size_t{2});
    LAPILLI_CHECK(!books[0].title && books[0].is_on_loan); // 題名が無ければ ISBN で並べる
    LAPILLI_CHECK(books[1].title == "調べた本" && !books[1].is_on_loan);
}

LAPILLI_TEST("書誌の控えは、新しいもので置き換える") {
    const bibliotheca::testing::TempFolder folder;
    lapilli::sqlite::Database database = store::open_database(folder.path());
    LAPILLI_CHECK(!store::find_cached_book(database, "1"));
    store::cache_book(database, "1", "a", R"({"a":1})", kNow);
    store::cache_book(database, "1", "b", R"({"b":2})", kNow);
    LAPILLI_CHECK(store::find_cached_book(database, "1") == R"({"b":2})");
}

LAPILLI_TEST("登録の無い機材は見つからない") {
    const bibliotheca::testing::TempFolder folder;
    lapilli::sqlite::Database database = store::open_database(folder.path());
    LAPILLI_CHECK(!store::find_equipment(database, "BB-1"));
    database.exec("INSERT INTO equipment VALUES ('BB-1', 'カメラ', NULL, '2026-01-01', 'u')");
    const auto found = store::find_equipment(database, "BB-1");
    LAPILLI_CHECK(found && found->name == "カメラ" && !found->spec);
    LAPILLI_CHECK_EQ(store::list_equipment(database).size(), std::size_t{1});
}
