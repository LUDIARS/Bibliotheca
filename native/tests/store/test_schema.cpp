// Domain: holdings
#include "store/connection_pool.h"
#include "store/database.h"
#include "temp_folder.h"

#include <lapilli/test/check.hpp>

#include <string>

using namespace bibliotheca;

namespace {

std::int64_t count_of(lapilli::sqlite::Database& database, const std::string& from) {
    return database.prepare("SELECT count(*) FROM " + from)
        .first([](const lapilli::sqlite::Statement& row) { return row.column_int64(0); })
        .value_or(-1);
}

} // namespace

LAPILLI_TEST("新しいフォルダに、要る表と索引がそろう") {
    const bibliotheca::testing::TempFolder folder;
    lapilli::sqlite::Database database = store::open_database(folder.path() / "新しい");
    LAPILLI_CHECK(std::filesystem::exists(folder.path() / "新しい" / store::kDatabaseFile));
    for (const char* const table : {"loan", "equipment", "item_meta_cache", "return_token",
                                    "book_holding", "equipment_import_batch"}) {
        LAPILLI_CHECK_EQ(count_of(database, table), std::int64_t{0});
    }
}

LAPILLI_TEST("開き直しても、中身はそのまま") {
    const bibliotheca::testing::TempFolder folder;
    {
        lapilli::sqlite::Database database = store::open_database(folder.path());
        database.exec("INSERT INTO book_holding VALUES ('9784000000000', '2026-01-01', 'u')");
    }
    lapilli::sqlite::Database database = store::open_database(folder.path());
    LAPILLI_CHECK_EQ(count_of(database, "book_holding"), std::int64_t{1});
}

LAPILLI_TEST("接続は、返したものを使い回す") {
    const bibliotheca::testing::TempFolder folder;
    store::ConnectionPool pool(folder.path());
    const lapilli::sqlite::Database* first = nullptr;
    {
        const store::ConnectionPool::Lease lease = pool.borrow();
        first = lease.get();
    }
    const store::ConnectionPool::Lease again = pool.borrow();
    LAPILLI_CHECK(again.get() == first);
    LAPILLI_CHECK(pool.borrow().get() != first);
}
