// Domain: service-runtime
#include "app/service.h"

#include "app/corpus_manifest.h"
#include "app/screen_routes.h"
#include "ledger/reply.h"

#include <portus/http_static.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include <array>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

namespace bibliotheca::app {
namespace {

using portus::Json;
using portus::Reply;
using portus::RequestHead;

// 書誌 (外のサービス) を待つ要求が何本かあっても、ほかの要求を止めない
constexpr std::size_t kWorkerThreads = 16;

constexpr const char* kPlainText = "text/plain; charset=UTF-8"; // Hono は、本文が空でも付ける

struct HeaderView {
    std::string_view name;
    std::string_view value;
};

// Hono の secureHeaders と同じ。COOP / COEP / CORP は、Corpus の中に出す画面を壊すので付けない
constexpr std::array<HeaderView, 9> kSecurityHeaders{{
    {"origin-agent-cluster", "?1"},
    {"referrer-policy", "no-referrer"},
    {"strict-transport-security", "max-age=15552000; includeSubDomains"},
    {"x-content-type-options", "nosniff"},
    {"x-dns-prefetch-control", "off"},
    {"x-download-options", "noopen"},
    {"x-frame-options", "SAMEORIGIN"},
    {"x-permitted-cross-domain-policies", "none"},
    {"x-xss-protection", "0"},
}};

Reply secured(Reply reply) {
    for (const auto& [name, value] : kSecurityHeaders) reply.headers.emplace_back(name, value);
    return reply;
}

// どのパスへの OPTIONS にも 204 (Hono の cors と同じ)
Reply preflight(const portus::RequestContext& request) {
    constexpr std::size_t kMaxNames = 100;
    Reply reply = Reply::no_content();
    reply.headers.emplace_back("content-type", kPlainText);
    reply.headers.emplace_back("access-control-allow-methods", "GET,POST,OPTIONS");
    const std::string wanted =
        request.headers.combined("access-control-request-headers").value_or("");
    const std::vector<std::string> names = portus::split(wanted, ',');
    if (wanted.empty() || names.size() > kMaxNames) return reply;
    std::string allowed;
    for (const std::string& name : names) {
        if (!allowed.empty()) allowed += ',';
        allowed += portus::ecma_trim(name);
    }
    reply.headers.emplace_back("access-control-allow-headers", std::move(allowed));
    reply.headers.emplace_back("vary", "Access-Control-Request-Headers");
    return reply;
}

// 知らない API は 404、ほかのパスは最初の画面へ
Reply not_found(const RequestHead& head) {
    constexpr int kFound = 302;
    constexpr int kNotFound = 404;
    if (std::optional<Reply> refused = refuse_delegated_head(head, false))
        return *std::move(refused);
    if (head.target.starts_with("/api/")) return ledger::error_reply(kNotFound, "not_found");
    return {kFound, "", {{"content-type", kPlainText}, {"location", "/"}}};
}

Reply too_large(const RequestHead& head) {
    constexpr int kPayloadTooLarge = 413;
    if (std::optional<Reply> refused = refuse_delegated_head(head, true))
        return *std::move(refused);
    return ledger::error_reply(kPayloadTooLarge, "payload_too_large");
}

Reply internal_error(const RequestHead&) {
    constexpr int kInternalError = 500;
    return {kInternalError, "Internal Server Error", {{"content-type", kPlainText}}};
}

template <class Build>
portus::HeadReplyBuilder secured_builder(Build build) {
    return [build](const RequestHead& head) { return secured(build(head)); };
}

std::vector<portus::RouteDef> file_routes(const std::filesystem::path& root,
                                          std::initializer_list<const char*> names) {
    portus::StaticFilesOptions files;
    files.root = root;
    files.max_file_bytes = std::size_t{1} * 1024 * 1024;
    for (const char* const name : names) files.files.push_back({.path = name, .headers = {}});
    return portus::static_file_routes(files);
}

std::vector<portus::RouteDef> public_files(const std::filesystem::path& root) {
    return file_routes(root, {"apple-touch-icon.png", "favicon.ico", "favicon.svg", "icon-192.svg",
                              "icon-512.svg", "manifest.webmanifest", "style.css"});
}

std::vector<portus::RouteDef> web_files(const std::filesystem::path& root) {
    return file_routes(
        root, {"admin.js", "app.js", "borrow.js", "labels.css", "labels.js", "mine.js", "panel.css",
               "panel.js", "scan.js", "screen.css", "session.js", "vendor/zxing-browser.min.js"});
}

} // namespace

portus::HttpServerOptions http_options(const ServiceOptions& options, const portus::Logger& log) {
    portus::HttpServerOptions http;
    http.log = log;
    http.worker_threads = kWorkerThreads;
    http.routing.strict_paths = true;
    http.routing.head_uses_get = true;
    http.watch_client_close = true; // 相手がいなくなった要求で、台帳に書かないため
    http.cors.emplace();
    http.middlewares.emplace_back(
        [](portus::RequestContext&, const portus::Next& next) { return secured(next()); });
    http.not_found = secured_builder(not_found);
    http.body_too_large = secured_builder(too_large);
    http.internal_error = secured_builder(internal_error);

    const Json health = Json::object({{"ok", true},
                                      {"service", "bibliotheca"},
                                      {"version", options.version},
                                      {"port", options.port}});
    http.routes.emplace_back("OPTIONS", "/{rest:*}",
                             [](portus::RequestContext& request) { return preflight(request); });
    http.routes.emplace_back("GET", "/api/health", [health](portus::RequestContext&) {
        return ledger::json_reply(health);
    });
    http.routes.emplace_back("GET", std::string(kCorpusManifestPath), [](portus::RequestContext&) {
        return ledger::json_reply(corpus_manifest());
    });
    std::ranges::move(api_routes(options.api), std::back_inserter(http.routes));
    std::ranges::move(
        screen_routes({.cernere_url = options.cernere_url, .audience = options.audience},
                      options.api),
        std::back_inserter(http.routes));
    std::ranges::move(public_files(options.public_dir), std::back_inserter(http.routes));
    std::ranges::move(web_files(options.web_dir), std::back_inserter(http.routes));
    return http;
}

} // namespace bibliotheca::app
