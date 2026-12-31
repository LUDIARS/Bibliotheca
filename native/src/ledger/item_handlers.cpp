// Domain: holdings
#include "ledger/item_handlers.h"

#include "ledger/reply.h"
#include "store/holdings.h"
#include "store/item_source.h"
#include "support/utc_time.h"

#include <portus/json.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>

namespace bibliotheca::ledger {
namespace {

using portus::Json;
using portus::Reply;

constexpr int kCreated = 201;
constexpr int kBadRequest = 400;
constexpr int kForbidden = 403;
constexpr int kNotFound = 404;
constexpr int kRequestEnded = 408;

Json or_null(const std::optional<std::string>& text) { return text ? Json(*text) : Json(); }

// /^[0-9Xx -]{10,20}$/
bool is_isbn_shape(std::string_view text) {
    constexpr std::size_t kShortest = 10;
    constexpr std::size_t kLongest = 20;
    return text.size() >= kShortest && text.size() <= kLongest &&
           std::ranges::all_of(text, [](char c) {
               return (c >= '0' && c <= '9') || c == 'X' || c == 'x' || c == ' ' || c == '-';
           });
}

// 一覧の中の、文字列でないものを、答えに書く形 (JavaScript の String(value))
std::string text_of(const Json& value) {
    return value.is_array() || value.is_object() ? "[object Object]" : value.dump();
}

} // namespace

Reply show_me(const LedgerContext&, const portus::RequestContext&, const access::Identity& caller) {
    return json_reply(Json::object({{"userId", caller.user_id},
                                    {"displayName", or_null(caller.display_name)},
                                    {"role", caller.role},
                                    {"isAdmin", caller.is_admin}}));
}

Reply look_up_item(const LedgerContext& context, const portus::RequestContext& request,
                   const access::Identity&) {
    const std::optional<store::ItemSource> source =
        store::source_from_name(request.query_first("source").value_or(""));
    if (!source) return error_reply(kBadRequest, "bad_source");
    const std::string key = request.query_first("key").value_or("");
    if (key.empty()) return error_reply(kBadRequest, "bad_key");
    const store::ConnectionPool::Lease database = context.database.borrow();
    if (*source == store::ItemSource::Book) {
        const std::optional<master::BookMeta> book = context.books.look_up(*database, key);
        if (!book) return error_reply(kNotFound, "not_found");
        return json_reply(Json::object({{"source", "book"}, {"meta", book->json}}));
    }
    const std::optional<store::Equipment> equipment = store::find_equipment(*database, key);
    if (!equipment) return error_reply(kNotFound, "not_found");
    return json_reply(Json::object({{"source", "equipment"},
                                    {"meta", Json::object({{"qrCode", equipment->qr_code},
                                                           {"name", equipment->name},
                                                           {"spec", or_null(equipment->spec)}})}}));
}

Reply list_equipment_items(const LedgerContext& context, const portus::RequestContext&,
                           const access::Identity&) {
    Json items = Json::array();
    for (const store::Equipment& equipment : store::list_equipment(*context.database.borrow())) {
        Json item = Json::object({{"qr_code", equipment.qr_code},
                                  {"name", equipment.name},
                                  {"spec", or_null(equipment.spec)},
                                  {"added_at", equipment.added_at}});
        if (context.audience == Audience::Member)
            item.set("added_by_user_id", equipment.added_by_user_id);
        items.push_back(std::move(item));
    }
    return json_reply(Json::object({{"items", std::move(items)}}));
}

Reply refuse_equipment(const LedgerContext&, const portus::RequestContext&,
                       const access::Identity&) {
    return error_reply(kForbidden, "executive_cc_import_required");
}

Reply list_books(const LedgerContext& context, const portus::RequestContext&,
                 const access::Identity&) {
    Json items = Json::array();
    for (const store::BookHolding& book : store::list_book_holdings(*context.database.borrow())) {
        items.push_back(Json::object({{"isbn", book.isbn},
                                      {"title", or_null(book.title)},
                                      {"added_at", book.added_at},
                                      {"on_loan", book.is_on_loan ? 1 : 0}}));
    }
    return json_reply(Json::object({{"items", std::move(items)}}));
}

Reply register_book(const LedgerContext& context, const portus::RequestContext& request,
                    const access::Identity& caller) {
    const std::optional<Json> body = read_json_body(request);
    std::string isbn = body ? body->at("isbn").as_string() : std::string();
    if (!is_isbn_shape(isbn)) return error_reply(kBadRequest, "invalid_isbn");
    std::erase_if(isbn, [](char c) { return c == ' ' || c == '-'; });
    const store::ConnectionPool::Lease database = context.database.borrow();
    const std::optional<master::BookMeta> book = context.books.look_up(*database, isbn);
    if (!book) return error_reply(kNotFound, "book_not_found");
    // 書誌を待つ間に相手がいなくなったら、台帳に書かない
    if (request.client_disconnected()) return error_reply(kRequestEnded, "request_ended");
    store::register_book_holding(*database, book->isbn(), caller.user_id, support::current_time());
    return json_reply(Json::object({{"isbn", book->isbn()}}), kCreated);
}

Reply warm_books(const LedgerContext& context, const portus::RequestContext& request,
                 const access::Identity&) {
    const std::optional<Json> body = read_json_body(request);
    if (!body || !body->at("isbns").is_array()) return error_reply(kBadRequest, "isbns_required");
    const store::ConnectionPool::Lease database = context.database.borrow();
    Json results = Json::array();
    std::size_t found = 0;
    for (const Json& wanted : body->at("isbns").items()) {
        if (request.client_disconnected()) return error_reply(kRequestEnded, "request_ended");
        const std::optional<master::BookMeta> book =
            wanted.is_string() ? context.books.look_up(*database, wanted.as_string())
                               : std::nullopt;
        if (book) {
            ++found;
            results.push_back(
                Json::object({{"isbn", book->isbn()}, {"ok", true}, {"title", book->title()}}));
        } else {
            results.push_back(
                Json::object({{"isbn", wanted.is_string() ? wanted.as_string() : text_of(wanted)},
                              {"ok", false}}));
        }
    }
    const std::size_t total = results.items().size();
    return json_reply(
        Json::object({{"ok", found}, {"total", total}, {"results", std::move(results)}}));
}

} // namespace bibliotheca::ledger
