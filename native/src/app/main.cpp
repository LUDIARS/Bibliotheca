// Domain: service-runtime
// bibliotheca-server: 本と機材の貸出台帳の C++ 版。リポの直下を作業ディレクトリにして、Excubitor
// が起動する
//   bibliotheca-server                     サービスを動かす (設定は環境変数)
//   bibliotheca-server data-export …       台帳の書き出しと取り込み。引数は transfer/commands.h
//   bibliotheca-server equipment-sign …    機材の一覧の署名と取り込み。引数は intake/commands.h
#include "access/token_verifier.h"
#include "app/service.h"
#include "delegation/cernere_authority.h"
#include "intake/commands.h"
#include "master/openbd.h"
#include "runtime/config.h"
#include "store/connection_pool.h"
#include "store/return_tokens.h"
#include "support/environment.h"
#include "support/path_text.h"
#include "support/utc_time.h"
#include "transfer/commands.h"

#include <portus/env.hpp>
#include <portus/event_loop.hpp>
#include <portus/log.hpp>
#include <portus/net.hpp>
#include <portus/paseto_refresh.hpp>
#include <portus/stop_signal.hpp>
#include <portus/thread_pool.hpp>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace bibliotheca;

constexpr int kDrainTimeoutMs = 5000;
constexpr int kUsageError = 2;

// コンソールに加えて、Vestigium の決まった場所 (service code "bb") にも書く。書けなくても止まらない
portus::Logger make_logger() {
    portus::LoggerOptions options;
    options.scope = "bibliotheca";
    options.level = portus::parse_level(portus::get_env("LOG_LEVEL"), portus::LogLevel::Info);
    options.json = portus::get_env("LOG_FORMAT") == "json";
    options.dir = portus::get_env("LOG_DIR");
    options.vestigium_service_code = "bb";
    return portus::create_logger(options);
}

portus::PasetoKeyRefresher::Fetch key_source(const std::string& cernere_url,
                                             const portus::FetchCancelFlag& cancel) {
    return [url = cernere_url + "/.well-known/cernere-public-key", cancel] {
        constexpr int kTimeoutMs = 10'000;
        portus::FetchRequest request;
        request.timeout_ms = kTimeoutMs;
        request.cancel = cancel;
        const portus::FetchResponse response = portus::fetch(url, request);
        if (!response.ok()) throw portus::FetchError("HTTP " + std::to_string(response.status));
        return portus::Json::parse(response.body);
    };
}

portus::PasetoKeyRefresher::Report key_report(const portus::Logger& log) {
    return [log](const portus::PasetoRefreshReport& report) {
        if (report.ok) {
            log.info("[auth] public keys refreshed: total=" + std::to_string(report.total));
        } else {
            log.warn("[auth] refresh failed: " + report.error +
                     " (cache=" + std::to_string(report.total) + ")");
        }
    };
}

app::ConsumeDelegation consume_with(delegation::CernereAuthority& authority,
                                    const portus::Logger& log) {
    return [&authority, log](const portus::Json& request) -> std::optional<portus::Json> {
        support::Expected<portus::Json> answer = authority.call("consume-delegation", request);
        if (answer) return std::move(answer).value();
        log.warn("[delegation] " + answer.error().message);
        return std::nullopt;
    };
}

// IPv6 と IPv4 の両方で待つ (Node と同じ)。IPv6 の無い端末では IPv4 だけ
int listen_everywhere(portus::HttpServer& http, int port, const portus::Logger& log) {
    try {
        return http.listen(port, "::");
    } catch (const std::exception& error) {
        log.warn(std::string("listening on IPv4 only: ") + error.what());
        return http.listen(port, "0.0.0.0");
    }
}

