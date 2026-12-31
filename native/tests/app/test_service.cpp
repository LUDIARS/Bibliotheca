// Domain: service-runtime
#include "app/service.h"
#include "paseto_token.h"
#include "store/holdings.h"
#include "support/utc_time.h"
#include "temp_folder.h"

#include <lapilli/test/check.hpp>

#include <portus/crypto.hpp>
#include <portus/event_loop.hpp>
#include <portus/net.hpp>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>

using namespace bibliotheca;
using portus::Json;

namespace {

const std::string kDelegationToken(43, 'a');

// 空いているポートで、本物の HTTP の口を動かす。OpenBD の代わりも、同じプロセスで動かす
class RunningService {
public:
    RunningService()
        : pool_(folder_.path()), verifier_(bibliotheca::testing::TokenIssuer::kAudience, {"boss"}) {
        (void)verifier_.keys().merge({issuer_.public_key()});
        pool_.borrow()->exec(
            "INSERT INTO equipment VALUES ('BB-1', 'カメラ', NULL, '2026-01-01', 'registrar')");
        portus::HttpServerOptions openbd;
        openbd.routes.emplace_back("GET", "/get", [](portus::RequestContext& request) {
            const std::string isbn = request.query_first("isbn").value_or("");
            return portus::json(
                isbn.starts_with("978")
                    ? Json::array({Json::object(
                          {{"summary", Json::object({{"isbn", isbn}, {"title", "本 " + isbn}})}})})
                    : Json::array({nullptr}));
        });
        openbd_.emplace(loop_.loop(), std::move(openbd));
        loop_.loop().dispatch_sync([&] { openbd_port_ = openbd_->listen(0); });
        books_.emplace("http://127.0.0.1:" + std::to_string(openbd_port_) + "/get", nullptr,
                       [](const std::string&) {});
        http_.emplace(
            loop_.loop(),
            app::http_options(
                {.version = "9.8.7",
                 .port = 17501,
                 .public_dir = std::filesystem::path(BIBLIOTHECA_REPOSITORY_DIR) / "public",
                 .web_dir = std::filesystem::path(BIBLIOTHECA_REPOSITORY_DIR) / "web",
                 .cernere_url = "https://cernere.example",
                 .audience = "https://books.example",
                 .api = {.database = pool_,
                         .books = *books_,
                         .verifier = verifier_,
                         .consume_delegation =
                             [this](const Json& request) { return consume(request); }}},
                portus::Logger()));
        loop_.loop().dispatch_sync([&] { port_ = http_->listen(0); });
    }
    ~RunningService() {
        http_->close();
        openbd_->close();
    }
    RunningService(const RunningService&) = delete;
    RunningService& operator=(const RunningService&) = delete;

    [[nodiscard]] portus::FetchResponse send(const std::string& method, const std::string& path,
                                             portus::HeaderList headers = {},
                                             std::string body = {}) const {
        portus::FetchRequest request;
        request.method = method;
        request.headers = std::move(headers);
        request.body = std::move(body);
        request.return_redirects = true;
        return portus::fetch("http://127.0.0.1:" + std::to_string(port_) + path, request);
    }
    [[nodiscard]] portus::FetchResponse as(const std::string& user, const std::string& method,
                                           const std::string& path, const Json& body = {}) const {
        return send(method, path, {{"authorization", "Bearer " + issuer_.token(user)}},
                    body.is_null() ? "" : body.dump());
    }
    [[nodiscard]] portus::FetchResponse delegated(const std::string& method,
                                                  const std::string& path,
                                                  const std::string& body = {}) const {
        return send(method, "/api/integrations/glab" + path,
                    {{"authorization", "Cernere-Delegation " + kDelegationToken},
                     {"x-cernere-request-id", "request-1"}},
                    body);
    }

    std::atomic<int> consumed{0};
    std::atomic<bool> is_cernere_away{false};
    std::string risk = "read"; // 要求の前に決める

private:
    [[nodiscard]] std::optional<Json> consume(const Json& request) {
        ++consumed;
        if (is_cernere_away) return std::nullopt;
        return Json::object(
            {{"allowed", true},
             {"requestId", request.at("requestId")},
             {"sourceProject", "glab"},
             {"projectKey", "bibliotheca"},
             {"user", Json::object({{"id", "ann"},
                                    {"role", "general"},
                                    {"displayName", "Ann"},
                                    {"email", nullptr}})},
             {"risk", risk},
             {"expiresAt", support::iso_text(support::current_time() + std::chrono::seconds(20))}});
    }

