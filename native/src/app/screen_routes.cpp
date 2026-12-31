// Domain: screens
#include "app/screen_routes.h"

#include "app/corpus_manifest.h"
#include "app/member.h"
#include "ledger/loan_view.h"
#include "screens/item_screen.h"
#include "screens/loan_screen.h"
#include "screens/page.h"
#include "screens/panel_screen.h"
#include "store/holdings.h"
#include "store/loans.h"
#include "store/return_tokens.h"
#include "support/utc_time.h"

#include <portus/markup.hpp>
#include <portus/web/net/url.hpp>

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace bibliotheca::app {
namespace {

using ledger::error_reply;
using portus::Json;
using portus::Reply;
using portus::RequestContext;
using portus::markup::Html;

constexpr int kOk = 200;
constexpr int kNotFound = 404;

Reply html_reply(const Html& content, int status = kOk) {
    return {status, content.str(), {{"content-type", "text/html; charset=utf-8"}}};
}

struct Visit {
    const ApiOptions& api;
    const RequestContext& request;
    const access::Identity& caller;
};

using ShowScreen = Reply (*)(const Visit& visit);

struct ScreenView {
    const char* method;
    const char* path;
    ShowScreen show;
    bool is_admin_only = false;
};

// 台帳の API と同じ手続きを動かして、答えの JSON を得る
Reply ask_ledger(const Visit& visit, std::string_view method, std::string_view path) {
    const ledger::LedgerRouteView* const route = ledger::find_ledger_route(method, path);
    if (route == nullptr) return error_reply(kNotFound, "not_found");
    return handle_as(*route, {visit.api.database, visit.api.books}, visit.request, visit.caller);
}

std::vector<ledger::LabelledLoan> labelled(const Visit& visit, lapilli::sqlite::Database& database,
                                           std::vector<store::Loan> loans) {
    return ledger::with_labels(visit.api.books, database, std::move(loans));
}

Reply show_shell(const Visit& visit) { return html_reply(screens::shell(visit.caller)); }

Reply show_mine(const Visit& visit) {
    const store::ConnectionPool::Lease database = visit.api.database.borrow();
    const bool includes_returned = visit.request.query_first("all") == "1";
    return html_reply(screens::loan_list(
        labelled(visit, *database,
                 store::list_loans_of(*database, visit.caller.user_id, includes_returned)),
        screens::LoanActions::None, "該当なし"));
}

Reply show_open(const Visit& visit) {
    const store::ConnectionPool::Lease database = visit.api.database.borrow();
    return html_reply(screens::loan_list(
        labelled(visit, *database, store::list_open_loans(*database)),
        visit.caller.is_admin ? screens::LoanActions::Return : screens::LoanActions::None,
        "貸出中のアイテムはありません"));
}

Reply show_lookup(const Visit& visit) {
    const Reply answer = ask_ledger(visit, "GET", "/items/lookup");
    if (answer.status != kOk) return answer;
    const Json found = Json::parse(answer.body);
    const Json& meta = found.at("meta");
    if (found.at("source") == Json("book")) return html_reply(screens::book_found(meta));
    return html_reply(screens::equipment_found(
        {.qr_code = meta.at("qrCode").as_string(),
         .name = meta.at("name").as_string(),
         .spec =
             meta.at("spec").is_null() ? std::nullopt : std::optional(meta.at("spec").as_string()),
         .added_at = {},
         .added_by_user_id = {}}));
}

Reply show_equipment(const Visit& visit) {
    return html_reply(screens::equipment_list(store::list_equipment(*visit.api.database.borrow())));
}

// 本文 {"codes": [...]} の機材だけ。"codes" が無ければ、すべて
Reply show_labels(const Visit& visit) {
    const std::optional<Json> body = ledger::read_json_body(visit.request);
    std::vector<store::Equipment> items = store::list_equipment(*visit.api.database.borrow());
    if (body && body->at("codes").is_array()) {
        std::erase_if(items, [&](const store::Equipment& item) {
            return std::ranges::none_of(body->at("codes").items(), [&](const Json& code) {
                return code == Json(item.qr_code);
            });
        });
    }
    return html_reply(screens::labels(items));
}

Reply warm_books(const Visit& visit) {
    Reply answer = ask_ledger(visit, "POST", "/items/books/bulk");
    if (answer.status != kOk) return answer;
    return html_reply(screens::bulk_result(Json::parse(answer.body)));
}

Reply issue_return_qr(const Visit& visit) {
    return html_reply(screens::return_qr(
        store::issue_return_token(*visit.api.database.borrow(), visit.caller.user_id,
                                  visit.caller.display_name, support::current_time())));
}

Reply look_up_return(const Visit& visit) {
    const std::optional<Json> body = ledger::read_json_body(visit.request);
    const store::ConnectionPool::Lease database = visit.api.database.borrow();
    const std::optional<store::ReturnToken> token = store::find_valid_return_token(
        *database, body ? body->at("token").as_string() : std::string(), support::current_time());
    if (!token) return error_reply(kNotFound, "token_invalid_or_expired");
    return html_reply(screens::return_choices(
        *token,
        labelled(visit, *database, store::list_loans_of(*database, token->user_id, false))));
}

// 宣言のデータの名前を、台帳の API の経路に当てる
Json read_declared(const Visit& visit, std::string_view data_id) {
    constexpr std::string_view kPrefix = "/api";
    for (const Json& endpoint : corpus_manifest().at("data").items()) {
        const std::string_view path = endpoint.at("path").as_string();
        if (endpoint.at("id") != Json(data_id) || !path.starts_with(kPrefix)) continue;
        const Reply answer = ask_ledger(visit, "GET", path.substr(kPrefix.size()));
        if (answer.status == kOk) return Json::parse(answer.body);
    }
    return Json::object();
}

Reply show_panel(const Visit& visit) {
    return html_reply(screens::panel(
        {.manifest = corpus_manifest(),
         .is_admin = visit.caller.is_admin,
         .read = [&visit](std::string_view data_id) { return read_declared(visit, data_id); }}));
}

constexpr ScreenView kScreens[]{
    {.method = "GET", .path = "/screen/shell", .show = show_shell},
    {.method = "GET", .path = "/screen/mine", .show = show_mine},
    {.method = "GET", .path = "/screen/open", .show = show_open},
    {.method = "GET", .path = "/screen/lookup", .show = show_lookup},
    {.method = "GET", .path = "/screen/panel", .show = show_panel},
    {.method = "POST", .path = "/screen/return-qr", .show = issue_return_qr},
    {.method = "GET", .path = "/screen/equipment", .show = show_equipment, .is_admin_only = true},
    {.method = "POST", .path = "/screen/labels", .show = show_labels, .is_admin_only = true},
    {.method = "POST", .path = "/screen/books", .show = warm_books, .is_admin_only = true},
    {.method = "POST", .path = "/screen/return", .show = look_up_return, .is_admin_only = true},
};

portus::RouteDef member_screen(const ScreenView& screen, const ApiOptions& api) {
    portus::RouteDef def(screen.method, screen.path, [screen, api](RequestContext& request) {
        return never_stored(for_member(api.verifier, request, [&](const access::Identity& caller) {
            constexpr int kForbidden = 403;
            if (screen.is_admin_only && !caller.is_admin)
                return error_reply(kForbidden, "admin_required");
            return screen.show({api, request, caller});
        }));
    });
    return def.without_body_merge();
}

// 誰にでも同じ外枠。新しい版がすぐ見えるように、毎回確かめさせる
portus::RouteDef page_route(const char* path, const Html& content) {
    Reply reply = html_reply(content);
    reply.headers.emplace_back("cache-control", "no-cache");
    return {"GET", path, [reply](RequestContext&) { return reply; }};
}

// ログインの入口。戻り先は、この画面の公開の URL
std::string login_url(const ScreenOptions& options) {
    return options.cernere_url + "/auth/login?project=bibliotheca&return=" +
           portus::web::url::encode_uri_component(options.audience + "/");
}

} // namespace

std::vector<portus::RouteDef> screen_routes(const ScreenOptions& options, const ApiOptions& api) {
    std::vector<portus::RouteDef> routes;
    const Html home = screens::page(login_url(options));
    routes.push_back(page_route("/", home));
    routes.push_back(page_route("/index.html", home));
    routes.push_back(page_route("/labels", screens::labels_page()));
    routes.push_back(page_route("/declarative.html", screens::panel_page()));
    for (const ScreenView& screen : kScreens) routes.push_back(member_screen(screen, api));
    return routes;
}

} // namespace bibliotheca::app