int serve(const portus::Logger& log) {
    const std::filesystem::path root_dir = std::filesystem::current_path();
    const support::Expected<runtime::RuntimeConfig> config =
        runtime::read_runtime_config(support::read_environment, root_dir);
    if (!config) {
        log.error(config.error().message);
        return 1;
    }
    const auto is_stopping = std::make_shared<std::atomic<bool>>(false);
    store::ConnectionPool database(config->data_dir);
    const auto prune_tokens = [&database] {
        (void)store::prune_return_tokens(*database.borrow(), support::current_time());
    };
    prune_tokens(); // 表をそろえる。開けなければ、ここで止まる
    access::TokenVerifier verifier(config->audience, config->admin_ids);
    const master::BookMaster books(config->openbd_url, is_stopping,
                                   [log](const std::string& message) { log.warn(message); });
    delegation::CernereAuthority authority({.cernere_url = config->cernere_url,
                                            .client_id = config->client_id,
                                            .client_secret = config->client_secret},
                                           is_stopping);

    portus::EventLoop loop;
    portus::ThreadPool background(1);
    constexpr std::chrono::hours kKeyPeriod{6};
    constexpr std::chrono::milliseconds kPrunePeriod = std::chrono::minutes{5};
    portus::PasetoKeyRefresher keys(loop, background, verifier.keys(),
                                    key_source(config->cernere_url, is_stopping), kKeyPeriod,
                                    key_report(log));
    portus::HttpServer http(
        loop, app::http_options({.version = BIBLIOTHECA_APP_VERSION,
                                 .port = config->port,
                                 .public_dir = root_dir / "public",
                                 .web_dir = root_dir / "web",
                                 .cernere_url = config->cernere_url,
                                 .audience = config->audience,
                                 .api = {.database = database,
                                         .books = books,
                                         .verifier = verifier,
                                         .consume_delegation = consume_with(authority, log)}},
                                log));
    const portus::StopSignal stop(loop, [&](portus::StopReason reason) {
        log.info(std::string("stopping (") + portus::stop_reason_name(reason) + ")");
        is_stopping->store(true);
        keys.stop();
        http.drain(kDrainTimeoutMs, [&] { loop.stop(); });
    });
    (void)loop.set_timer(
        static_cast<int>(kPrunePeriod.count()),
        [&] {
            (void)background.submit([&prune_tokens, log] {
                try {
                    prune_tokens();
                } catch (const std::exception& error) {
                    log.warn(std::string("return tokens were not pruned: ") + error.what());
                }
            });
        },
        true);
    keys.start();
    const int port = listen_everywhere(http, config->port, log);
    log.info("listening on http://localhost:" + std::to_string(port));
    log.info("data dir: " + support::utf8_from_path(config->data_dir));
    log.info("cernere: " + config->cernere_url);
    log.info("audience: " + config->audience);
    log.info("admin user ids: " + std::to_string(config->admin_ids.size()));
    loop.run();
    http.close();
    return 0;
}

int show_result(std::string_view command, const support::Expected<std::string>& done) {
    if (!done) {
        const std::string message =
            "bibliotheca " + std::string(command) + " failed: " + done.error().message + "\n";
        (void)std::fputs(message.c_str(), stderr);
        return 1;
    }
    (void)std::fputs(done->c_str(), stdout);
    return 0;
}

int run_command(std::span<const std::string_view> arguments) {
    const std::string_view command = arguments.front();
    const std::span<const std::string_view> options = arguments.subspan(1);
    if (transfer::is_transfer_command(command)) {
        const std::filesystem::path data_dir =
            runtime::read_data_dir(support::read_environment, std::filesystem::current_path());
        return show_result(command, transfer::run_transfer_command(command, options, data_dir));
    }
    if (intake::is_intake_command(command)) {
        return show_result(command,
                           intake::run_intake_command(command, options, support::read_environment));
    }
    (void)std::fputs(
        "usage: bibliotheca-server [data-export | data-import | equipment-sign | "
        "equipment-import]\n",
        stderr);
    return kUsageError;
}

int run(std::span<const std::string_view> arguments) {
    try {
        if (!arguments.empty()) return run_command(arguments);
    } catch (const std::exception& error) {
        const std::string message = std::string("bibliotheca failed: ") + error.what() + "\n";
        (void)std::fputs(message.c_str(), stderr);
        return 1;
    }
    portus::Logger log = make_logger();
    portus::install_terminate_handler(log);
    int code = 1;
    try {
        code = serve(log);
    } catch (const std::exception& error) {
        log.error(std::string("failed: ") + error.what());
    }
    log.flush();
    return code;
}

} // namespace

int main(int argc, char** argv) {
    const std::vector<std::string_view> arguments(argv + (argc > 0 ? 1 : 0), argv + argc);
    return run(arguments);
}
