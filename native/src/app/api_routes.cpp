// Domain: service-runtime
#include "app/api_routes.h"

#include "delegation/delegated_request.h"
#include "ledger/reply.h"
#include "support/utc_time.h"

#include <array>
#include <optional>
#include <string>
#include <utility>

namespace bibliotheca::app {
namespace {

using ledger::error_reply;
using ledger::LedgerRouteView;
using portus::Reply;
using portus::RequestContext;

constexpr int kUnauthorized = 401;
constexpr int kForbidden = 403;
constexpr int kNotFound = 404;
constexpr int kRequestEnded = 408;
constexpr int kPayloadTooLarge = 413;
constexpr int kUnavailable = 503;
constexpr std::string_view kBooksPath = "/api/items/books";

Reply never_stored(Reply reply) {
    reply.headers.emplace_back("cache-control", "private, no-store");
    return reply;
}

Reply handle_as(const LedgerRouteView& route, const ledger::LedgerContext& context,
                const RequestContext& request, const access::Identity& caller) {
    if (route.is_admin_only && !caller.is_admin) return error_reply(kForbidden, "admin_required");
    return route.handle(context, request, caller);
}

// token の持ち主が分かれば answer の応答、分からなければ 401
template <class Answer>
Reply for_member(const access::TokenVerifier& verifier, const RequestContext& request,
                 const Answer& answer) {
    const std::optional<std::string> token = access::token_of(request.headers);
    if (!token) return error_reply(kUnauthorized, "unauthorized");
    const std::optional<access::Identity> caller = verifier.verify(*token);
    return caller ? answer(*caller) : error_reply(kUnauthorized, "invalid_token");
}

portus::RouteDef member_route(const ApiOptions& options, const LedgerRouteView& route) {
    const std::string path = "/api" + std::string(route.path);
    const bool is_private = path.starts_with(kBooksPath);
    portus::RouteDef def(
        std::string(route.method), path, [options, route, is_private](RequestContext& request) {
            return for_member(options.verifier, request, [&](const access::Identity& caller) {
                Reply reply = handle_as(route, {options.database, options.books}, request, caller);
                return is_private ? never_stored(std::move(reply)) : reply;
            });
        });
    return def.without_body_merge();
}

// 本の口の下は、どのパスも、だれの要求かを先に確かめる
portus::RouteDef unknown_book_route(const ApiOptions& options, const char* method) {
    portus::RouteDef def(
        method, std::string(kBooksPath) + "/{rest:*}", [options](RequestContext& request) {
            return for_member(options.verifier, request, [](const access::Identity&) {
                return never_stored(error_reply(kNotFound, "not_found"));
            });
        });
    return def.without_body_merge();
}

Reply unclassified() { return error_reply(kForbidden, "unclassified_glab_operation"); }

const LedgerRouteView* find_route(std::string_view method, std::string_view path) {
    for (const LedgerRouteView& route : ledger::ledger_routes())
        if (route.method == method && route.path == path) return &route;
    return nullptr;
}

// 委譲された要求を、許可を使い切ってから 1 回だけ動かす。許可が確かめられなければ、台帳に触らない
Reply answer_delegate(const ApiOptions& options, const RequestContext& request) {
    const std::optional<delegation::OperationView> operation =
        delegation::glab_operation(request.method, request.path);
    if (!operation) return unclassified();
    const std::optional<delegation::DelegatedRequest> wanted = delegation::read_delegated_request(
        *operation, request.method, request.target, request.headers);
    if (!wanted) return error_reply(kUnauthorized, "scoped_delegation_required");
    const std::optional<portus::Json> answer = options.consume_delegation(
        delegation::consume_request(*wanted, request.headers, request.body));
    std::optional<access::Identity> caller =
        answer ? delegation::read_decision(*answer, *wanted, support::current_time())
               : std::nullopt;
    if (!caller) return error_reply(kUnavailable, "current_delegation_unconfirmed");
    if (request.client_disconnected()) return error_reply(kRequestEnded, "invalid_delegated_body");
    caller->is_admin = options.verifier.is_admin(caller->user_id);
    const LedgerRouteView* const route = find_route(
        request.method, std::string_view(request.path).substr(delegation::kGlabPrefix.size()));
    if (route == nullptr) return never_stored(unclassified()); // 末尾に / の付いた本の口
    return never_stored(handle_as(
        *route, {options.database, options.books, ledger::Audience::Delegate}, request, *caller));
}

portus::RouteDef delegated_route(const ApiOptions& options, const char* method) {
    portus::RouteDef def(
        method, std::string(delegation::kGlabPrefix) + "/{rest:*}",
        [options](RequestContext& request) { return answer_delegate(options, request); });
    return def.without_body_merge().with_body_limit(delegation::max_delegated_body(method));
}

} // namespace

std::vector<portus::RouteDef> api_routes(const ApiOptions& options) {
    std::vector<portus::RouteDef> routes;
    for (const LedgerRouteView& route : ledger::ledger_routes())
        routes.push_back(member_route(options, route));
    for (const char* const method : {"GET", "POST", "PUT", "PATCH", "DELETE"})
        routes.push_back(unknown_book_route(options, method));
    for (const char* const method : {"GET", "POST"})
        routes.push_back(delegated_route(options, method));
    return routes;
}

std::optional<Reply> refuse_delegated_head(const portus::RequestHead& head, bool is_too_large) {
    const std::string_view target = head.target;
    const std::string_view path = target.substr(0, target.find('?'));
    if (path != delegation::kGlabPrefix &&
        !path.starts_with(std::string(delegation::kGlabPrefix) + "/")) {
        return std::nullopt;
    }
    const std::optional<delegation::OperationView> operation =
        delegation::glab_operation(head.method, path);
    if (!operation || !is_too_large) return unclassified();
    if (!delegation::read_delegated_request(*operation, head.method, target, head.headers))
        return error_reply(kUnauthorized, "scoped_delegation_required");
    return error_reply(kPayloadTooLarge, "invalid_delegated_body");
}

} // namespace bibliotheca::app
