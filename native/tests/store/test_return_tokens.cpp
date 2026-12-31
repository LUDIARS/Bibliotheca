// Domain: holdings
#include "store/database.h"
#include "store/return_tokens.h"
#include "temp_folder.h"

#include <lapilli/test/check.hpp>

#include <chrono>

using namespace bibliotheca;

namespace {

constexpr support::UtcTime kNow{std::chrono::milliseconds{1'791'968'400'000}};

} // namespace

LAPILLI_TEST("返却の QR は 60 秒だけ、1 回だけ使える") {
    const bibliotheca::testing::TempFolder folder;
    lapilli::sqlite::Database database = store::open_database(folder.path());
    const store::ReturnToken issued = store::issue_return_token(database, "ann", "Ann", kNow);
    LAPILLI_CHECK_EQ(issued.token.size(), std::size_t{32});
    LAPILLI_CHECK_EQ(issued.expires_at, std::string("2026-10-14T09:01:00.000Z"));

    const auto found =
        store::find_valid_return_token(database, issued.token, kNow + std::chrono::seconds(59));
    LAPILLI_CHECK(found && found->user_id == "ann" && found->display_name == "Ann");
    LAPILLI_CHECK(
        !store::find_valid_return_token(database, issued.token, kNow + std::chrono::seconds(61)));
    LAPILLI_CHECK(!store::find_valid_return_token(database, "other", kNow));

    LAPILLI_CHECK(store::consume_return_token(database, issued.token, kNow));
    LAPILLI_CHECK(!store::consume_return_token(database, issued.token, kNow));
    LAPILLI_CHECK(!store::find_valid_return_token(database, issued.token, kNow));
}

LAPILLI_TEST("期限の切れた QR だけを片付ける") {
    const bibliotheca::testing::TempFolder folder;
    lapilli::sqlite::Database database = store::open_database(folder.path());
    const support::UtcTime later = kNow + std::chrono::minutes(2);
    (void)store::issue_return_token(database, "ann", std::nullopt, kNow);
    const store::ReturnToken live = store::issue_return_token(database, "ben", std::nullopt, later);
    LAPILLI_CHECK_EQ(store::prune_return_tokens(database, later), std::int64_t{1});
    LAPILLI_CHECK(store::find_valid_return_token(database, live.token, later).has_value());
}