    bibliotheca::testing::TempFolder folder_;
    bibliotheca::testing::TokenIssuer issuer_;
    store::ConnectionPool pool_;
    access::TokenVerifier verifier_;
    std::optional<master::BookMaster> books_;
    portus::LoopThread loop_;
    std::optional<portus::HttpServer> openbd_;
    std::optional<portus::HttpServer> http_;
    int openbd_port_ = 0;
    int port_ = 0;
};

void check_error(const portus::FetchResponse& response, int status, const std::string& code) {
    LAPILLI_CHECK_EQ(response.body, R"({"error":")" + code + R"("})");
    LAPILLI_CHECK_EQ(response.status, status);
}

} // namespace

LAPILLI_TEST("認証の要らない口と、知らないパス") {
    const RunningService service;
    const portus::FetchResponse health = service.send("GET", "/api/health");
    LAPILLI_CHECK_EQ(
        health.body,
        std::string(R"({"ok":true,"service":"bibliotheca","version":"9.8.7","port":17501})"));
    LAPILLI_CHECK_EQ(health.headers.get("access-control-allow-origin"), std::string("*"));
    LAPILLI_CHECK_EQ(health.headers.get("x-frame-options"), std::string("SAMEORIGIN"));
    const portus::FetchResponse manifest = service.send("GET", "/.well-known/corpus-service.json");
    LAPILLI_CHECK_EQ(Json::parse(manifest.body).at("version").as_string(),
                     std::string(BIBLIOTHECA_APP_VERSION));

    check_error(service.send("GET", "/api/none"), 404, "not_found");
    const portus::FetchResponse unknown = service.send("GET", "/none");
    LAPILLI_CHECK_EQ(unknown.status, 302);
    LAPILLI_CHECK_EQ(unknown.headers.get("location"), std::string("/"));
    LAPILLI_CHECK_EQ(service.send("GET", "/style.css").status, 200);

    const portus::FetchResponse preflight = service.send(
        "OPTIONS", "/api/loans", {{"access-control-request-headers", "authorization, x-a"}});
    LAPILLI_CHECK_EQ(preflight.status, 204);
    LAPILLI_CHECK_EQ(preflight.headers.get("access-control-allow-headers"),
                     std::string("authorization,x-a"));
}

LAPILLI_TEST("だれか分からない要求と、管理者でない要求を断る") {
    const RunningService service;
    check_error(service.send("GET", "/api/me"), 401, "unauthorized");
    check_error(service.send("GET", "/api/me", {{"authorization", "Bearer x"}}), 401,
                "invalid_token");
    LAPILLI_CHECK_EQ(
        service.as("ann", "GET", "/api/me").body,
        std::string(
            R"({"userId":"ann","displayName":"ann さん","role":"general","isAdmin":false})"));
    for (const char* const path :
         {"/api/items/books", "/api/items/books/bulk", "/api/loans/1/return", "/api/returns/lookup",
          "/api/returns/confirm"}) {
        check_error(service.as("ann", "POST", path, Json::object()), 403, "admin_required");
    }
    check_error(service.as("boss", "POST", "/api/items/equipment", Json::object()), 403,
                "executive_cc_import_required");
    check_error(service.send("DELETE", "/api/items/books/1"), 401, "unauthorized");
    const portus::FetchResponse unknown = service.as("ann", "GET", "/api/items/books/1");
    check_error(unknown, 404, "not_found");
    LAPILLI_CHECK_EQ(unknown.headers.get("cache-control"), std::string("private, no-store"));
}

