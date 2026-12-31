// Domain: holdings
#include "master/openbd.h"

#include "store/holdings.h"
#include "support/utc_time.h"

#include <portus/text.hpp>
#include <portus/util.hpp>

#include <utility>

namespace bibliotheca::master {
namespace {

using portus::Json;

constexpr int kTimeoutMs = 15'000;
constexpr std::size_t kMaxAnswerBytes = std::size_t{2} * 1024 * 1024;

// value ?? fallback
Json or_else(const Json& value, Json fallback) {
    return value.is_null() ? std::move(fallback) : value;
}

} // namespace

std::string book_key(std::string_view isbn) {
    std::string key;
    for (const char c : isbn)
        if ((c >= '0' && c <= '9') || c == ' ' || c == 'X' || c == 'x') key += c;
    return key;
}

std::optional<BookMeta> read_openbd_answer(std::string_view body, std::string_view key) {
    Json answer;
    try {
        answer = Json::parse(portus::utf8_decode_lossy(body));
    } catch (const portus::JsonError&) {
        return std::nullopt;
    }
    if (answer.items().empty()) return std::nullopt;
    const Json& summary = answer.items().front().at("summary");
    if (!summary.is_object()) return std::nullopt;
    BookMeta book{Json::object({{"isbn", or_else(summary.at("isbn"), std::string(key))},
                                {"title", or_else(summary.at("title"), "(no title)")},
                                {"author", summary.at("author")},
                                {"publisher", summary.at("publisher")},
                                {"cover", summary.at("cover")}})};
    if (!book.json.at("isbn").is_string() || !book.json.at("title").is_string())
        return std::nullopt;
    return book;
}

BookMaster::BookMaster(std::string openbd_url, portus::FetchCancelFlag cancel, Report report)
    : openbd_url_(std::move(openbd_url)), cancel_(std::move(cancel)), report_(std::move(report)) {}

std::optional<BookMeta> BookMaster::look_up(lapilli::sqlite::Database& database,
                                            std::string_view isbn) const {
    const std::string key = book_key(isbn);
    if (key.empty()) return std::nullopt;
    if (const std::optional<std::string> cached = store::find_cached_book(database, key)) {
        try {
            return BookMeta{Json::parse(*cached)};
        } catch (const portus::JsonError&) {
            report_("[openbd] cached metadata is not JSON; fetching again"); // 下で取り直す
        }
    }
    std::optional<BookMeta> book = fetch(key);
    if (book)
        store::cache_book(database, key, book->title(), book->json.dump(), support::current_time());
    return book;
}

std::optional<BookMeta> BookMaster::fetch(const std::string& key) const {
    portus::FetchRequest request;
    request.headers = {{"accept", "application/json"}};
    request.timeout_ms = kTimeoutMs;
    request.max_response_bytes = kMaxAnswerBytes;
    request.cancel = cancel_;
    try {
        const portus::FetchResponse response =
            portus::fetch(openbd_url_ + "?isbn=" + portus::percent_encode_component(key), request);
        if (!response.ok()) return std::nullopt;
        return read_openbd_answer(response.body, key);
    } catch (const portus::FetchError& error) {
        report_(std::string("[openbd] fetch failed: ") + error.what());
        return std::nullopt;
    }
}

} // namespace bibliotheca::master
