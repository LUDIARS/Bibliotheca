// Domain: holdings
#include "ledger/loan_handlers.h"

#include "ledger/loan_view.h"
#include "ledger/reply.h"
#include "store/holdings.h"
#include "store/loans.h"
#include "store/return_tokens.h"
#include "support/utc_time.h"

#include <portus/json.hpp>
#include <portus/text.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace bibliotheca::ledger {
namespace {

using portus::Json;
using portus::Reply;

constexpr int kCreated = 201;
constexpr int kBadRequest = 400;
constexpr int kNotFound = 404;
constexpr int kRequestEnded = 408;
constexpr int kConflict = 409;

// 整数で、id として正確に持てるもの。ほかの数は、どの行にも当たらない
std::optional<std::int64_t> loan_id_from(double number) {
    constexpr double kMaxSafeInteger = 9'007'199'254'740'991;
    if (std::trunc(number) != number || std::abs(number) > kMaxSafeInteger) return std::nullopt;
    return static_cast<std::int64_t>(number);
}

bool is_optional_text(const Json& value) { return value.is_null() || value.is_string(); }

std::optional<std::string> text_or_none(const Json& value) {
    return value.is_string() ? std::optional(value.as_string()) : std::nullopt;
}

// 貸してよいもの (書誌のある本か、登録した機材) か
bool is_known(const LedgerContext& context, lapilli::sqlite::Database& database,
              store::ItemSource source, const std::string& key) {
    return source == store::ItemSource::Book ? context.books.look_up(database, key).has_value()
                                             : store::find_equipment(database, key).has_value();
}

Json labelled(const LedgerContext& context, lapilli::sqlite::Database& database,
              std::vector<store::Loan> loans) {
    return labelled_loans_json(with_labels(context.books, database, std::move(loans)));
}

struct ReturnRequest {
    std::string token;
    std::vector<double> loan_ids;
};

struct ReturnOutcome {
    std::vector<store::Loan> returned;
    Json skipped = Json::array(); // 返せなかった id
};

// 選ばれた貸出を返す。全部返せたときだけ、QR を使い切る (一部だけなら、同じ QR でやり直せる)
//   nullopt: QR の期限が切れたか、もう使った
std::optional<ReturnOutcome> return_all(lapilli::sqlite::Database& database,
                                        const ReturnRequest& wanted, const std::string& admin_id,
                                        support::UtcTime now) {
    lapilli::sqlite::Transaction transaction(database);
    const std::optional<store::ReturnToken> token =
        store::find_valid_return_token(database, wanted.token, now);
    if (!token) return std::nullopt;
    const std::vector<store::Loan> open = store::list_loans_of(database, token->user_id, false);
    ReturnOutcome outcome;
    for (const double number : wanted.loan_ids) {
        const std::optional<std::int64_t> id = loan_id_from(number);
        const bool is_own = id && std::ranges::any_of(open, [&](const store::Loan& loan) {
                                return loan.id == *id;
                            });
        std::optional<store::Loan> returned =
            is_own ? store::mark_returned(database, *id, admin_id, now) : std::nullopt;
        if (returned) {
            outcome.returned.push_back(*std::move(returned));
        } else {
            outcome.skipped.push_back(number);
        }
    }
    if (outcome.skipped.items().empty())
        (void)store::consume_return_token(database, wanted.token, now);
    transaction.commit();
    return outcome;
}

} // namespace

Reply list_open(const LedgerContext& context, const portus::RequestContext&,
                const access::Identity&) {
    const store::ConnectionPool::Lease database = context.database.borrow();
    return json_reply(
        Json::object({{"items", labelled(context, *database, store::list_open_loans(*database))}}));
}

Reply list_mine(const LedgerContext& context, const portus::RequestContext& request,
                const access::Identity& caller) {
    const store::ConnectionPool::Lease database = context.database.borrow();
    const bool includes_returned = request.query_first("all") == "1";
    return json_reply(Json::object(
        {{"items", labelled(context, *database,
                            store::list_loans_of(*database, caller.user_id, includes_returned))}}));
}