LAPILLI_TEST("本を登録して、借りて、返す") {
    const RunningService service;
    check_error(service.as("boss", "POST", "/api/items/books", Json::object({{"isbn", "12"}})), 400,
                "invalid_isbn");
    check_error(
        service.as("boss", "POST", "/api/items/books", Json::object({{"isbn", "1111111111"}})), 404,
        "book_not_found");
    const portus::FetchResponse registered = service.as(
        "boss", "POST", "/api/items/books", Json::object({{"isbn", "978-4-00-000000-0"}}));
    LAPILLI_CHECK_EQ(registered.status, 201);
    LAPILLI_CHECK_EQ(registered.body, std::string(R"({"isbn":"9784000000000"})"));

    const Json wanted = Json::object({{"source", "book"}, {"external_key", "9784000000000"}});
    const portus::FetchResponse lent = service.as("ann", "POST", "/api/loans", wanted);
    LAPILLI_CHECK_EQ(lent.status, 201);
    const Json loan = Json::parse(lent.body).at("loan");
    LAPILLI_CHECK_EQ(loan.at("borrower_user_id").as_string(), std::string("ann"));
    const portus::FetchResponse refused = service.as("ben", "POST", "/api/loans", wanted);
    LAPILLI_CHECK_EQ(refused.status, 409);
    LAPILLI_CHECK(Json::parse(refused.body).at("loan") == loan);
    const Json books = Json::parse(service.as("ann", "GET", "/api/items/books").body);
    LAPILLI_CHECK_EQ(books.at("items").items().at(0).at("on_loan").as_number(), 1.0);

    const Json open = Json::parse(service.as("ben", "GET", "/api/loans/open").body);
    LAPILLI_CHECK_EQ(open.at("items").items().at(0).at("label").as_string(),
                     std::string("本 9784000000000"));
    const std::string id = loan.at("id").dump();
    LAPILLI_CHECK_EQ(service.as("boss", "POST", "/api/loans/" + id + "/return").status, 200);
    check_error(service.as("boss", "POST", "/api/loans/" + id + "/return"), 404,
                "not_open_or_missing");
    check_error(service.as("boss", "POST", "/api/loans/x/return"), 400, "bad_id");
    LAPILLI_CHECK_EQ(
        Json::parse(service.as("ann", "GET", "/api/loans/mine").body).at("items").items().size(),
        std::size_t{0});
    LAPILLI_CHECK_EQ(Json::parse(service.as("ann", "GET", "/api/loans/mine?all=1").body)
                         .at("items")
                         .items()
                         .size(),
                     std::size_t{1});
}

LAPILLI_TEST("借りる要求の形を確かめる") {
    const RunningService service;
    const auto borrow = [&service](const Json& body) {
        return service.as("ann", "POST", "/api/loans", body);
    };
    check_error(service.as("ann", "POST", "/api/loans"), 400, "bad_json");
    check_error(borrow(Json(0)), 400, "bad_json");
    check_error(borrow(Json::object({{"source", "cd"}})), 400, "bad_source");
    check_error(borrow(Json::object({{"source", "book"}})), 400, "bad_external_key");
    check_error(borrow(Json::object({{"source", "book"}, {"external_key", "1"}})), 404,
                "book_not_found");
    check_error(borrow(Json::object({{"source", "equipment"}, {"external_key", "BB-2"}})), 404,
                "equipment_not_registered");
    check_error(
        borrow(Json::object({{"source", "equipment"}, {"external_key", "BB-1"}, {"due_at", 5}})),
        400, "bad_due_at");
    check_error(service.as("ann", "GET", "/api/items/lookup?source=book"), 400, "bad_key");
    LAPILLI_CHECK_EQ(
        service.as("ann", "GET", "/api/items/lookup?source=equipment&key=BB-1").body,
        std::string(
            R"({"source":"equipment","meta":{"qrCode":"BB-1","name":"カメラ","spec":null}})"));
}

LAPILLI_TEST("本をまとめて調べると、1 冊ずつ結果が返る") {
    const RunningService service;
    LAPILLI_CHECK_EQ(
        service
            .as("boss", "POST", "/api/items/books/bulk",
                Json::object({{"isbns", Json::array({"978-1", "2", 3, nullptr})}}))
            .body,
        std::string(
            R"({"ok":1,"total":4,"results":[{"isbn":"9781","ok":true,"title":"本 9781"},)"
            R"({"isbn":"2","ok":false},{"isbn":"3","ok":false},{"isbn":"null","ok":false}]})"));
    check_error(service.as("boss", "POST", "/api/items/books/bulk", Json::object()), 400,
                "isbns_required");
}

