// Domain: holdings
#include "store/database.h"
#include "store/loans.h"
#include "temp_folder.h"

#include <lapilli/test/check.hpp>

#include <atomic>
#include <chrono>
#include <thread>
#include <variant>
#include <vector>

using namespace bibliotheca;

namespace {

constexpr support::UtcTime kNow{std::chrono::milliseconds{1'791'968'400'000}};

store::NewLoan book(const std::string& isbn, const std::string& user) {
    return {.source = store::ItemSource::Book,
            .external_key = isbn,
            .borrower_user_id = user,
            .borrower_display_name = std::nullopt,
            .due_at = "2026-11-01",
            .note = std::nullopt};
}

} // namespace

LAPILLI_TEST("同じ物は、返すまで 2 人に貸さない") {
    const bibliotheca::testing::TempFolder folder;
    lapilli::sqlite::Database database = store::open_database(folder.path());
    const auto first = store::borrow(database, book("9784000000000", "ann"), kNow);
    const store::Loan loan = std::get<store::Loan>(first);
    LAPILLI_CHECK_EQ(loan.borrowed_at, std::string("2026-10-14T09:00:00.000Z"));
    LAPILLI_CHECK(loan.due_at == "2026-11-01");
    LAPILLI_CHECK(!loan.returned_at && !loan.note && !loan.borrower_display_name);

    const auto second = store::borrow(database, book("9784000000000", "ben"), kNow);
    LAPILLI_CHECK_EQ(std::get<store::AlreadyBorrowed>(second).loan.id, loan.id);

    const auto returned = store::mark_returned(database, loan.id, "admin", kNow);
    LAPILLI_CHECK(returned && returned->returned_by_user_id == "admin");
    LAPILLI_CHECK(!store::mark_returned(database, loan.id, "admin", kNow));
    LAPILLI_CHECK(std::holds_alternative<store::Loan>(
        store::borrow(database, book("9784000000000", "ben"), kNow)));
}

LAPILLI_TEST("自分の貸出は、返した物も入れるかを選べる") {
    const bibliotheca::testing::TempFolder folder;
    lapilli::sqlite::Database database = store::open_database(folder.path());
    const auto first = store::borrow(database, book("1", "ann"), kNow);
    (void)store::borrow(database, book("2", "ann"), kNow + std::chrono::seconds(1));
    (void)store::borrow(database, book("3", "ben"), kNow);
    (void)store::mark_returned(database, std::get<store::Loan>(first).id, "admin", kNow);
    LAPILLI_CHECK_EQ(store::list_loans_of(database, "ann", false).size(), std::size_t{1});
    const std::vector<store::Loan> all = store::list_loans_of(database, "ann", true);
    LAPILLI_CHECK_EQ(all.size(), std::size_t{2});
    LAPILLI_CHECK_EQ(all.front().external_key, std::string("2")); // 新しい順
    LAPILLI_CHECK_EQ(store::list_open_loans(database).size(), std::size_t{2});
}

LAPILLI_TEST("同時に借りても、台帳に書けるのは 1 人") {
    constexpr int kPeople = 6;
    const bibliotheca::testing::TempFolder folder;
    (void)store::open_database(folder.path());
    std::atomic<int> lent{0};
    {
        std::vector<std::jthread> people;
        people.reserve(kPeople);
        for (int i = 0; i < kPeople; ++i) {
            people.emplace_back([&folder, &lent, i] {
                lapilli::sqlite::Database database = store::open_database(folder.path());
                const auto result =
                    store::borrow(database, book("9784000000000", std::to_string(i)), kNow);
                if (std::holds_alternative<store::Loan>(result)) ++lent;
            });
        }
    }
    LAPILLI_CHECK_EQ(lent.load(), 1);
}