Reply create_loan(const LedgerContext& context, const portus::RequestContext& request,
                  const access::Identity& caller) {
    const std::optional<Json> body = read_json_body(request);
    if (!body) return error_reply(kBadRequest, "bad_json");
    const std::optional<store::ItemSource> source =
        store::source_from_name(body->at("source").as_string());
    if (!source) return error_reply(kBadRequest, "bad_source");
    const std::string& key = body->at("external_key").as_string();
    if (key.empty()) return error_reply(kBadRequest, "bad_external_key");
    if (!is_optional_text(body->at("due_at"))) return error_reply(kBadRequest, "bad_due_at");
    if (!is_optional_text(body->at("note"))) return error_reply(kBadRequest, "bad_note");

    const store::ConnectionPool::Lease database = context.database.borrow();
    if (!is_known(context, *database, *source, key)) {
        return error_reply(kNotFound, *source == store::ItemSource::Book
                                          ? "book_not_found"
                                          : "equipment_not_registered");
    }
    // 書誌を待つ間に相手がいなくなったら、貸出を記録しない
    if (request.client_disconnected()) return error_reply(kRequestEnded, "request_ended");
    const std::variant<store::Loan, store::AlreadyBorrowed> result =
        store::borrow(*database,
                      {.source = *source,
                       .external_key = key,
                       .borrower_user_id = caller.user_id,
                       .borrower_display_name = caller.display_name,
                       .due_at = text_or_none(body->at("due_at")),
                       .note = text_or_none(body->at("note"))},
                      support::current_time());
    if (const auto* const taken = std::get_if<store::AlreadyBorrowed>(&result)) {
        Json answer = Json::object({{"error", "already_borrowed"}});
        // 借りる許可は、ほかの人の貸出を見る許可ではない
        if (context.audience == Audience::Member) answer.set("loan", loan_json(taken->loan));
        return json_reply(answer, kConflict);
    }
    return json_reply(Json::object({{"loan", loan_json(std::get<store::Loan>(result))}}), kCreated);
}

Reply return_loan(const LedgerContext& context, const portus::RequestContext& request,
                  const access::Identity& caller) {
    const std::optional<double> number = portus::js_number(request.params.at("id").as_string());
    if (!number || !std::isfinite(*number)) return error_reply(kBadRequest, "bad_id");
    const std::optional<std::int64_t> id = loan_id_from(*number);
    const std::optional<store::Loan> returned =
        id ? store::mark_returned(*context.database.borrow(), *id, caller.user_id,
                                  support::current_time())
           : std::nullopt;
    if (!returned) return error_reply(kNotFound, "not_open_or_missing");
    return json_reply(Json::object({{"loan", loan_json(*returned)}}));
}

Reply issue_return_qr(const LedgerContext& context, const portus::RequestContext&,
                      const access::Identity& caller) {
    const store::ReturnToken token = store::issue_return_token(
        *context.database.borrow(), caller.user_id, caller.display_name, support::current_time());
    return json_reply(Json::object({{"token", token.token},
                                    {"expiresAt", token.expires_at},
                                    {"ttlSeconds", store::kReturnTokenLifetime.count()}}));
}

Reply look_up_return(const LedgerContext& context, const portus::RequestContext& request,
                     const access::Identity&) {
    const std::optional<Json> body = read_json_body(request);
    const std::string token = body ? body->at("token").as_string() : std::string();
    if (token.empty()) return error_reply(kBadRequest, "bad_json");
    const store::ConnectionPool::Lease database = context.database.borrow();
    const std::optional<store::ReturnToken> found =
        store::find_valid_return_token(*database, token, support::current_time());
    if (!found) return error_reply(kNotFound, "token_invalid_or_expired");
    const std::vector<store::Loan> loans = store::list_loans_of(*database, found->user_id, false);
    return json_reply(Json::object(
        {{"borrower", Json::object({{"userId", found->user_id},
                                    {"displayName",
                                     found->display_name ? Json(*found->display_name) : Json()}})},
         {"tokenExpiresAt", found->expires_at},
         {"openLoans", labelled(context, *database, loans)}}));
}

Reply confirm_return(const LedgerContext& context, const portus::RequestContext& request,
                     const access::Identity& caller) {
    const std::optional<Json> body = read_json_body(request);
    ReturnRequest wanted;
    if (body) wanted.token = body->at("token").as_string();
    if (wanted.token.empty()) return error_reply(kBadRequest, "bad_json");
    for (const Json& id : body->at("loanIds").items())
        if (id.is_number()) wanted.loan_ids.push_back(id.as_number());
    if (wanted.loan_ids.empty()) return error_reply(kBadRequest, "no_loans_selected");

    const store::ConnectionPool::Lease database = context.database.borrow();
    std::optional<ReturnOutcome> outcome =
        return_all(*database, wanted, caller.user_id, support::current_time());
    if (!outcome) return error_reply(kNotFound, "token_invalid_or_expired");
    if (outcome->returned.empty()) {
        return json_reply(Json::object({{"error", "no_loans_returned"},
                                        {"skipped", std::move(outcome->skipped)}}),
                          kBadRequest);
    }
    const bool is_consumed = outcome->skipped.items().empty();
    return json_reply(
        Json::object({{"returned", labelled(context, *database, std::move(outcome->returned))},
                      {"skipped", std::move(outcome->skipped)},
                      {"tokenConsumed", is_consumed}}));
}

} // namespace bibliotheca::ledger