LAPILLI_TEST("返却の QR を読んで、選んだ物だけを返す") {
    const RunningService service;
    const auto borrow = [&service](const std::string& user, const std::string& key) {
        const Json body = Json::object({{"source", "book"}, {"external_key", key}});
        return Json::parse(service.as(user, "POST", "/api/loans", body).body).at("loan").at("id");
    };
    const Json first = borrow("ann", "9781");
    const Json second = borrow("ann", "9782");
    const Json others = borrow("ben", "9783");
    const Json issued = Json::parse(service.as("ann", "POST", "/api/returns/token").body);
    LAPILLI_CHECK_EQ(issued.at("ttlSeconds").as_number(), 60.0);
    const Json& token = issued.at("token");

    const Json found = Json::parse(
        service.as("boss", "POST", "/api/returns/lookup", Json::object({{"token", token}})).body);
    LAPILLI_CHECK_EQ(found.at("borrower").at("userId").as_string(), std::string("ann"));
    LAPILLI_CHECK_EQ(found.at("openLoans").items().size(), std::size_t{2});

    const auto confirm = [&](const Json& ids) {
        return service.as("boss", "POST", "/api/returns/confirm",
                          Json::object({{"token", token}, {"loanIds", ids}}));
    };
    check_error(confirm(Json::array()), 400, "no_loans_selected");
    LAPILLI_CHECK_EQ(confirm(Json::array({others})).body,
                     R"({"error":"no_loans_returned","skipped":[)" + others.dump() + "]}");
    const Json partial = Json::parse(confirm(Json::array({first, others})).body);
    LAPILLI_CHECK(partial.at("tokenConsumed") == Json(false));
    const Json complete = Json::parse(confirm(Json::array({second})).body);
    LAPILLI_CHECK(complete.at("tokenConsumed") == Json(true));
    LAPILLI_CHECK_EQ(complete.at("returned").items().at(0).at("label").as_string(),
                     std::string("本 9782"));
    check_error(confirm(Json::array({others})), 404, "token_invalid_or_expired");
}

LAPILLI_TEST("SPEC-BB-GLAB-SCOPED-DELEGATION-001: 許可を使い切ってから、本人として動く") {
    RunningService service;
    service.risk = "important";
    const std::string body = R"({"source":"equipment","external_key":"BB-1","borrowerUserId":"x"})";
    const portus::FetchResponse lent = service.delegated("POST", "/loans", body);
    LAPILLI_CHECK_EQ(lent.status, 201);
    LAPILLI_CHECK_EQ(Json::parse(lent.body).at("loan").at("borrower_user_id").as_string(),
                     std::string("ann"));
    LAPILLI_CHECK_EQ(lent.headers.get("cache-control"), std::string("private, no-store"));
    check_error(service.delegated("POST", "/loans", body), 409, "already_borrowed");
    check_error(service.delegated("POST", "/items/books", "{}"), 403, "admin_required");
    service.risk = "read";
    LAPILLI_CHECK_EQ(service.delegated("GET", "/items/equipment").body,
                     std::string(R"({"items":[{"qr_code":"BB-1","name":"カメラ","spec":null,)"
                                 R"("added_at":"2026-01-01"}]})"));
    check_error(service.delegated("GET", "/items/books/"), 403, "unclassified_glab_operation");
    LAPILLI_CHECK_EQ(service.consumed.load(), 5);
    check_error(service.delegated("GET", "/me"), 503, "current_delegation_unconfirmed");
    service.is_cernere_away = true;
    check_error(service.delegated("GET", "/items/equipment"), 503,
                "current_delegation_unconfirmed");
}

LAPILLI_TEST("委譲の口の、開けていない操作は、Cernere に聞く前に断る") {
    const RunningService service;
    for (const auto& [method, path] :
         std::initializer_list<std::pair<const char*, const char*>>{{"GET", "/loans/open"},
                                                                    {"GET", "/me/"},
                                                                    {"POST", "/loans/"},
                                                                    {"POST", "/items/books/bulk"},
                                                                    {"PUT", "/me"},
                                                                    {"GET", ""}}) {
        check_error(service.delegated(method, path), 403, "unclassified_glab_operation");
    }
    LAPILLI_CHECK_EQ(service.delegated("HEAD", "/items/equipment").status, 403);
    check_error(service.as("ann", "GET", "/api/integrations/glab/me"), 401,
                "scoped_delegation_required");
    check_error(service.delegated("POST", "/loans", std::string(65 * 1024, 'x')), 413,
                "invalid_delegated_body");
    LAPILLI_CHECK_EQ(service.consumed.load(), 0);
}

LAPILLI_TEST("画面の外枠は誰にでも返し、中身は会員にだけ返す") {
    const RunningService service;
    const portus::FetchResponse home = service.send("GET", "/");
    LAPILLI_CHECK_EQ(home.status, 200);
    LAPILLI_CHECK_EQ(home.headers.get("content-type"), std::string("text/html; charset=utf-8"));
    LAPILLI_CHECK_EQ(home.headers.get("cache-control"), std::string("no-cache"));
    LAPILLI_CHECK(home.body.find("https://cernere.example/auth/login?project=bibliotheca&amp;"
                                 "return=https%3A%2F%2Fbooks.example%2F") != std::string::npos);
    LAPILLI_CHECK_EQ(service.send("GET", "/index.html").body, home.body);
    LAPILLI_CHECK_EQ(service.send("GET", "/labels").status, 200);
    LAPILLI_CHECK_EQ(service.send("GET", "/declarative.html").status, 200);
    LAPILLI_CHECK_EQ(service.send("GET", "/app.js").status, 200);

    check_error(service.send("GET", "/screen/shell"), 401, "unauthorized");
    const portus::FetchResponse shell = service.as("ann", "GET", "/screen/shell");
    LAPILLI_CHECK_EQ(shell.status, 200);
    LAPILLI_CHECK_EQ(shell.headers.get("cache-control"), std::string("private, no-store"));
    for (const char* const path : {"/screen/labels", "/screen/books", "/screen/return"})
        check_error(service.as("ann", "POST", path, Json::object()), 403, "admin_required");
    check_error(service.as("ann", "GET", "/screen/equipment"), 403, "admin_required");
}

LAPILLI_TEST("画面の断片: 確かめて、借りて、QR を見せて返す") {
    const RunningService service;
    const auto body_has = [](const portus::FetchResponse& response, const std::string& text) {
        return response.status == 200 && response.body.find(text) != std::string::npos;
    };
    LAPILLI_CHECK(body_has(service.as("ann", "GET", "/screen/lookup?source=book&key=9784101001029"),
                           "本 978"));
    LAPILLI_CHECK(
        body_has(service.as("ann", "GET", "/screen/lookup?source=equipment&key=BB-1"), "カメラ"));
    check_error(service.as("ann", "GET", "/screen/lookup?source=equipment&key=X"), 404,
                "not_found");
    LAPILLI_CHECK_EQ(service
                         .as("ann", "POST", "/api/loans",
                             Json::object({{"source", "equipment"}, {"external_key", "BB-1"}}))
                         .status,
                     201);
    LAPILLI_CHECK(body_has(service.as("ann", "GET", "/screen/mine"), "カメラ"));
    LAPILLI_CHECK(body_has(service.as("ann", "GET", "/screen/open"), "カメラ"));
    LAPILLI_CHECK(!body_has(service.as("ann", "GET", "/screen/open"), "data-return"));
    LAPILLI_CHECK(body_has(service.as("boss", "GET", "/screen/open"), R"(data-return="1")"));
    LAPILLI_CHECK(body_has(service.as("boss", "GET", "/screen/panel"), "/api/loans/1/return"));
    LAPILLI_CHECK(body_has(service.as("ann", "POST", "/screen/return-qr"), "<svg"));

    const std::string token =
        Json::parse(service.as("ann", "POST", "/api/returns/token").body).at("token").as_string();
    LAPILLI_CHECK(body_has(
        service.as("boss", "POST", "/screen/return", Json::object({{"token", token}})), "カメラ"));
    check_error(service.as("boss", "POST", "/screen/return", Json::object({{"token", "x"}})), 404,
                "token_invalid_or_expired");
    LAPILLI_CHECK(body_has(service.as("boss", "GET", "/screen/equipment"), "BB-1"));
    LAPILLI_CHECK(
        body_has(service.as("boss", "POST", "/screen/labels", Json::object()), "1 items"));
    LAPILLI_CHECK(body_has(
        service.as("boss", "POST", "/screen/labels", Json::object({{"codes", Json::array({"X"})}})),
        "印刷対象がありません"));
    LAPILLI_CHECK(body_has(service.as("boss", "POST", "/screen/books",
                                      Json::object({{"isbns", Json::array({"9784101001029"})}})),
                           "1 / 1 件"));
}

LAPILLI_TEST("読み取りの部品 (ZXing) は、npm の @zxing/browser 0.1.5 の中身のまま") {
    const RunningService service;
    LAPILLI_CHECK_EQ(
        portus::hex(portus::sha256(service.send("GET", "/vendor/zxing-browser.min.js").body)),
        std::string("b5ad3df920738ca7adcb74508d7e6b6a5b9024993fb9a0c702da1ad8964eca07"));
}
